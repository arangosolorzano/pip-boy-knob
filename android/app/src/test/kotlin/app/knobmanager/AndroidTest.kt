package app.knobmanager

import android.app.Activity
import android.app.Notification
import android.app.PendingIntent
import android.bluetooth.BluetoothAdapter
import android.bluetooth.BluetoothDevice
import android.bluetooth.BluetoothGattCharacteristic
import android.bluetooth.BluetoothGattDescriptor
import android.bluetooth.BluetoothGattService
import android.bluetooth.BluetoothManager
import android.bluetooth.BluetoothProfile
import android.content.Context
import android.content.Intent
import android.graphics.Bitmap
import android.graphics.Canvas
import android.os.Looper
import android.view.MotionEvent
import android.view.View
import android.view.ViewGroup
import android.widget.EditText
import android.widget.SeekBar
import android.widget.TextView
import app.knobmanager.core.Chat
import app.knobmanager.core.Counter
import app.knobmanager.core.Forecast
import app.knobmanager.core.FromKnob
import app.knobmanager.core.Health
import app.knobmanager.core.KnobState
import app.knobmanager.core.Link
import app.knobmanager.core.Message
import app.knobmanager.core.Place
import app.knobmanager.core.Quiet
import app.knobmanager.core.Receiver
import app.knobmanager.core.Station
import app.knobmanager.core.ToKnob
import app.knobmanager.core.Update
import app.knobmanager.core.Week
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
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
import org.robolectric.annotation.GraphicsMode
import java.io.File
import java.time.LocalDate
import java.util.UUID
import java.util.concurrent.TimeUnit

@RunWith(RobolectricTestRunner::class)
@Config(qualifiers = "w360dp-h780dp-xhdpi")
@GraphicsMode(GraphicsMode.Mode.NATIVE)
class AndroidTest {
    private val app: Context get() = RuntimeEnvironment.getApplication()
    private val asked = mutableListOf<String>()

    // For the buttons that only change the page: it is drawn again, as the activity does.
    private var current: Screen? = null
    private var showing = Screen.State()

    private val actions = object : Screen.Actions {
        override fun changed() { asked += "changed"; current?.let { it.show(showing) } }
        override fun allowBluetooth() { asked += "bluetooth" }
        override fun pair() { asked += "pair" }
        override fun forget() { asked += "forget" }
        override fun sendWifi(name: String, password: String) { asked += "wifi $name/$password" }
        override fun sendKey(key: String) { asked += "key $key" }
        override fun allowNotices() { asked += "notices" }
        override fun appInfo() { asked += "info" }
        override fun allowApp(id: String, on: Boolean) { asked += "app $id $on" }
        override fun testNotice() { asked += "test" }
        override fun allowHealth() { asked += "health" }
        override fun refreshHealth() { asked += "refresh" }
        override fun allowLocation() { asked += "location" }
        override fun getKey() { asked += "getKey" }
        override fun brightness(v: Int) { asked += "brightness $v" }
        override fun crt(v: Int) { asked += "crt $v" }
        override fun theme(amber: Boolean) { asked += "theme $amber" }
        override fun lights(v: Int) { asked += "lights $v" }
        override fun language(v: Int) { asked += "language $v" }
        override fun quiet(q: Quiet) { asked += "quiet ${q.text()}" }
        override fun pickQuiet(start: Boolean) { asked += "pick $start" }
        override fun findKnob(on: Boolean) { asked += "find $on" }
        override fun drink(c: Counter, delta: Int) { asked += "$c $delta" }
        override fun restart() { asked += "restart" }
        override fun update(install: Boolean) { asked += "update $install" }
        override fun stations(list: List<Station>) { asked += "stations " + list.joinToString { it.name } }
        override fun play(station: Int) { asked += "play $station" }
        override fun stopRinging() { asked += "quiet phone" }
        override fun keepChats(on: Boolean) { asked += "keep $on" }
        override fun deleteChats() { asked += "delete" }
    }

