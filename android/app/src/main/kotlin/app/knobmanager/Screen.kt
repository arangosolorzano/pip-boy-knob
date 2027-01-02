package app.knobmanager

import android.annotation.SuppressLint
import android.content.Context
import android.content.res.ColorStateList
import android.graphics.Color
import android.graphics.Typeface
import android.graphics.drawable.GradientDrawable
import android.graphics.drawable.RippleDrawable
import android.os.Build
import android.text.InputType
import android.view.Gravity
import android.view.MotionEvent
import android.view.View
import android.view.ViewConfiguration
import android.view.ViewGroup.LayoutParams.MATCH_PARENT
import android.view.ViewGroup.LayoutParams.WRAP_CONTENT
import android.view.WindowInsets
import android.widget.Button
import android.widget.EditText
import android.widget.LinearLayout
import android.widget.ScrollView
import android.widget.SeekBar
import android.widget.TextView
import app.knobmanager.core.Chat
import app.knobmanager.core.Counter
import app.knobmanager.core.Forecast
import app.knobmanager.core.Health
import app.knobmanager.core.KnobState
import app.knobmanager.core.Place
import app.knobmanager.core.Quiet
import app.knobmanager.core.Station
import app.knobmanager.core.Update
import app.knobmanager.core.Week
import java.text.DateFormat
import java.util.Date
import kotlin.math.abs

/** The app's six pages, with the look of the knob. It only draws [State] and calls [Actions]. */
class Screen(private val c: Context, private val actions: Actions) {
    data class App(val id: String, val name: String, val on: Boolean)
    data class State(
        val link: KnobLink.State? = null,
        val paired: Boolean = false,
        val knob: Hub.Knob? = null,
        val results: Map<String, Boolean> = emptyMap(),
        val bluetooth: Boolean = false,
        val notices: Boolean = false,
        val apps: List<App> = emptyList(),
        val healthSupported: Boolean = true,
        val healthAllowed: Boolean = false,
        val backgroundMissing: Boolean = false,
        val health: Health? = null,
        val location: Boolean = false,
        val place: Place? = null,
        val forecast: Forecast? = null,
        val weatherFailed: Boolean = false,
        val state: KnobState? = null,
        val stations: List<Station>? = null,
        val playing: Int = -1,
        val update: Update? = null,
        val ringing: Boolean = false,
        val week: Week? = null,
        val keepChats: Boolean = true,
        val chats: List<Chat> = emptyList(),
    )

    interface Actions {
        /** Another page, or another part of it. */
        fun changed()
        fun allowBluetooth()
        fun pair()
        fun forget()
        fun sendWifi(name: String, password: String)
        fun sendKey(key: String)
        fun allowNotices()
        fun appInfo()
        fun allowApp(id: String, on: Boolean)
        fun testNotice()
        fun allowHealth()
        fun refreshHealth()
        fun allowLocation()
        fun getKey()
        fun brightness(v: Int)
        fun crt(v: Int)
        fun theme(amber: Boolean)
        fun lights(v: Int)
        fun language(v: Int)
        fun quiet(q: Quiet)
        fun pickQuiet(start: Boolean)
        fun findKnob(on: Boolean)
        fun drink(c: Counter, delta: Int)
        fun restart()
        fun update(install: Boolean)
        fun stations(list: List<Station>)
        fun play(station: Int)
        fun stopRinging()
        fun keepChats(on: Boolean)
        fun deleteChats()
    }

    private val t = Texts.current
    var tab = KNOB
    private var s = State()
    private val tabs = column()
    private val status = text("", 14f, DIM).apply { gravity = Gravity.CENTER }
    private val page = column().apply { pad(this, 20, 16, 20, 32) }
    private val scroll = ScrollView(c).apply { addView(page) }
    private var drawn: Any? = null

    // They stay the same while the page is drawn again, so what is being typed is not lost.
    private val network = field(t.network, secret = false)
    private val password = field(t.password, secret = true)
    private val key = field(t.key, secret = true)
    private val stationName = field(t.stationName, secret = false)
    private val stationUrl = field(t.stationUrl, secret = false)
    private var waiting = mutableSetOf<String>() // settings sent, without an answer yet

