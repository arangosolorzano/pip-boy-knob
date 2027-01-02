package app.knobmanager

import android.os.Handler
import android.os.Looper
import app.knobmanager.core.Chat
import app.knobmanager.core.Counter
import app.knobmanager.core.Forecast
import app.knobmanager.core.FromKnob
import app.knobmanager.core.Health
import app.knobmanager.core.Message
import app.knobmanager.core.KnobState
import app.knobmanager.core.Place
import app.knobmanager.core.Station
import app.knobmanager.core.ToKnob
import app.knobmanager.core.Update
import app.knobmanager.core.Week

/**
 * Where the parts meet: the service puts the link here; notices, music, health and weather leave what they have; the
 * screen shows it. Main thread only, except [post]. It all lives in memory.
 */
object Hub {
    private val main = Handler(Looper.getMainLooper())

    var link: KnobLink? = null
        set(v) {
            field = v
            forgetKnob()
            changed()
        }
    val state: KnobLink.State? get() = link?.state

    data class Knob(val battery: Int, val onUsb: Boolean, val wifi: Boolean, val aiKey: Boolean, val protocol: Int = 2)

    var knob: Knob? = null
        private set
    var knobState: KnobState? = null
        private set
    var stations: List<Station>? = null
        private set
    /** Position in [stations] of the one that plays, or -1. */
    var playing = -1
        private set
    var update: Update? = null
        private set

    /** The drinks. Null if the knob has not said, or does not know what day it is. */
    var week: Week? = null
        private set
    private var drinksSent = 0 // without an answer yet: until then the knob speaks of the time before

    fun drink(c: Counter, delta: Int) {
        week = week?.add(c, delta) ?: return
        drinksSent++
        set(c.setting ?: return, "$delta")
    }

    /** Result of the last setting sent, by name. Absent while waiting. */
    val results = mutableMapOf<String, Boolean>()

    /** What the knob is showing: it gets it again each time it connects. */
    var music: Message? = null
        private set
    var route: Message? = null
        private set
    var health: Health? = null
        private set
    var forecast: Forecast? = null
        private set
    var place: Place? = null
        private set

    var onChange: (() -> Unit)? = null // the screen, while it is visible
    /** True when it has been stored. */
    var onChat: ((Chat) -> Boolean)? = null
    var onFind: ((Boolean) -> Unit)? = null
    var onKey: ((String) -> Unit)? = null
    var onVolume: ((Int) -> Unit)? = null

    fun post(what: Hub.() -> Unit) {
        main.post { what() }
    }

    fun changed() = onChange?.invoke() ?: Unit

    fun send(m: Message) = link?.send(m) ?: Unit

    fun music(m: Message) {
        if (same(m, music)) return
        music = m
        send(m)
    }

    fun route(m: Message) {
        if (same(m, route)) return
        route = m
        send(m)
    }

    fun health(h: Health) {
        health = h
        send(h.message())
        changed()
    }

    /** It did not answer. */
    var weatherFailed = false
        private set

    /** The last one, from before the app was closed. */
    fun remember(f: Forecast, p: Place) {
        if (forecast != null) return
        forecast = f
        place = place ?: p
    }

    fun noWeather() {
        weatherFailed = true
        changed()
    }

    fun weather(f: Forecast?, p: Place) {
        weatherFailed = f == null
        if (p != place) send(p.message())
        place = p
        if (f != null) {
            forecast = f
            send(f.message(p.name))
        }
        changed()
    }

    /** Changes something of the knob; the screen shows it at once and the knob confirms it later. */
    fun set(name: String, value: String, now: KnobState.() -> KnobState = { this }) {
        knobState = knobState?.now()
        results.remove(name)
        send(Message(ToKnob.SETTING).put(1, name).put(2, value))
        changed()
    }

    fun setStations(list: List<Station>) {
        stations = list
        set("stations", Station.text(list))
    }

    fun ask(what: String = "state") = send(Message(ToKnob.ASK).put(1, what))

    private fun forgetKnob() {
        knob = null
        knobState = null
        stations = null
        playing = -1
        update = null
        week = null
        drinksSent = 0
    }

    fun received(m: Message) {
        when (m.type) {
            FromKnob.STATUS -> knob = Knob(
                battery = m.number(2)?.toInt()?.coerceIn(0, 100) ?: 0,
                onUsb = m.number(3) == 1L,
                wifi = m.number(4) == 1L,
                aiKey = m.number(5) == 1L,
                protocol = m.number(1)?.toInt() ?: 1,
            )
            FromKnob.KEY -> onKey?.invoke(m.text(1))
            FromKnob.VOLUME -> onVolume?.invoke(m.number(1)?.toInt()?.coerceIn(-15, 15) ?: 0)
            FromKnob.RESULT -> {
                results[m.text(1)] = m.number(2) == 1L
                if (Counter.entries.any { it.setting == m.text(1) } && drinksSent > 0) drinksSent--
            }
            FromKnob.WEEK -> if (drinksSent == 0) week = Week.parse(m.text(1))
            FromKnob.FIND -> onFind?.invoke(m.number(1) == 1L)
            FromKnob.STATE -> knobState = KnobState.parse(m) ?: knobState
            FromKnob.STATIONS -> {
                stations = Station.parse(m.text(1))
                playing = m.number(2)?.toInt() ?: -1
            }
            FromKnob.UPDATE -> update = Update.parse(m)
            FromKnob.CHAT -> if (onChat?.invoke(Chat(m.number(2) ?: 0, m.text(3), m.text(4))) == true) {
                send(Message(ToKnob.CHAT_KEPT).put(1, m.text(1)))
            }
        }
        changed()
    }

    private fun same(a: Message, b: Message?) =
        b != null && a.pieces(4096 * 2).zip(b.pieces(4096 * 2)).all { (x, y) -> x.contentEquals(y) }
}