    private val today: LocalDate = LocalDate.of(2026, 12, 28)
    private val full = Screen.State(
        link = KnobLink.State.READY, paired = true, knob = Hub.Knob(94, onUsb = false, wifi = true, aiKey = false, protocol = 3),
        bluetooth = true, notices = true,
        apps = listOf(Screen.App("a.mail", "Mail", true), Screen.App("a.chat", "Chat", false)),
        healthAllowed = true, backgroundMissing = true,
        health = Health(today, mapOf(today to 8240L), 6100, 1890, 71, 431), location = true,
        place = Place(40.0, -3.0, "Springfield"),
        state = KnobState(
            "0.2", 192, 26, 300, 7900, 8192, 2290, 6144, 120, 480, "Vault", -58, false, 80, 32, true, 2, 0, Quiet(true),
        ),
        stations = listOf(Station("SOUNDS OF 40", "128 K", "http://a.example/1"), Station("JAZZ", "", "http://a.example/2")),
        week = Week(List(7) { Week.Day(today.minusDays(6L - it), listOf(3 + it % 4, it % 3, it / 6, 5200 + it * 507)) }),
        playing = 1, update = Update(Update.Phase.AVAILABLE, 0, "0.3"),
        chats = listOf(Chat(1_798_900_000, "How far is the Moon?", "About 384,000 km on average.")),
        forecast = Forecast(List(7) { Forecast.Day(it, it, 21 + it, 25 + it, 14 + it) }),
    )

    private fun screen() = Robolectric.buildActivity(Activity::class.java).setup().get()
        .let { a -> Screen(a, actions).also { a.setContentView(it.root) } }
    private fun open(tab: Int, state: Screen.State = full) = screen().also {
        current = it
        showing = state
        it.tab = tab
        it.show(state)
        asked.clear()
    }
    private fun did() = asked.filter { it != "changed" }
    private fun all(v: View): List<View> =
        listOf(v) + if (v is ViewGroup) (0 until v.childCount).flatMap { all(v.getChildAt(it)) } else emptyList()
    private fun Screen.texts() = all(root).filterIsInstance<TextView>().map { it.text.toString() }
    private fun Screen.tap(text: String) {
        val v = all(root).filterIsInstance<TextView>().first { it.text.toString() == text }
        (if (v.hasOnClickListeners()) v else v.parent as View).performClick()
    }

    private fun shot(s: Screen, name: String) {
        val w = View.MeasureSpec.makeMeasureSpec(720, View.MeasureSpec.EXACTLY)
        val h = View.MeasureSpec.makeMeasureSpec(1440, View.MeasureSpec.EXACTLY)
        s.root.measure(w, h)
        s.root.layout(0, 0, 720, 1440)
        val b = Bitmap.createBitmap(720, 1440, Bitmap.Config.ARGB_8888)
        s.root.draw(Canvas(b))
        val file = File(System.getProperty("shots"), "$name.png").also { it.parentFile!!.mkdirs() }
        file.outputStream().use { b.compress(Bitmap.CompressFormat.PNG, 100, it) }
        // A page wider than the phone, or a tab cut short, would show here.
        for (t in all(s.root).filterIsInstance<TextView>()) if (t.maxLines == 1) {
            assertTrue("cut: ${t.text}", t.paint.measureText(t.text.toString()) <= t.width - t.paddingLeft - t.paddingRight + 1)
        }
    }

    @Test fun `the store name is neutral`() {
        val app = org.robolectric.RuntimeEnvironment.getApplication()
        assertEquals("app.knobmanager", app.packageName)
        assertEquals("Knob Manager", app.applicationInfo.loadLabel(app.packageManager).toString())
    }

    @Test fun `pages with everything working`() {
        val s = screen()
        for ((i, name) in listOf("knob", "stats", "health", "weather", "radio", "ai").withIndex()) {
            s.tab = i
            s.show(full)
            shot(s, name)
        }
        assertTrue(s.texts().any { it.contains("94%") })
    }