    private var newWifi = false
    private var newKey = false
    private var editing = false // the list of stations
    private var badStation = false
    private var beeping = false
    private var sure: String? = null // the button that has been pressed once and wants to be pressed again
    private var chatsShown = CHATS
    private var charted = Counter.WATER
    private var touching = false

    /** A password or a key can be typed on what is being shown. */
    val secret get() = password.parent != null || key.parent != null

    val root: View = Root(c).apply {
        orientation = LinearLayout.VERTICAL
        setBackgroundColor(BACK)
        addView(tabs)
        addView(status, LinearLayout.LayoutParams(MATCH_PARENT, WRAP_CONTENT))
        addView(View(c).apply { setBackgroundColor(FAINT) }, LinearLayout.LayoutParams(MATCH_PARENT, dp(1)).apply { topMargin = dp(10) })
        addView(scroll, LinearLayout.LayoutParams(MATCH_PARENT, 0, 1f))
        setOnApplyWindowInsetsListener { v, insets ->
            if (Build.VERSION.SDK_INT >= 30) {
                val i = insets.getInsets(WindowInsets.Type.systemBars() or WindowInsets.Type.displayCutout() or WindowInsets.Type.ime())
                v.setPadding(i.left, i.top, i.right, i.bottom)
            }
            insets
        }
        if (Build.VERSION.SDK_INT < 30) fitsSystemWindows = true
    }

    fun show(state: State) {
        s = state
        if ("wifi" in waiting && state.results["wifi"] == true) newWifi = false
        if ("ai_key" in waiting && state.results["ai_key"] == true) newKey = false
        waiting.removeAll(state.results.keys)
        if (touching) return // a button must not change under the finger: [Root] calls again when it is lifted
        // Repeated news must not take the focus or the place in the list, so each page looks only at what it shows.
        val figures = when (tab) {
            STATS -> state.state?.calm()
            KNOB -> state.state?.let { it.network to it.version }
            else -> null
        }
        val now = listOf(tab, state.copy(state = null), figures, waiting.toSet(), newWifi, newKey, editing, badStation, beeping, sure, chatsShown, charted)
        if (now == drawn) return
        val sameTab = (drawn as? List<*>)?.first() == tab
        val y = scroll.scrollY
        val focus = page.findFocus()
        drawn = now
        drawTabs()
        status.text = statusText()
        page.removeAllViews()
        if (s.ringing) button(t.stopRinging) { actions.stopRinging() }
        when (tab) {
            KNOB -> knob()
            STATS -> stats()
            HEALTH -> health()
            WEATHER -> weather()
            RADIO -> radio()
            AI -> ai()
        }
        scroll.scrollTo(0, if (sameTab) y else 0)
        if (sameTab) focus?.requestFocus()
    }

    private fun statusText() = when {
        !s.paired -> t.notPaired
        s.link == KnobLink.State.READY -> t.connected + (s.knob?.let { " · ${it.battery}%" } ?: "")
        s.link == KnobLink.State.OLD_FIRMWARE -> t.needsUpdate
        s.link == KnobLink.State.BLUETOOTH_OFF -> t.bluetoothOff
        else -> t.searching
    }

    private fun drawTabs() {
        tabs.removeAllViews()
        val row = LinearLayout(c).apply { gravity = Gravity.CENTER }
        listOf(t.knob, t.stats, t.health, t.weather, t.radio, t.ai).forEachIndexed { i, name ->
            row.addView(text(if (i == tab) "[$name]" else name, 13f, if (i == tab) BRIGHT else DIM).apply {
                gravity = Gravity.CENTER
                maxLines = 1
                minHeight = dp(52)
                pad(this, 5, 0, 5, 0)
                isSelected = i == tab
                contentDescription = name
                background = RippleDrawable(ColorStateList.valueOf(FAINT), null, box(Color.WHITE, Color.WHITE))
                setOnClickListener { go(i) }
            })
        }
        tabs.addView(row, LinearLayout.LayoutParams(MATCH_PARENT, WRAP_CONTENT))
    }

    private fun go(to: Int) {
        tab = to
        sure = null
        editing = false
        newWifi = false
        newKey = false
        actions.changed()
    }

