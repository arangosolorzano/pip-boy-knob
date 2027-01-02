package app.knobmanager

import android.Manifest
import android.app.Notification
import android.app.NotificationChannel
import android.app.NotificationManager
import android.app.PendingIntent
import android.app.Service
import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent
import android.content.IntentFilter
import android.content.pm.PackageManager
import android.content.pm.ServiceInfo
import android.media.AudioManager
import android.os.Build
import android.os.Handler
import android.os.IBinder
import android.os.Looper
import app.knobmanager.core.Link
import app.knobmanager.core.Message
import app.knobmanager.core.ToKnob
import java.time.OffsetDateTime

/** Keeps the link alive with the app closed, and sends what changes by itself: time, weather and health. */
class KnobService : Service() {
    private val main = Handler(Looper.getMainLooper())
    private var address: String? = null

    override fun onBind(intent: Intent?): IBinder? = null

    override fun onCreate() {
        super.onCreate()
        val filter = IntentFilter(Intent.ACTION_TIME_CHANGED)
        filter.addAction(Intent.ACTION_TIMEZONE_CHANGED)
        if (Build.VERSION.SDK_INT >= 33) registerReceiver(clock, filter, RECEIVER_NOT_EXPORTED) else registerReceiver(clock, filter)
        Hub.onFind = { on -> Ringer.ring(this, on) }
        // With the history off, it is thrown away here and the knob forgets it too.
        Hub.onChat = { chat -> !Settings(this).keepChats || Chats.of(this).add(chat) }
        Settings(this).let { s -> s.forecast?.let { f -> s.place?.let { p -> Hub.remember(f, p) } } }
        Hub.onVolume = { steps ->
            val audio = getSystemService(AudioManager::class.java)
            repeat(kotlin.math.abs(steps)) {
                audio.adjustStreamVolume(
                    AudioManager.STREAM_MUSIC,
                    if (steps > 0) AudioManager.ADJUST_RAISE else AudioManager.ADJUST_LOWER, 0,
                )
            }
        }
    }

    override fun onStartCommand(intent: Intent?, flags: Int, startId: Int): Int {
        if (intent?.action == STOP_RINGING) Ringer.ring(this, false)
        val shown = runCatching { showNotice() }.isSuccess
        val knob = Settings(this).knob
        if (!shown || knob == null || !allowed(this)) {
            stopSelf()
            return START_NOT_STICKY
        }
        if (knob != address) {
            address = knob
            Hub.link?.close()
            Hub.link = KnobLink(this, knob, ::onState, Hub::received)
            main.removeCallbacks(refresh)
            main.post(refresh)
        }
        return START_STICKY
    }

    override fun onDestroy() {
        unregisterReceiver(clock)
        main.removeCallbacks(refresh)
        Hub.link?.close()
        Hub.link = null
        Hub.onFind = null
        Hub.onChat = null
        if (Ringer.ringing) Ringer.ring(this, false)
        super.onDestroy()
    }

    private fun onState(state: KnobLink.State) {
        if (state == KnobLink.State.READY) {
            Hub.send(Message(ToKnob.HELLO).put(1, Link.PROTOCOL.toLong()))
            sendTime()
            Hub.ask("stations")
            Hub.place?.let { Hub.send(it.message()) }
            Hub.forecast?.let { f -> Hub.send(f.message(Hub.place?.name ?: "")) }
            Hub.health?.let { Hub.send(it.message()) }
            Hub.music?.let(Hub::send)
            Hub.route?.let(Hub::send)
        }
        runCatching { showNotice() }
        Hub.changed()
    }

    private fun sendTime() {
        val now = OffsetDateTime.now()
        Hub.send(Message(ToKnob.TIME).put(1, now.toEpochSecond()).put(2, now.offset.totalSeconds.toLong()))
    }

    private val clock = object : BroadcastReceiver() {
        override fun onReceive(c: Context, i: Intent) = sendTime()
    }

    private val refresh = object : Runnable {
        override fun run() {
            HealthReader.refresh(this@KnobService)
            Weather.refresh(this@KnobService)
            main.postDelayed(this, REFRESH_MS)
        }
    }

    // Android asks for a permanent notice while an app works in the background.
    private fun showNotice() {
        val t = Texts.current
        getSystemService(NotificationManager::class.java)
            .createNotificationChannel(NotificationChannel(CHANNEL, t.serviceName, NotificationManager.IMPORTANCE_MIN))
        val open = PendingIntent.getActivity(this, 0, Intent(this, MainActivity::class.java), PendingIntent.FLAG_IMMUTABLE)
        val notice = Notification.Builder(this, CHANNEL)
            .setSmallIcon(R.drawable.ic_knob)
            .setContentTitle("Knob Manager")
            .setContentText(if (Hub.state == KnobLink.State.READY) t.connected else t.searching)
            .setContentIntent(open)
            .setOngoing(true)
            .build()
        if (Build.VERSION.SDK_INT >= 29) startForeground(1, notice, ServiceInfo.FOREGROUND_SERVICE_TYPE_CONNECTED_DEVICE)
        else startForeground(1, notice)
    }

    companion object {
        const val STOP_RINGING = "stop_ringing"
        private const val CHANNEL = "link"
        private const val REFRESH_MS = 15 * 60_000L

        fun allowed(c: Context) = Build.VERSION.SDK_INT < 31 ||
            c.checkSelfPermission(Manifest.permission.BLUETOOTH_CONNECT) == PackageManager.PERMISSION_GRANTED

        fun start(c: Context) {
            if (Settings(c).knob == null || !allowed(c)) return
            // Android may refuse from the background; the next time the app opens, it starts.
            runCatching { c.startForegroundService(Intent(c, KnobService::class.java)) }
        }

        fun stop(c: Context) = c.stopService(Intent(c, KnobService::class.java))
    }
}

/** After restarting the phone or updating the app. */
class StartReceiver : BroadcastReceiver() {
    override fun onReceive(c: Context, i: Intent) {
        if (i.action == Intent.ACTION_BOOT_COMPLETED || i.action == Intent.ACTION_MY_PACKAGE_REPLACED) KnobService.start(c)
    }
}