    @Test @Config(qualifiers = "es-w360dp-h780dp-xhdpi") fun `pages for the first time, in Spanish`() {
        val s = screen()
        for ((i, name) in listOf("knob", "stats", "health", "weather", "radio", "ai").withIndex()) {
            s.tab = i
            s.show(Screen.State())
            shot(s, "first-$name")
        }
        assertTrue(s.texts().contains("Conecta antes el knob."))
    }

    @Test fun `first asks for Bluetooth, then for the knob`() {
        val s = screen()
        s.show(Screen.State())
        fun press() = all(s.root).filterIsInstance<android.widget.Button>().single().performClick()
        press()
        s.show(Screen.State(bluetooth = true))
        press()
        assertEquals(listOf("bluetooth", "pair"), asked)
    }

    @Test fun `a Wi-Fi password is sent once and not kept`() {
        val s = open(Screen.KNOB, full.copy(knob = full.knob!!.copy(wifi = false)))
        val (name, word) = all(s.root).filterIsInstance<EditText>()
        name.setText("Vault ")
        word.setText(" secret ")
        s.tap("SEND TO THE KNOB")
        assertEquals(listOf("wifi Vault/ secret "), asked)
        assertEquals("", word.text.toString())
        assertTrue(s.texts().any { it.startsWith("Sent.") })
        s.show(full.copy(knob = full.knob!!.copy(wifi = false), results = mapOf("wifi" to false)))
        assertTrue(s.texts().any { it.startsWith("The knob could not connect") })
        assertFalse(s.texts().any { it.startsWith("Sent.") })
    }

    @Test fun `news from the knob do not erase what is being typed`() {
        val s = screen()
        s.tab = Screen.AI
        s.show(full)
        all(s.root).filterIsInstance<EditText>().single().setText("abc")
        s.show(full.copy(knob = full.knob!!.copy(battery = 93)))
        assertEquals("abc", all(s.root).filterIsInstance<EditText>().single().text.toString())
    }

    @Test fun `without a link nothing can be sent`() {
        val s = screen()
        s.tab = Screen.AI
        s.show(full.copy(link = KnobLink.State.SEARCHING))
        assertFalse("SEND TO THE KNOB" in s.texts())
    }

    @Test fun `each app has its switch`() {
        val s = screen()
        s.tab = Screen.STATS
        s.show(full)
        s.tap("Mail")
        s.tap("Chat")
        assertEquals(listOf("app a.mail false", "app a.chat true"), asked)
    }

    @Test fun `once the Wi-Fi works it only offers another one`() {
        val s = open(Screen.KNOB)
        assertTrue("Vault" in s.texts() && "THE KNOB IS ONLINE" in s.texts())
        assertEquals(0, all(s.root).filterIsInstance<EditText>().size)
        assertFalse(s.secret)
        s.tap("USE ANOTHER WI-FI")
        assertEquals(2, all(s.root).filterIsInstance<EditText>().size)
        assertTrue(s.secret)
        all(s.root).filterIsInstance<EditText>()[0].setText("Other")
        s.tap("SEND TO THE KNOB")
        s.show(full.copy(results = mapOf("wifi" to true)))
        assertFalse(s.secret)
        assertTrue("The knob is on that network." in s.texts())
    }

    @Test fun `once the AI has a key it shows the chats`() {
        val s = open(Screen.AI, full.copy(knob = full.knob!!.copy(aiKey = true)))
        assertTrue("THE AI IS READY" in s.texts() && "> How far is the Moon?" in s.texts())
        assertFalse(s.secret)
        shot(s, "ai-ready")
        s.tap("DELETE ALL")
        assertEquals(emptyList<String>(), did())
        s.tap("TAP AGAIN TO DELETE ALL")
        s.tap("CHANGE KEY")
        assertTrue(s.secret)
        assertEquals(listOf("delete"), did())
    }