    /** Draws again after something of the screen itself has changed. */
    private fun again(change: () -> Unit) {
        change()
        actions.changed()
    }

    private val ready get() = s.link == KnobLink.State.READY

    /** What to say instead of a page that needs the knob; null if it can be shown. */
    private fun without(what: Any?) = when {
        !ready -> t.connectFirst
        s.knob?.let { it.protocol < 2 } == true -> t.oldKnob
        what == null -> t.askingKnob
        else -> null
    }

    // Pages

    private fun knob() {
        if (!s.paired) {
            title(t.pair)
            body(t.pairHint)
            button(t.pair) { if (s.bluetooth) actions.pair() else actions.allowBluetooth() }
            return
        }
        if (!s.bluetooth) button(t.allow + " " + t.bluetooth.uppercase()) { actions.allowBluetooth() }
        val k = s.knob
        if (!ready || k == null) {
            body(t.knobAway)
            button(t.forget, quiet = true) { actions.forget() }
            return
        }
        title(if (k.wifi) t.online else t.offline)
        row(t.battery, "${k.battery}%" + if (k.onUsb) " " + t.onUsb else "")
        row(t.wifi, if (k.wifi) s.state?.network?.ifEmpty { null } ?: t.yes else t.no)
        row(t.ai, if (k.aiKey) t.aiReady else t.no)
        if (k.wifi && !newWifi) {
            if (s.results["wifi"] == true) body(t.wifiOk)
            button(t.otherWifi, quiet = true) { again { newWifi = true } }
        } else {
            title(t.wifiTitle)
            body(t.wifiWhy)
            page.addView(network)
            page.addView(password)
            send("wifi", t.wifiOk, t.wifiBad) {
                if (network.text.isBlank()) return@send false
                actions.sendWifi(network.text.toString().trim(), password.text.toString())
                password.text.clear()
                true
            }
            if (k.wifi) button(t.cancel, quiet = true) { again { newWifi = false } }
        }
        if (k.protocol < 2) {
            body(t.oldKnob, DIM)
        } else {
            title(t.findKnob)
            button(if (beeping) t.stop else t.beep) { beep(!beeping) }
            body(t.findPhoneHow, DIM)
            software()
        }
        button(t.forget, quiet = true) { actions.forget() }
    }

    private fun beep(on: Boolean) {
        beeping = on
        actions.findKnob(on)
        root.removeCallbacks(beepEnds)
        if (on) root.postDelayed(beepEnds, BEEP_MS)
        actions.changed()
    }

    private val beepEnds = Runnable { again { beeping = false } }

    private fun software() {
        title(t.software)
        row(t.version, s.state?.version)
        val u = s.update
        when (u?.phase) {
            Update.Phase.CHECKING -> return body(t.updateChecking)
            Update.Phase.DOWNLOADING -> return body(t.updateGetting + " ${u.percent}%")
            Update.Phase.INSTALLING -> return body(t.updateWriting + " ${u.percent}%")
            Update.Phase.RESTARTING -> return body(t.updateRestarting)
            Update.Phase.AVAILABLE -> {
                body(t.updateNew + " " + u.version, BRIGHT)
                body(t.updateHow)
                return button(t.updateInstall) { actions.update(true) }
            }
            Update.Phase.LATEST -> body(t.updateLatest)
            Update.Phase.FAILED -> body(t.updateFailed, BRIGHT)
            Update.Phase.IDLE, null -> Unit
        }
        button(t.updateCheck, quiet = true) { actions.update(false) }
    }

