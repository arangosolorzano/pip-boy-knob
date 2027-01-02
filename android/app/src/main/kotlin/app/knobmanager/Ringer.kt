package app.knobmanager

import android.app.Notification
import android.app.NotificationChannel
import android.app.NotificationManager
import android.app.PendingIntent
import android.content.Context
import android.content.Intent
import android.media.AudioAttributes
import android.media.AudioManager
import android.media.Ringtone
import android.media.RingtoneManager
import android.os.Build
import android.os.Handler
import android.os.Looper

/** The knob looks for the phone: it rings as an alarm, also in silent mode, for 30 seconds or until somebody stops it. */
object Ringer {
    private const val CHANNEL = "find"
    private const val NOTICE = 2
    private const val MS = 30_000L
    private val main = Handler(Looper.getMainLooper())
    private var tone: Ringtone? = null
    private var volumeBefore: Int? = null

    val ringing get() = tone != null

    fun ring(c: Context, on: Boolean) {
        stop(c)
        if (on) start(c.applicationContext)
        Hub.changed()
    }

    private fun start(c: Context) {
        val audio = c.getSystemService(AudioManager::class.java)
        runCatching {
            val max = audio.getStreamMaxVolume(AudioManager.STREAM_ALARM)
            val now = audio.getStreamVolume(AudioManager.STREAM_ALARM)
            if (now < max * 3 / 4) {
                audio.setStreamVolume(AudioManager.STREAM_ALARM, max * 3 / 4, 0)
                volumeBefore = now
            }
        }
        val sound = listOf(RingtoneManager.TYPE_ALARM, RingtoneManager.TYPE_RINGTONE, RingtoneManager.TYPE_NOTIFICATION)
            .firstNotNullOfOrNull { type -> RingtoneManager.getDefaultUri(type)?.let { RingtoneManager.getRingtone(c, it) } } ?: return
        sound.audioAttributes = AudioAttributes.Builder().setUsage(AudioAttributes.USAGE_ALARM).build()
        if (Build.VERSION.SDK_INT >= 28) sound.isLooping = true
        sound.play()
        tone = sound
        main.postDelayed({ if (tone === sound) ring(c, false) }, MS)
        show(c)
    }

    private fun stop(c: Context) {
        tone?.stop()
        tone = null
        volumeBefore?.let { v -> runCatching { c.getSystemService(AudioManager::class.java).setStreamVolume(AudioManager.STREAM_ALARM, v, 0) } }
        volumeBefore = null
        c.getSystemService(NotificationManager::class.java).cancel(NOTICE)
    }

    private fun show(c: Context) {
        val t = Texts.current
        val notices = c.getSystemService(NotificationManager::class.java)
        notices.createNotificationChannel(NotificationChannel(CHANNEL, t.findPhone, NotificationManager.IMPORTANCE_HIGH).apply { setSound(null, null) })
        val stop = PendingIntent.getService(c, 1, Intent(c, KnobService::class.java).setAction(KnobService.STOP_RINGING), PendingIntent.FLAG_IMMUTABLE)
        notices.notify(NOTICE, Notification.Builder(c, CHANNEL).setSmallIcon(R.drawable.ic_knob).setContentTitle(t.ringing)
            .setContentText(t.stopRinging).setContentIntent(stop).setDeleteIntent(stop).setAutoCancel(true).build())
    }
}