    @Test fun `the knob is changed from the page of its state`() {
        val s = open(Screen.STATS)
        s.tap("Theme"); s.tap("Lights"); s.tap("Language"); s.tap("Do not disturb"); s.tap("From")
        s.tap("RESTART THE KNOB"); s.tap("TAP AGAIN TO RESTART")
        assertEquals(listOf("theme false", "lights 3", "language 1", "quiet 0,1320,420", "pick true", "restart"), did())
    }

    @Test fun `drinks are counted from the phone`() {
        val s = open(Screen.HEALTH)
        s.tap("[+]"); s.tap("[-]"); s.tap("Show")
        assertTrue("[Coffee]" in s.texts())
        assertEquals(listOf("WATER 1", "WATER -1"), did())
        s.show(full.copy(knob = full.knob!!.copy(protocol = 2), week = null))
        assertTrue("This needs a newer version of the knob's software." in s.texts())
    }

    @Test fun `quick taps are not undone by what the knob said before`() {
        Hub.link = null
        fun week(water: Int) = Message(FromKnob.WEEK).put(1, (1L..7L).joinToString(";") { "$it,$water,0,0,10" })
        fun water() = Hub.week!!.of(Counter.WATER).last()
        Hub.received(week(2))
        Hub.drink(Counter.WATER, 1)
        Hub.drink(Counter.WATER, 1)
        assertEquals(4, water())
        Hub.received(Message(FromKnob.RESULT).put(1, "water").put(2, 1L))
        Hub.received(week(3))
        assertEquals(4, water())
        Hub.received(Message(FromKnob.RESULT).put(1, "water").put(2, 1L))
        Hub.received(week(4))
        assertEquals(4, water())
        Hub.received(Message(FromKnob.WEEK).put(1, ""))
        assertNull(Hub.week)
    }

    @Test fun `it beeps, and updates when there is something new`() {
        val s = open(Screen.KNOB)
        s.tap("MAKE IT BEEP"); s.tap("STOP"); s.tap("INSTALL")
        assertEquals(listOf("find true", "find false", "update true"), did())
    }

    @Test fun `stations are played, moved, removed and added`() {
        val s = open(Screen.RADIO)
        s.tap("JAZZ"); s.tap("SOUNDS OF 40  128 K")
        s.tap("CHANGE THE LIST")
        shot(s, "radio-edit")
        s.tap("[↑]"); s.tap("[X]")
        val (name, url) = all(s.root).filterIsInstance<EditText>()
        name.setText("New")
        url.setText("https://a.example/3")
        s.tap("ADD")
        assertTrue(s.texts().any { it.startsWith("It needs a name") })
        url.setText("http://a.example/3")
        s.tap("ADD")
        assertEquals(listOf("play -1", "play 0", "stations JAZZ, SOUNDS OF 40", "stations JAZZ", "stations SOUNDS OF 40, JAZZ, New"), did())
    }

    @Test fun `a knob with the first version is told so`() {
        val s = open(Screen.STATS, full.copy(knob = full.knob!!.copy(protocol = 1), state = null, stations = null))
        assertTrue("This needs a newer version of the knob's software." in s.texts())
    }

    private fun Screen.touch(vararg at: Pair<Float, Float>) {
        at.forEachIndexed { i, (x, y) ->
            val what = when (i) { 0 -> MotionEvent.ACTION_DOWN; at.size - 1 -> MotionEvent.ACTION_UP; else -> MotionEvent.ACTION_MOVE }
            root.dispatchTouchEvent(MotionEvent.obtain(0, i * 20L, what, x, y, 0))
        }
        shadowOf(Looper.getMainLooper()).idle()
    }