    private fun stats() {
        val k = s.state
        val why = without(k)
        if (why != null || k == null) {
            body(why ?: t.askingKnob)
        } else {
            title(t.state)
            s.knob?.let { row(t.battery, "${it.battery}%" + if (it.onUsb) " " + t.onUsb else "") }
            row(t.ram, "${k.ramFree} / ${k.ramTotal} KB " + t.freeWord)
            row(t.bigRam, "%.1f / %.1f MB ".format(k.bigRamFree / 1024.0, k.bigRamTotal / 1024.0) + t.freeWord)
            row(t.program, "%.1f / %.1f MB".format(k.program / 1024.0, k.programRoom / 1024.0))
            row(t.card, if (k.cardTotal > 0) "%,d / %,d MB".format(k.cardUsed, k.cardTotal) else t.no)
            row(t.wifi, if (k.network.isEmpty()) t.no else k.network)
            if (k.network.isNotEmpty()) row(t.signal, t.signals[when { k.signal >= -60 -> 2; k.signal >= -75 -> 1; else -> 0 }])
            row(t.bluetooth, if (k.pc) t.phoneAndPc else t.phone)
            row(t.uptime, "%d h %02d min".format(k.uptimeMinutes / 60, k.uptimeMinutes % 60))
            row(t.version, k.version)
            title(t.controls)
            slider(t.brightness, k.brightness, 5, 100, { "$it%" }, actions::brightness)
            slider(t.tvEffect, k.crt, 0, 128, { "${it * 100 / 128}%" }, actions::crt)
            choice(t.theme, if (k.amber) t.amber else t.green) { actions.theme(!k.amber) }
            choice(t.lights, t.lightModes[k.lights]) { actions.lights((k.lights + 1) % t.lightModes.size) }
            choice(t.language, if (k.language == 1) "Español" else "English") { actions.language(1 - k.language) }
            twice("restart", t.restart, t.restartSure) { actions.restart() }
        }
        title(t.alerts)
        if (why == null && k != null) {
            toggle(t.quiet, k.quiet.on) { actions.quiet(k.quiet.copy(on = !k.quiet.on)) }
            if (k.quiet.on) {
                choice(t.from, hour(k.quiet.from)) { actions.pickQuiet(true) }
                choice(t.to, hour(k.quiet.to)) { actions.pickQuiet(false) }
                body(t.quietWhy, DIM)
            }
        }
        alerts()
    }

    private fun hour(minutes: Int) = "%02d:%02d".format(minutes / 60, minutes % 60)

    private fun alerts() {
        body(t.alertsWhy)
        if (!s.notices) {
            button(t.allow) { actions.allowNotices() }
            body(t.alertsBlocked, DIM)
            button(t.appInfo, quiet = true) { actions.appInfo() }
            return
        }
        button(t.test) { actions.testNotice() }
        body(t.whichApps, BRIGHT)
        if (s.apps.isEmpty()) body(t.noAppsYet, DIM)
        for (app in s.apps) toggle(app.name, app.on) { actions.allowApp(app.id, !app.on) }
    }

    private fun health() {
        title(t.today)
        val week = s.week
        val why = when {
            !ready -> t.connectFirst
            s.knob?.let { it.protocol < 3 } == true -> t.oldKnob
            week == null -> t.noDate
            else -> null
        }
        if (why != null) body(why, DIM)
        else if (week != null) drinks(week)
        title(t.body)
        body()
    }

    private fun drinks(week: Week) {
        for (counter in Counter.entries) {
            if (counter.setting == null) continue
            val name = t.counters[counter.ordinal]
            page.addView(LinearLayout(c).apply {
                minimumHeight = dp(52)
                gravity = Gravity.CENTER_VERTICAL
                addView(text(name, 16f, MAIN), LinearLayout.LayoutParams(0, WRAP_CONTENT, 1f))
                addView(small("[-]", "$name, ${t.less}") { actions.drink(counter, -1) })
                addView(text("${week.of(counter).last()}", 20f, BRIGHT).apply {
                    gravity = Gravity.CENTER
                    minWidth = dp(44)
                })
                addView(small("[+]", "$name, ${t.more}") { actions.drink(counter, 1) })
            }, wide(0))
        }
        title(t.lastDays)
        val counts = week.of(charted)
        choice(t.show, t.counters[charted.ordinal]) { again { charted = Counter.entries[(charted.ordinal + 1) % Counter.entries.size] } }
        val top = maxOf(1, counts.max())
        page.addView(LinearLayout(c).apply {
            gravity = Gravity.BOTTOM
            week.days.forEachIndexed { i, day ->
                val n = counts[i]
                addView(column().apply {
                    gravity = Gravity.CENTER_HORIZONTAL
                    addView(text(if (n >= 1000) "%.1fk".format(n / 1000.0) else if (n > 0) "$n" else "", 12f, BRIGHT).apply { gravity = Gravity.CENTER })
                    addView(View(c).apply { setBackgroundColor(if (i == 6) BRIGHT else MAIN) },
                        LinearLayout.LayoutParams(dp(28), dp(2 + 88 * n / top)))
                    addView(text(t.weekdays[day.date.dayOfWeek.value % 7], 12f, DIM).apply { gravity = Gravity.CENTER })
                    contentDescription = t.weekdays[day.date.dayOfWeek.value % 7] + ", $n"
                }, LinearLayout.LayoutParams(0, WRAP_CONTENT, 1f))
            }
        }, wide(8, 8))
        row(t.total, "%,d".format(counts.sum()))
        row(t.perDay, if (charted == Counter.STEPS) "%,d".format(counts.sum() / 7) else "%.1f".format(counts.sum() / 7.0))
    }

