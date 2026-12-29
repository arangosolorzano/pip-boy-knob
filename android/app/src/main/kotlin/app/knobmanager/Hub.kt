package app.knobmanager

import android.os.Handler
import android.os.Looper
import app.knobmanager.core.Forecast
import app.knobmanager.core.FromKnob
import app.knobmanager.core.Health
import app.knobmanager.core.Message
import app.knobmanager.core.Place

/**
 * Where the parts meet: the service puts the link here; notices, music, health and weather leave what they have; the
 * screen shows it. Main thread only, except [post]. It all lives in memory.
 */
object Hub {
    private val main = Handler(Looper.getMainLooper())

    var link: KnobLink? = null
        set(v) {
            field = v
            knob = null
            changed()
        }
    val state: KnobLink.State? get() = link?.state

    data class Knob(val battery: Int, val onUsb: Boolean, val wifi: Boolean, val aiKey: Boolean)

    var knob: Knob? = null
        private set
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

    fun weather(f: Forecast?, p: Place) {
        if (p != place) send(p.message())
        place = p
        if (f != null) {
            forecast = f
            send(f.message(p.name))
        }
        changed()
    }

    fun received(m: Message) {
        when (m.type) {
            FromKnob.STATUS -> knob = Knob(
                battery = m.number(2)?.toInt()?.coerceIn(0, 100) ?: 0,
                onUsb = m.number(3) == 1L,
                wifi = m.number(4) == 1L,
                aiKey = m.number(5) == 1L,
            )
            FromKnob.KEY -> onKey?.invoke(m.text(1))
            FromKnob.VOLUME -> onVolume?.invoke(m.number(1)?.toInt()?.coerceIn(-15, 15) ?: 0)
            FromKnob.RESULT -> results[m.text(1)] = m.number(2) == 1L
        }
        changed()
    }

    private fun same(a: Message, b: Message?) =
        b != null && a.pieces(4096 * 2).zip(b.pieces(4096 * 2)).all { (x, y) -> x.contentEquals(y) }
}