    @Test fun `a finger moving sideways changes the page`() {
        val s = open(Screen.HEALTH)
        shot(s, "swipe")
        s.touch(600f to 700f, 400f to 710f, 200f to 720f, 200f to 720f)
        assertEquals(Screen.WEATHER, s.tab)
        shot(s, "swipe")
        s.touch(200f to 700f, 400f to 710f, 600f to 720f, 600f to 720f)
        assertEquals(Screen.HEALTH, s.tab)
        s.touch(300f to 700f, 330f to 500f, 340f to 300f, 340f to 300f) // up and down
        assertEquals(Screen.HEALTH, s.tab)
    }

    @Test fun `a slider sends once, and does not change the page`() {
        val s = open(Screen.STATS)
        shot(s, "swipe")
        val bar = all(s.root).filterIsInstance<SeekBar>()[0]
        bar.requestRectangleOnScreen(android.graphics.Rect(0, 0, bar.width, bar.height), true)
        val at = IntArray(2).also { bar.getLocationOnScreen(it) }
        val y = at[1] + bar.height / 2f
        s.touch(at[0] + bar.width * 0.8f to y, at[0] + bar.width * 0.5f to y, at[0] + bar.width * 0.3f to y, at[0] + bar.width * 0.3f to y)
        assertEquals(Screen.STATS, s.tab)
        assertEquals(1, did().size)
        assertTrue(did()[0], did()[0].startsWith("brightness "))
    }

    @Test fun `the page stays still under a finger`() {
        val s = open(Screen.HEALTH)
        shot(s, "swipe")
        s.root.dispatchTouchEvent(MotionEvent.obtain(0, 0, MotionEvent.ACTION_DOWN, 300f, 700f, 0))
        s.show(full.copy(health = full.health!!.copy(heart = 99)))
        assertFalse("99 bpm" in s.texts())
        s.root.dispatchTouchEvent(MotionEvent.obtain(0, 20, MotionEvent.ACTION_UP, 300f, 700f, 0))
        shadowOf(Looper.getMainLooper()).idle()
        assertTrue("99 bpm" in s.texts())
    }

    @Test fun `a chat is acknowledged only when it is stored`() {
        var kept = false
        val got = mutableListOf<Chat>()
        Hub.onChat = { got += it; kept }
        val chat = Message(FromKnob.CHAT).put(1, 7L).put(2, 5L).put(3, "q").put(4, "a")
        Hub.received(chat)
        kept = true
        Hub.received(chat)
        assertEquals(listOf(Chat(5, "q", "a"), Chat(5, "q", "a")), got)
        Hub.onChat = null
    }

    private fun notice(change: Notification.Builder.() -> Unit) = Notification.Builder(app, "c").apply(change).build()

    @Test fun `which notices are worth sending`() {
        assertTrue(Notices.worth(notice { setContentTitle("a") }))
        assertFalse(Notices.worth(notice { setOngoing(true) }))
        assertFalse(Notices.worth(notice { setGroup("g").setGroupSummary(true) }))
        assertFalse(Notices.worth(notice { setCategory(Notification.CATEGORY_TRANSPORT) }))
        assertEquals("Ana" to "Hello", Notices.read(notice { setContentTitle(" Ana").setContentText("Hello ") }))
    }

    @Test fun `only a call that rings`() {
        val full = PendingIntent.getActivity(app, 0, Intent(), PendingIntent.FLAG_IMMUTABLE)
        assertTrue(Notices.rings(notice { setFullScreenIntent(full, true) }))
        assertFalse(Notices.rings(notice { setContentTitle("00:12") }))
        assertFalse(Notices.rings(notice { setFullScreenIntent(full, true) }.also { it.extras.putInt("android.callType", 2) }))
        assertTrue(Notices.rings(notice {}.also { it.extras.putInt("android.callType", 1) }))
    }

    @Test fun `settings remember the place rounded and the muted apps`() {
        val s = Settings(app)
        assertNull(s.place)
        s.place = Place(-40.12345, 3.98765, "Town")
        assertEquals(Place(-40.12, 3.99, "Town"), Settings(app).place)
        s.saw("a"); s.saw("b"); s.mute("b", true)
        assertEquals(setOf("a", "b"), s.seen)
        assertEquals(setOf("b"), s.muted)
        s.mute("b", false)
        assertEquals(emptySet<String>(), s.muted)
    }