    private fun body() {
        if (!s.healthSupported) return body(t.healthOld)
        val h = s.health
        if (s.healthAllowed) {
            row(t.steps, h?.steps?.get(h.day)?.let { "%,d".format(it) })
            row(t.distance, h?.metres?.let { "%.1f km".format(it / 1000.0) })
            row(t.energy, h?.kcal?.let { "%,d kcal".format(it) })
            row(t.heart, h?.heart?.let { "$it bpm" })
            row(t.sleep, h?.sleepMinutes?.let { "%d h %02d min".format(it / 60, it % 60) })
            if (h == null) body(t.healthEmpty, DIM)
            button(t.refresh) { actions.refreshHealth() }
        }
        body(t.healthWhy, if (s.healthAllowed) DIM else MAIN)
        if (!s.healthAllowed) button(t.allow) { actions.allowHealth() }
        else if (s.backgroundMissing) button(t.allow + ": " + t.background.uppercase(), quiet = true) { actions.allowHealth() }
    }

    private fun weather() {
        val f = s.forecast
        val name = s.place?.name.orEmpty()
        if (name.isNotEmpty()) title(name.uppercase())
        if (f != null) {
            val now = f.days[0]
            page.addView(text("${now.now}°", 56f, BRIGHT).apply { gravity = Gravity.CENTER }, wide(8))
            page.addView(text(t.skies[now.icon], 18f, MAIN).apply { gravity = Gravity.CENTER }, wide(0, 12))
            for (d in f.days) row(t.weekdays[d.weekday] + "  " + t.skies[d.icon], "${d.high}° / ${d.low}°")
        } else if (s.location) {
            body(if (s.weatherFailed) t.noWeather else t.gettingWeather)
        }
        body(t.weatherWhy, if (s.location) DIM else MAIN)
        if (!s.location) button(t.allow + ": " + t.location.uppercase()) { actions.allowLocation() }
    }

    private fun radio() {
        val list = s.stations
        without(list)?.let { return body(it) }
        if (list == null) return
        if (s.knob?.wifi == false) body(t.radioNeedsWifi, BRIGHT)
        if (!editing) {
            body(t.radioHow)
            list.forEachIndexed { i, station ->
                val on = i == s.playing
                choice(station.name + if (station.detail.isEmpty()) "" else "  " + station.detail, if (on) t.stop else t.play, lit = on) {
                    actions.play(if (on) -1 else i)
                }
            }
            button(t.editStations, quiet = true) { again { editing = true } }
            return
        }
        list.forEachIndexed { i, station ->
            page.addView(LinearLayout(c).apply {
                minimumHeight = dp(52)
                gravity = Gravity.CENTER_VERTICAL
                addView(text(station.name, 16f, MAIN), LinearLayout.LayoutParams(0, WRAP_CONTENT, 1f))
                if (i > 0) addView(small("[↑]", t.moveUp + ", " + station.name) {
                    actions.stations(list.toMutableList().apply { add(i - 1, removeAt(i)) })
                })
                // An empty list would bring back the original ones.
                if (list.size > 1) addView(small("[X]", t.remove + ", " + station.name) { actions.stations(list - station) })
            }, wide(0))
        }
        if (list.size < Station.MAX) {
            title(t.addStation)
            body(t.stationRules)
            page.addView(stationName)
            page.addView(stationUrl)
            if (badStation) body(t.stationBad, BRIGHT)
            button(t.add) {
                val new = Station(stationName.text.toString().trim(), "", stationUrl.text.toString().trim())
                badStation = new.name.isEmpty() || !Station.canPlay(new.url)
                if (badStation) return@button actions.changed()
                stationName.text.clear()
                stationUrl.text.clear()
                actions.stations(list + new)
            }
        }
        if (s.results["stations"] == false) body(t.stationsRefused, BRIGHT)
        twice("stations", t.originalStations, t.originalSure) { actions.stations(emptyList()) }
        button(t.done) { again { editing = false; badStation = false } }
    }

