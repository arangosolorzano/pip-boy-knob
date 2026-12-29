package app.knobmanager

import android.Manifest
import android.annotation.SuppressLint
import android.app.Activity
import android.bluetooth.BluetoothDevice
import android.bluetooth.BluetoothManager
import android.bluetooth.le.ScanResult
import android.companion.AssociationInfo
import android.companion.AssociationRequest
import android.companion.BluetoothLeDeviceFilter
import android.companion.CompanionDeviceManager
import android.content.ComponentName
import android.content.Intent
import android.content.IntentSender
import android.net.Uri
import android.os.Build
import android.os.Bundle
import android.provider.Settings as System
import android.view.View
import android.view.WindowManager
import app.knobmanager.core.Message
import app.knobmanager.core.ToKnob
import java.util.regex.Pattern

/** Asks for what Android needs and sends the settings. The screen itself is in [Screen]. */
class MainActivity : Activity() {
    private lateinit var settings: Settings
    private lateinit var screen: Screen

    override fun onCreate(state: Bundle?) {
        super.onCreate(state)
        settings = Settings(this)
        screen = Screen(this, actions)
        screen.tab = state?.getInt("tab") ?: if (intent.action in HEALTH_WHY) Screen.HEALTH else Screen.KNOB
        setContentView(screen.root)
    }

    override fun onSaveInstanceState(state: Bundle) {
        super.onSaveInstanceState(state)
        state.putInt("tab", screen.tab)
    }

    override fun onResume() {
        super.onResume()
        Hub.onChange = ::show
        KnobService.start(this)
        HealthReader.refresh(this)
        Weather.locate(this)
        show()
    }

    override fun onPause() {
        Hub.onChange = null
        super.onPause()
    }

    private fun show() {
        // Keys and passwords are typed on two pages: no screenshots of them.
        val secret = screen.tab == Screen.KNOB || screen.tab == Screen.AI
        window.setFlags(if (secret) WindowManager.LayoutParams.FLAG_SECURE else 0, WindowManager.LayoutParams.FLAG_SECURE)
        screen.show(now())
    }

    private fun now() = Screen.State(
        link = Hub.state,
        paired = settings.knob != null,
        knob = Hub.knob,
        results = Hub.results.toMap(),
        bluetooth = KnobService.allowed(this),
        notices = Notices.allowed(this),
        apps = settings.seen.map { it to Notices.appName(this, it) }.sortedBy { it.second.lowercase() }
            .map { (id, name) -> Screen.App(id, name, id !in settings.muted) },
        healthSupported = HealthReader.supported,
        healthAllowed = HealthReader.any(this),
        backgroundMissing = Build.VERSION.SDK_INT >= 35 && !HealthReader.allowed(this, HealthReader.BACKGROUND),
        health = Hub.health,
        location = Weather.allowed(this),
        place = Hub.place ?: settings.place,
        forecast = Hub.forecast,
    )

    private val actions = object : Screen.Actions {
        override fun tabChanged() = show()
        override fun allowBluetooth() {
            if (Build.VERSION.SDK_INT < 31) return
            val wanted = mutableListOf(Manifest.permission.BLUETOOTH_CONNECT)
            if (Build.VERSION.SDK_INT >= 33) wanted += Manifest.permission.POST_NOTIFICATIONS // for the permanent notice
            requestPermissions(wanted.toTypedArray(), ASK)
        }

        override fun pair() = findKnob()
        override fun forget() {
            settings.knob = null
            KnobService.stop(this@MainActivity)
            show()
        }

        override fun sendWifi(name: String, password: String) = setting("wifi", "$name\n$password")
        override fun sendKey(key: String) = setting("ai_key", key.trim())
        override fun allowNotices() {
            val me = ComponentName(this@MainActivity, Notices::class.java).flattenToString()
            val one = Intent("android.settings.NOTIFICATION_LISTENER_DETAIL_SETTINGS") // Android 11
                .putExtra("android.provider.extra.NOTIFICATION_LISTENER_COMPONENT_NAME", me)
            if (Build.VERSION.SDK_INT < 30 || !open(one)) open(Intent(System.ACTION_NOTIFICATION_LISTENER_SETTINGS))
        }

        override fun appInfo() {
            open(Intent(System.ACTION_APPLICATION_DETAILS_SETTINGS, Uri.fromParts("package", packageName, null)))
        }

        override fun allowApp(id: String, on: Boolean) {
            settings.mute(id, !on)
            show()
        }

        override fun testNotice() = Hub.send(
            Message(ToKnob.ALERT).put(1, "Knob Manager").put(2, Texts.current.testTitle).put(3, Texts.current.testText).put(4, false),
        )

        override fun allowHealth() {
            val wanted = HealthReader.figures.toMutableList()
            if (Build.VERSION.SDK_INT >= 35) wanted += HealthReader.BACKGROUND
            requestPermissions(wanted.toTypedArray(), ASK)
        }

        override fun refreshHealth() = HealthReader.refresh(this@MainActivity)
        override fun allowLocation() = requestPermissions(arrayOf(Manifest.permission.ACCESS_COARSE_LOCATION), ASK)
        override fun getKey() {
            open(Intent(Intent.ACTION_VIEW, Uri.parse("https://aistudio.google.com/apikey")))
        }
    }