    @Test fun `what the knob says reaches the screen and the phone`() {
        var key = ""
        var volume = 0
        Hub.onKey = { key = it }
        Hub.onVolume = { volume = it }
        Hub.received(Message(FromKnob.STATUS).put(1, 1L).put(2, 87L).put(3, true).put(4, false).put(5, true))
        Hub.received(Message(FromKnob.KEY).put(1, "next"))
        Hub.received(Message(FromKnob.VOLUME).put(1, -99L))
        Hub.received(Message(FromKnob.RESULT).put(1, "wifi").put(2, 1L))
        assertEquals(Hub.Knob(87, onUsb = true, wifi = false, aiKey = true, protocol = 1), Hub.knob)
        assertEquals("next", key)
        assertEquals(-15, volume)
        assertEquals(true, Hub.results["wifi"])
    }

    @Test fun `the link waits when Bluetooth is off, and closes cleanly`() {
        val link = KnobLink(app, "00:11:22:33:44:55", {}, {})
        shadowOf(Looper.getMainLooper()).idle()
        assertNotNull(link.state)
        link.send(Message(1))
        link.close()
    }

    // The whole conversation with a knob, over the pretend Bluetooth of Robolectric.
    @Test fun `connects, sends and receives, and comes back after a loss`() {
        val adapter = app.getSystemService(BluetoothManager::class.java).adapter
        shadowOf(adapter).setState(BluetoothAdapter.STATE_ON)
        val address = "00:11:22:33:44:55"
        val device = shadowOf(adapter.getRemoteDevice(address))
        device.setBondState(BluetoothDevice.BOND_BONDED)
        val states = mutableListOf<KnobLink.State>()
        val got = mutableListOf<Message>()
        val main = shadowOf(Looper.getMainLooper())
        val link = KnobLink(app, address, { states += it }, { got += it })
        val gatt = device.bluetoothGatts.single()
        val radio = shadowOf(gatt)

        val service = BluetoothGattService(UUID.fromString(Link.SERVICE), 0)
        val rx = BluetoothGattCharacteristic(UUID.fromString(Link.RX), BluetoothGattCharacteristic.PROPERTY_WRITE, 0)
        val tx = BluetoothGattCharacteristic(UUID.fromString(Link.TX), BluetoothGattCharacteristic.PROPERTY_NOTIFY, 0)
        tx.addDescriptor(BluetoothGattDescriptor(UUID.fromString("00002902-0000-1000-8000-00805f9b34fb"), 0))
        service.addCharacteristic(rx)
        service.addCharacteristic(tx)
        radio.addDiscoverableService(service)
        radio.allowCharacteristicNotification(tx)

        fun drive(until: () -> Boolean) = repeat(30) { if (!until()) { main.idle(); Thread.sleep(5) } }
        radio.notifyConnection(address)
        drive { link.state == KnobLink.State.READY }
        assertEquals(KnobLink.State.READY, link.state)

        link.send(Message(ToKnob.HELLO).put(1, 1L))
        main.idle()
        assertEquals(1L, Receiver().feed(radio.latestWrittenBytes)!!.number(1))

        radio.gattCallback.onCharacteristicChanged(gatt, tx, Message(FromKnob.KEY).put(1, "next").pieces(20)[0])
        main.idle()
        assertEquals("next", got.single().text(1))

        radio.gattCallback.onConnectionStateChange(gatt, 8, BluetoothProfile.STATE_DISCONNECTED)
        main.idle()
        assertEquals(KnobLink.State.SEARCHING, link.state)
        main.idleFor(3, TimeUnit.SECONDS)
        assertEquals("a new try", 2, device.bluetoothGatts.size)
        link.close()
    }
}
