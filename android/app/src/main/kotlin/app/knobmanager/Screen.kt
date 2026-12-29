package app.knobmanager

import android.content.Context
import android.content.res.ColorStateList
import android.graphics.Color
import android.graphics.Typeface
import android.graphics.drawable.GradientDrawable
import android.graphics.drawable.RippleDrawable
import android.os.Build
import android.text.InputType
import android.view.Gravity
import android.view.View
import android.view.ViewGroup.LayoutParams.MATCH_PARENT
import android.view.ViewGroup.LayoutParams.WRAP_CONTENT
import android.view.WindowInsets
import android.widget.Button
import android.widget.EditText
import android.widget.LinearLayout
import android.widget.ScrollView
import android.widget.TextView
import app.knobmanager.core.Forecast
import app.knobmanager.core.Health
import app.knobmanager.core.Place

/** The app's five pages, with the look of the knob. It only draws [State] and calls [Actions]. */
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
    )

    interface Actions {
        fun tabChanged()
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
    private var waiting = mutableSetOf<String>() // settings sent, without an answer yet

    val root: View = column().apply {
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
        waiting.removeAll(state.results.keys)
        // Repeated news must not take the focus or the place in the list.
        val now = listOf(tab, state, waiting.toSet())
        if (now == drawn) return
        val sameTab = (drawn as? List<*>)?.first() == tab
        val y = scroll.scrollY
        val focus = page.findFocus()
        drawn = now
        drawTabs()
        status.text = statusText()
        page.removeAllViews()
        when (tab) {
            KNOB -> knob()
            ALERTS -> alerts()
            HEALTH -> health()
            WEATHER -> weather()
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
        listOf(t.knob, t.alerts, t.health, t.weather, t.ai).forEachIndexed { i, name ->
            row.addView(text(if (i == tab) "[$name]" else name, 13f, if (i == tab) BRIGHT else DIM).apply {
                gravity = Gravity.CENTER
                maxLines = 1
                minHeight = dp(52)
                pad(this, 5, 0, 5, 0)
                isSelected = i == tab
                contentDescription = name
                background = RippleDrawable(ColorStateList.valueOf(FAINT), null, box(Color.WHITE, Color.WHITE))
                setOnClickListener {
                    tab = i
                    actions.tabChanged()
                }
            })
        }
        tabs.addView(row, LinearLayout.LayoutParams(MATCH_PARENT, WRAP_CONTENT))
    }

    // Pages

    private fun knob() {
        if (!s.paired) {
            title(t.pair)
            body(t.pairHint)
            button(t.pair) { if (s.bluetooth) actions.pair() else actions.allowBluetooth() }
            return
        }
        s.knob?.let {
            row(t.battery, "${it.battery}%" + if (it.onUsb) " " + t.onUsb else "")
            row(t.wifi, if (it.wifi) t.yes else t.no)
            row(t.ai, if (it.aiKey) t.yes else t.no)
        }
        if (!s.bluetooth) button(t.allow + " " + t.bluetooth.uppercase()) { actions.allowBluetooth() }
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
        button(t.forget, quiet = true) { actions.forget() }
    }

    private fun alerts() {
        body(t.alertsWhy)
        if (!s.notices) {
            button(t.allow) { actions.allowNotices() }
            body(t.alertsBlocked, DIM)
            button(t.appInfo, quiet = true) { actions.appInfo() }
            return
        }
        button(t.test) { actions.testNotice() }
        title(t.whichApps)
        if (s.apps.isEmpty()) body(t.noAppsYet, DIM)
        for (app in s.apps) toggle(app.name, app.on) { actions.allowApp(app.id, !app.on) }
    }

    private fun health() {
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
            body(t.noWeather)
        }
        body(t.weatherWhy, if (s.location) DIM else MAIN)
        if (!s.location) button(t.allow + ": " + t.location.uppercase()) { actions.allowLocation() }
    }

    private fun ai() {
        s.knob?.let { title(if (it.aiKey) t.aiReady else t.aiMissing) }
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
        const val ALERTS = 1
        const val HEALTH = 2
        const val WEATHER = 3
        const val AI = 4
        private val MONO = Typeface.MONOSPACE

        // The knob's amber theme.
        private val BACK = Color.rgb(0x18, 0x10, 0x00)
        private val MAIN = Color.rgb(0xFF, 0xA1, 0x1A)
        private val BRIGHT = Color.rgb(0xFF, 0xC1, 0x66)
        private val DIM = Color.rgb(0xC4, 0x7E, 0x18)
        private val FAINT = Color.rgb(0x6B, 0x43, 0x0A)
    }
}