    private fun ai() {
        val k = s.knob
        if (k?.aiKey == true && !newKey) {
            title(t.aiReadyLong)
            body(if (k.wifi) t.aiHow else t.aiNeedsWifi)
            if (s.results["ai_key"] == true) body(t.keyOk)
            button(t.changeKey, quiet = true) { again { newKey = true } }
        } else if (!ready || k == null) {
            body(t.connectFirst)
        } else {
            title(if (k.aiKey) t.changeKey else t.aiMissing)
            body(t.aiWhy)
            button(t.getKey, quiet = true) { actions.getKey() }
            page.addView(key)
            send("ai_key", t.keyOk, t.keyBad) {
                if (key.text.isBlank()) return@send false
                actions.sendKey(key.text.toString())
                key.text.clear()
                true
            }
            body(t.keyStored, DIM)
            if (k.aiKey) button(t.cancel, quiet = true) { again { newKey = false } }
        }
        title(t.history)
        toggle(t.keepChats, s.keepChats) { actions.keepChats(!s.keepChats) }
        body(t.historyWhy, DIM)
        if (s.chats.isEmpty()) return body(t.noChats)
        val dates = DateFormat.getDateTimeInstance(DateFormat.MEDIUM, DateFormat.SHORT)
        for (chat in s.chats.take(chatsShown)) {
            if (chat.time > 0) page.addView(text(dates.format(Date(chat.time * 1000)), 13f, DIM), wide(18))
            page.addView(text("> " + chat.question, 15f, BRIGHT).apply { setTextIsSelectable(true) }, wide(if (chat.time > 0) 4 else 18))
            page.addView(text(chat.answer, 15f, MAIN).apply { setLineSpacing(0f, 1.25f); setTextIsSelectable(true) }, wide(4, 8))
        }
        if (s.chats.size > chatsShown) button(t.older, quiet = true) { again { chatsShown += CHATS } }
        twice("chats", t.deleteChats, t.deleteSure) { actions.deleteChats() }
    }

    // Pieces

    /** Button for a setting, with what became of the last one. */
    private fun send(name: String, ok: String, bad: String, go: () -> Boolean) {
        if (s.link != KnobLink.State.READY) return body(t.connectFirst, DIM)
        button(t.send) {
            if (go()) {
                waiting += name
                show(s.copy(results = s.results - name))
            }
        }
        when {
            name in waiting -> body(t.sent)
            s.results[name] == true -> body(ok, BRIGHT)
            s.results[name] == false -> body(bad, BRIGHT)
        }
    }

    private fun title(s: String) = page.addView(text(s, 16f, BRIGHT).apply {
        if (Build.VERSION.SDK_INT >= 28) isAccessibilityHeading = true
    }, wide(20, 8))

    private fun body(s: String, color: Int = MAIN) = page.addView(text(s, 15f, color).apply { setLineSpacing(0f, 1.25f) }, wide(8, 8))

    private fun row(name: String, value: String?) = page.addView(LinearLayout(c).apply {
        minimumHeight = dp(40)
        gravity = Gravity.CENTER_VERTICAL
        addView(text(name, 16f, MAIN), LinearLayout.LayoutParams(0, WRAP_CONTENT, 1f))
        addView(text(value ?: "--", 16f, BRIGHT))
    }, wide(0))

