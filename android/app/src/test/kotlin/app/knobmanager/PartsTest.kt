package app.knobmanager

import android.Manifest
import android.app.Application
import android.app.Notification
import android.app.NotificationManager
import android.bluetooth.BluetoothAdapter
import android.bluetooth.BluetoothManager
import android.content.Context
import android.content.Intent
import android.graphics.Bitmap
import android.graphics.drawable.Icon
import android.os.Looper
import android.os.Process
import android.service.notification.StatusBarNotification
import android.view.View
import android.view.ViewGroup
import android.widget.TextView
import org.junit.After
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNotNull
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.Robolectric
import org.robolectric.RobolectricTestRunner
import org.robolectric.RuntimeEnvironment
import org.robolectric.Shadows.shadowOf
import org.robolectric.annotation.Config

/** The real activity, service and listener, started as Android does. */
@RunWith(RobolectricTestRunner::class)
class PartsTest {
    private val app: Application get() = RuntimeEnvironment.getApplication()
    private fun idle() = shadowOf(Looper.getMainLooper()).idle()

    @After fun clean() {
        Hub.link?.close()
        Hub.link = null
    }

    private fun texts(v: View): List<TextView> =
        if (v is ViewGroup) (0 until v.childCount).flatMap { texts(v.getChildAt(it)) } else listOfNotNull(v as? TextView)

    @Test fun `the app opens and every page shows`() = open()
    @Test @Config(sdk = [28]) fun `also on Android 9`() = open()
    @Test @Config(sdk = [33]) fun `also on Android 13`() = open()

    private fun open() {
        Robolectric.buildActivity(MainActivity::class.java).use { c ->
            c.setup()
            for (i in 0..5) {
                texts(c.get().window.decorView).first { it.text.toString().trim('[', ']') == listOf("KNOB", "STATS", "HEALTH", "WEATHER", "RADIO", "AI")[i] }.performClick()
                assertTrue(texts(c.get().window.decorView).size > 7)
            }
            c.recreate()
        }
    }

    @Test fun `Health Connect opens the health page`() {
        val why = Intent("android.intent.action.VIEW_PERMISSION_USAGE")
        Robolectric.buildActivity(MainActivity::class.java, why).use { c ->
            c.setup()
            assertTrue(texts(c.get().window.decorView).any { "[HEALTH]" == it.text.toString() })
        }
    }

    @Test fun `the service shows its notice and looks for the knob`() {
        shadowOf(app).grantPermissions(Manifest.permission.BLUETOOTH_CONNECT)
        shadowOf(app.getSystemService(BluetoothManager::class.java).adapter).setState(BluetoothAdapter.STATE_ON)
        Settings(app).knob = "00:11:22:33:44:55"
        val s = Robolectric.buildService(KnobService::class.java, Intent()).create().startCommand(0, 1)
        idle()
        assertNotNull(shadowOf(s.get()).lastForegroundNotification)
        assertEquals(KnobLink.State.SEARCHING, Hub.state)
        s.destroy()
        assertNull(Hub.link)
    }

    @Test fun `without a knob the service stops at once`() {
        val s = Robolectric.buildService(KnobService::class.java, Intent()).create().startCommand(0, 1)
        assertTrue(shadowOf(s.get()).isStoppedBySelf)
        s.destroy()
    }

    private fun posted(pkg: String, change: Notification.Builder.() -> Unit) = StatusBarNotification(
        pkg, pkg, 1, null, 0, 0, Notification.Builder(app, "c").setSmallIcon(R.drawable.ic_knob).apply(change).build(),
        Process.myUserHandle(), null, 0L,
    )

    @Test fun `the listener reads routes and remembers who notifies`() {
        val c = Robolectric.buildService(Notices::class.java).create()
        val n = c.get()
        n.onListenerConnected()
        idle()
        assertEquals(0L, Hub.music!!.number(4)) // nothing playing
        val arrow = Bitmap.createBitmap(96, 96, Bitmap.Config.ARGB_8888).also { it.eraseColor(0x80FFFFFF.toInt()) }
        val route = posted("com.google.android.apps.maps") {
            setOngoing(true).setContentTitle("200 m").setContentText("Turn left").setSubText("12 min · 5 km · 10:32")
                .setLargeIcon(Icon.createWithBitmap(arrow))
        }
        n.onNotificationPosted(route)
        idle()
        assertEquals("Turn left", Hub.route!!.text(3))
        assertEquals("10:32", Hub.route!!.text(4))
        n.onNotificationRemoved(route)
        idle()
        assertEquals(0L, Hub.route!!.number(1))
        n.onNotificationPosted(posted("a.mail") { setContentTitle("Ana").setContentText("Hello") })
        n.onNotificationPosted(posted("a.sync") { setContentTitle("Syncing").setOngoing(true) })
        assertEquals(setOf("a.mail"), Settings(app).seen)
        n.onListenerDisconnected()
        c.destroy()
    }

    @Test fun `asking for health without permission does nothing`() {
        HealthReader.refresh(app)
        idle()
        assertNull(Hub.health)
    }
}