    private fun setting(name: String, value: String) {
        Hub.results.remove(name)
        Hub.send(Message(ToKnob.SETTING).put(1, name).put(2, value))
    }

    private fun open(i: Intent) = runCatching { startActivity(i) }.isSuccess

    override fun onRequestPermissionsResult(code: Int, asked: Array<out String>, answers: IntArray) {
        super.onRequestPermissionsResult(code, asked, answers)
        if (Manifest.permission.BLUETOOTH_CONNECT in asked && KnobService.allowed(this)) findKnob()
        HealthReader.refresh(this)
        Weather.locate(this)
        show()
    }

    // Finding the knob

    /** One already paired with this phone (by Chronos, for example) is used as it is; otherwise Android looks for it. */
    @SuppressLint("MissingPermission")
    private fun findKnob() {
        if (!KnobService.allowed(this)) return actions.allowBluetooth()
        val known = getSystemService(BluetoothManager::class.java)?.adapter?.bondedDevices?.firstOrNull { it.name == NAME }
        if (known != null) return use(known.address)
        val filter = BluetoothLeDeviceFilter.Builder().setNamePattern(Pattern.compile(Pattern.quote(NAME))).build()
        val request = AssociationRequest.Builder().addDeviceFilter(filter).build()
        getSystemService(CompanionDeviceManager::class.java)?.associate(request, found, null)
    }

    private val found = object : CompanionDeviceManager.Callback() {
        override fun onAssociationPending(sender: IntentSender) = choose(sender)

        @Deprecated("Android 12 and earlier")
        override fun onDeviceFound(sender: IntentSender) = choose(sender)
        override fun onFailure(error: CharSequence?) = show()
    }

    private fun choose(sender: IntentSender) {
        runCatching { startIntentSenderForResult(sender, FIND, null, 0, 0, 0) }
    }

    @Deprecated("The replacement needs a library")
    @Suppress("DEPRECATION")
    override fun onActivityResult(code: Int, result: Int, data: Intent?) {
        super.onActivityResult(code, result, data)
        if (code != FIND || result != RESULT_OK || data == null) return
        val address = if (Build.VERSION.SDK_INT >= 33) {
            data.getParcelableExtra(CompanionDeviceManager.EXTRA_ASSOCIATION, AssociationInfo::class.java)?.deviceMacAddress?.toString()
        } else {
            when (val d = data.getParcelableExtra<android.os.Parcelable>(CompanionDeviceManager.EXTRA_DEVICE)) {
                is ScanResult -> d.device.address
                is BluetoothDevice -> d.address
                else -> null
            }
        }
        if (address != null) use(address.uppercase())
    }

    private fun use(address: String) {
        settings.knob = address
        KnobService.start(this)
        show()
    }

    private companion object {
        const val NAME = "PIPBOY-KNOB"
        const val ASK = 1
        const val FIND = 2
        // Health Connect opens the app with these to explain what the data is for.
        val HEALTH_WHY = setOf("android.intent.action.VIEW_PERMISSION_USAGE", "androidx.health.ACTION_SHOW_PERMISSIONS_RATIONALE")
    }
}