    private fun toggle(name: String, on: Boolean, tap: () -> Unit) = page.addView(LinearLayout(c).apply {
        minimumHeight = dp(52)
        gravity = Gravity.CENTER_VERTICAL
        addView(text(name, 16f, if (on) MAIN else DIM), LinearLayout.LayoutParams(0, WRAP_CONTENT, 1f))
        addView(text(if (on) "[X]" else "[ ]", 18f, if (on) BRIGHT else DIM))
        background = RippleDrawable(ColorStateList.valueOf(FAINT), null, box(Color.WHITE, Color.WHITE))
        contentDescription = name + ", " + if (on) t.yes else t.no
        setOnClickListener { tap() }
    }, wide(0))

    /** A row with a value that a tap changes. */
    private fun choice(name: String, value: String, lit: Boolean = false, tap: () -> Unit) = page.addView(LinearLayout(c).apply {
        minimumHeight = dp(52)
        gravity = Gravity.CENTER_VERTICAL
        addView(text(name, 16f, if (lit) BRIGHT else MAIN), LinearLayout.LayoutParams(0, WRAP_CONTENT, 1f))
        addView(text("[$value]", 16f, BRIGHT))
        background = RippleDrawable(ColorStateList.valueOf(FAINT), null, box(Color.WHITE, Color.WHITE))
        contentDescription = "$name, $value"
        setOnClickListener { tap() }
    }, wide(0))

    private fun small(face: String, name: String, tap: () -> Unit) = text(face, 18f, BRIGHT).apply {
        gravity = Gravity.CENTER
        minWidth = dp(52)
        minHeight = dp(52)
        contentDescription = name
        background = RippleDrawable(ColorStateList.valueOf(FAINT), null, box(Color.WHITE, Color.WHITE))
        setOnClickListener { tap() }
    }

    /** It is sent when the finger is lifted, not at every step. */
    private fun slider(name: String, value: Int, min: Int, max: Int, say: (Int) -> String, set: (Int) -> Unit) {
        val shown = text(say(value), 16f, BRIGHT)
        page.addView(LinearLayout(c).apply {
            addView(text(name, 16f, MAIN), LinearLayout.LayoutParams(0, WRAP_CONTENT, 1f))
            addView(shown)
        }, wide(10))
        page.addView(SeekBar(c).apply {
            this.max = max - min
            progress = value - min
            progressTintList = ColorStateList.valueOf(MAIN)
            progressBackgroundTintList = ColorStateList.valueOf(DIM)
            thumbTintList = ColorStateList.valueOf(BRIGHT)
            contentDescription = name
            minimumHeight = dp(48)
            setOnSeekBarChangeListener(object : SeekBar.OnSeekBarChangeListener {
                private var dragging = false
                override fun onStartTrackingTouch(b: SeekBar) { dragging = true }
                override fun onProgressChanged(b: SeekBar, p: Int, byUser: Boolean) {
                    shown.text = say(p + min)
                    if (byUser && !dragging) set(p + min) // keys and screen readers
                }

                override fun onStopTrackingTouch(b: SeekBar) {
                    dragging = false
                    set(b.progress + min)
                }
            })
        }, wide(0, 4))
    }

    /** For what cannot be undone: the first tap asks. */
    private fun twice(id: String, name: String, ask: String, go: () -> Unit) = button(if (sure == id) ask else name, quiet = sure != id) {
        if (sure == id) {
            sure = null
            go()
        } else {
            sure = id
        }
        actions.changed()
    }

    private fun button(name: String, quiet: Boolean = false, tap: () -> Unit) = page.addView(Button(c).apply {
        text = name
        textSize = 15f
        typeface = MONO
        isAllCaps = false
        stateListAnimator = null
        minHeight = dp(52)
        setTextColor(if (quiet) MAIN else BACK)
        val face = if (quiet) box(BACK, FAINT) else box(MAIN, MAIN)
        background = RippleDrawable(ColorStateList.valueOf(if (quiet) FAINT else BRIGHT), face, null)
        setOnClickListener { tap() }
    }, wide(10, 10))

