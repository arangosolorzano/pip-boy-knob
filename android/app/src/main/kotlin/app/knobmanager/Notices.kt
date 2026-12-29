package app.knobmanager

import android.app.Notification
import android.content.ComponentName
import android.content.Context
import android.graphics.Bitmap
import android.graphics.Canvas
import android.media.MediaMetadata
import android.media.session.MediaController
import android.media.session.MediaSessionManager
import android.media.session.PlaybackState
import android.provider.Settings.Secure
import android.service.notification.NotificationListenerService
import android.service.notification.StatusBarNotification
import app.knobmanager.core.Arrow
import app.knobmanager.core.Message
import app.knobmanager.core.Route
import app.knobmanager.core.ToKnob

/** Notices, calls, Google Maps directions and music. Android runs it while the user allows notification access. */
class Notices : NotificationListenerService() {
    private val shown = HashMap<String, String>() // last text of each notice: Android repeats them on every change
    private var ringing: String? = null
    private var player: MediaController? = null
    private lateinit var settings: Settings

    override fun onListenerConnected() {
        settings = Settings(this)
        val sessions = getSystemService(MediaSessionManager::class.java)
        val me = ComponentName(this, Notices::class.java)
        sessions.addOnActiveSessionsChangedListener(sessionsChanged, me)
        choose(sessions.getActiveSessions(me))
        Hub.post { onKey = ::key }
        for (n in activeNotifications.orEmpty()) if (n.packageName == MAPS) route(n) else shown[n.key] = read(n.notification).toString()
        KnobService.start(this)
    }

    override fun onListenerDisconnected() {
        getSystemService(MediaSessionManager::class.java).removeOnActiveSessionsChangedListener(sessionsChanged)
        choose(emptyList())
        Hub.post { onKey = null }
    }

    override fun onNotificationPosted(n: StatusBarNotification) {
        if (n.packageName == packageName) return
        if (n.packageName == MAPS && route(n)) return
        val what = n.notification
        val call = what.category == Notification.CATEGORY_CALL
        if (call && rings(what)) {
            settings.saw(n.packageName)
            if (n.packageName in settings.muted || ringing == n.key) return
            ringing = n.key
            val (title, text) = read(what)
            alert(n, title, text, call = true)
            return
        }
        if (call) return callOver(n.key) // answered
        if (!worth(what)) return
        settings.saw(n.packageName)
        if (n.packageName in settings.muted) return
        val (title, text) = read(what)
        if (title.isEmpty() && text.isEmpty()) return
        if (shown.size > 300) shown.clear()
        if (shown.put(n.key, "($title, $text)") == "($title, $text)") return
        alert(n, title, text, call = false)
    }

    override fun onNotificationRemoved(n: StatusBarNotification) {
        shown.remove(n.key)
        callOver(n.key)
        if (n.packageName == MAPS && n.isOngoing) Hub.post { route(Message(ToKnob.ROUTE).put(1, false)) }
    }

    private fun alert(n: StatusBarNotification, title: String, text: String, call: Boolean) {
        val m = Message(ToKnob.ALERT).put(1, appName(this, n.packageName)).put(2, title).put(3, text).put(4, call)
        Hub.post { send(m) }
    }

    private fun callOver(key: String) {
        if (ringing != key) return
        ringing = null
        Hub.post { send(Message(ToKnob.CALL_OVER)) }
    }

    private fun route(n: StatusBarNotification): Boolean {
        if (!n.isOngoing) return false
        val e = n.notification.extras
        val text = { key: String -> e.getCharSequence(key)?.toString().orEmpty() }
        val route = Route.parse(text(Notification.EXTRA_TITLE), text(Notification.EXTRA_TEXT), text(Notification.EXTRA_SUB_TEXT))
            ?: return true
        val arrow = n.notification.getLargeIcon()?.let { icon -> runCatching { icon.loadDrawable(this) }.getOrNull() }?.let {
            val b = Bitmap.createBitmap(Arrow.SIZE, Arrow.SIZE, Bitmap.Config.ARGB_8888)
            it.setBounds(0, 0, Arrow.SIZE, Arrow.SIZE)
            it.draw(Canvas(b))
            val px = IntArray(Arrow.SIZE * Arrow.SIZE)
            b.getPixels(px, 0, Arrow.SIZE, 0, 0, Arrow.SIZE, Arrow.SIZE)
            b.recycle()
            Arrow.bits(px)
        }
        val m = route.message(arrow)
        Hub.post { route(m) }
        return true
    }

    // Music

    private val sessionsChanged = MediaSessionManager.OnActiveSessionsChangedListener { choose(it.orEmpty()) }

    private fun choose(all: List<MediaController>) {
        val best = all.firstOrNull { it.playbackState?.state == PlaybackState.STATE_PLAYING } ?: all.firstOrNull()
        player?.unregisterCallback(playerChanged)
        player = best
        best?.registerCallback(playerChanged)
        music()
    }

    private val playerChanged = object : MediaController.Callback() {
        override fun onPlaybackStateChanged(state: PlaybackState?) = music()
        override fun onMetadataChanged(metadata: MediaMetadata?) = music()
        override fun onSessionDestroyed() = choose(emptyList())
    }

    private fun music() {
        val p = player
        val d = p?.metadata
        val title = d?.getString(MediaMetadata.METADATA_KEY_TITLE).orEmpty()
        val m = Message(ToKnob.MUSIC).put(1, title.take(120)).put(2, d?.getString(MediaMetadata.METADATA_KEY_ARTIST).orEmpty().take(80))
            .put(3, if (p == null) "" else appName(this, p.packageName)).put(4, p?.playbackState?.state == PlaybackState.STATE_PLAYING)
        Hub.post { music(m) }
    }

    private fun key(name: String) {
        val c = player?.transportControls ?: return
        when (name) {
            "previous" -> c.skipToPrevious()
            "next" -> c.skipToNext()
            "toggle" -> if (player?.playbackState?.state == PlaybackState.STATE_PLAYING) c.pause() else c.play()
        }
    }

    companion object {
        private const val MAPS = "com.google.android.apps.maps"

        fun allowed(c: Context): Boolean {
            val me = ComponentName(c, Notices::class.java)
            return Secure.getString(c.contentResolver, "enabled_notification_listeners").orEmpty()
                .split(':').any { ComponentName.unflattenFromString(it) == me }
        }

        fun appName(c: Context, app: String): String = runCatching {
            c.packageManager.getApplicationLabel(c.packageManager.getApplicationInfo(app, 0)).toString()
        }.getOrDefault(app)

        /** Title and text, short: the knob shows about 60 characters. */
        fun read(n: Notification): Pair<String, String> {
            val text = { key: String -> n.extras.getCharSequence(key)?.toString().orEmpty().trim().take(200) }
            return text(Notification.EXTRA_TITLE) to text(Notification.EXTRA_TEXT)
        }

        /** Not the permanent ones, the players or the heading of a group. */
        fun worth(n: Notification): Boolean {
            val skip = Notification.FLAG_ONGOING_EVENT or Notification.FLAG_GROUP_SUMMARY or Notification.FLAG_FOREGROUND_SERVICE
            return n.flags and skip == 0 && n.category != Notification.CATEGORY_TRANSPORT && n.category != Notification.CATEGORY_PROGRESS
        }

        /** A call that waits for an answer, not one going on. */
        fun rings(n: Notification) = when (n.extras.getInt("android.callType", 0)) { // Notification.EXTRA_CALL_TYPE
            1, 3 -> true // incoming, screening
            2 -> false
            else -> n.fullScreenIntent != null
        }
    }
}