    private fun field(name: String, secret: Boolean) = EditText(c).apply {
        hint = name
        textSize = 16f
        typeface = MONO
        setTextColor(BRIGHT)
        setHintTextColor(DIM)
        pad(this, 14, 8, 14, 8)
        background = box(BACK, FAINT)
        inputType = InputType.TYPE_CLASS_TEXT or
            if (secret) InputType.TYPE_TEXT_VARIATION_PASSWORD else InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS
        typeface = MONO // the password type changes it
        minHeight = dp(52)
        importantForAutofill = View.IMPORTANT_FOR_AUTOFILL_NO // a password manager must not keep them for this app
        isSaveEnabled = false
        layoutParams = wide(6, 6)
    }

    private fun text(s: String, size: Float, color: Int) = TextView(c).apply {
        text = s
        textSize = size
        typeface = MONO
        setTextColor(color)
    }

    /** Changes the page when a finger moves sideways, and keeps the page still while it is being touched. */
    private inner class Root(c: Context) : LinearLayout(c) {
        private val slop = ViewConfiguration.get(c).scaledTouchSlop * 2
        private var x = 0f
        private var y = 0f
        private var free = false // the finger is not on something that moves sideways by itself

        override fun dispatchTouchEvent(e: MotionEvent): Boolean {
            if (e.actionMasked == MotionEvent.ACTION_DOWN) {
                touching = true
                x = e.rawX
                y = e.rawY
                free = !onSlider(page, e.rawX.toInt(), e.rawY.toInt())
            }
            val used = super.dispatchTouchEvent(e)
            if (e.actionMasked == MotionEvent.ACTION_UP || e.actionMasked == MotionEvent.ACTION_CANCEL) {
                touching = false
                post { show(s) } // after the click
            }
            return used
        }

        private fun sideways(e: MotionEvent) = free && abs(e.rawX - x) > slop && abs(e.rawX - x) > 2 * abs(e.rawY - y)

        override fun onInterceptTouchEvent(e: MotionEvent) = e.actionMasked == MotionEvent.ACTION_MOVE && sideways(e)

        @SuppressLint("ClickableViewAccessibility") // the tabs do the same with a tap
        override fun onTouchEvent(e: MotionEvent): Boolean {
            if (e.actionMasked == MotionEvent.ACTION_UP && sideways(e) && abs(e.rawX - x) > dp(SWIPE)) {
                val to = tab + if (e.rawX < x) 1 else -1
                touching = false
                if (to in KNOB..AI) go(to)
            }
            return true
        }

        private fun onSlider(v: View, x: Int, y: Int): Boolean = when (v) {
            is SeekBar, is EditText -> IntArray(2).let { at ->
                v.getLocationOnScreen(at)
                x in at[0]..at[0] + v.width && y in at[1]..at[1] + v.height
            }
            is android.view.ViewGroup -> (0 until v.childCount).any { onSlider(v.getChildAt(it), x, y) }
            else -> false
        }
    }

    private fun column() = LinearLayout(c).apply { orientation = LinearLayout.VERTICAL }
    private fun wide(top: Int, bottom: Int = 0) =
        LinearLayout.LayoutParams(MATCH_PARENT, WRAP_CONTENT).apply { setMargins(0, dp(top), 0, dp(bottom)) }

    private fun box(fill: Int, line: Int) = GradientDrawable().apply {
        setColor(fill)
        setStroke(dp(2), line)
    }

    private fun pad(v: View, l: Int, top: Int, r: Int, b: Int) = v.setPadding(dp(l), dp(top), dp(r), dp(b))
    private fun dp(n: Int) = (n * c.resources.displayMetrics.density + 0.5f).toInt()

    companion object {
        const val KNOB = 0
        const val STATS = 1
        const val HEALTH = 2
        const val WEATHER = 3
        const val RADIO = 4
        const val AI = 5
        private const val CHATS = 20 // shown at a time
        private const val BEEP_MS = 15_000L // what the knob beeps
        private const val SWIPE = 48
        private val MONO = Typeface.MONOSPACE

        // The knob's amber theme.
        private val BACK = Color.rgb(0x18, 0x10, 0x00)
        private val MAIN = Color.rgb(0xFF, 0xA1, 0x1A)
        private val BRIGHT = Color.rgb(0xFF, 0xC1, 0x66)
        private val DIM = Color.rgb(0xC4, 0x7E, 0x18)
        private val FAINT = Color.rgb(0x6B, 0x43, 0x0A)
    }
}
