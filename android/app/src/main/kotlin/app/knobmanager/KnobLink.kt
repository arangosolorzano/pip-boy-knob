package app.knobmanager

import android.annotation.SuppressLint
import android.bluetooth.BluetoothDevice
import android.bluetooth.BluetoothGatt
import android.bluetooth.BluetoothGattCallback
import android.bluetooth.BluetoothGattCharacteristic
import android.bluetooth.BluetoothGattDescriptor
import android.bluetooth.BluetoothGattService
import android.bluetooth.BluetoothManager
import android.bluetooth.BluetoothProfile
import android.bluetooth.BluetoothStatusCodes
import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent
import android.content.IntentFilter
import android.os.Build
import android.os.Handler
import android.os.Looper
import app.knobmanager.core.Link
import app.knobmanager.core.Message
import app.knobmanager.core.Outbox
import app.knobmanager.core.Receiver
import java.util.UUID

/**
 * The Bluetooth connection with one knob. It keeps trying until [close]. Everything runs on the main thread; Android
 * allows one operation at a time, so each one starts when the one before has finished.
 */
@SuppressLint("MissingPermission") // only created once Bluetooth is allowed
class KnobLink(
    private val context: Context,
    private val address: String,
    private val onState: (State) -> Unit,
    private val onMessage: (Message) -> Unit,
) {
    enum class State { SEARCHING, READY, OLD_FIRMWARE, BLUETOOTH_OFF }

    private val main = Handler(Looper.getMainLooper())
    private val adapter = context.getSystemService(BluetoothManager::class.java)?.adapter
    private val outbox = Outbox()
    private val receiver = Receiver()
    private var gatt: BluetoothGatt? = null
    private var rx: BluetoothGattCharacteristic? = null
    private var mtu = 23
    private var writing = false
    private var refreshed = false
    private var closed = false
    private var retryMs = FIRST_RETRY_MS

    var state = State.SEARCHING
        private set(v) {
            if (field == v) return
            field = v
            onState(v)
        }

    private val events = object : BroadcastReceiver() {
        override fun onReceive(c: Context, i: Intent) {
            when (i.action) {
                android.bluetooth.BluetoothAdapter.ACTION_STATE_CHANGED -> if (adapter?.isEnabled == true) connect() else drop()
                BluetoothDevice.ACTION_BOND_STATE_CHANGED -> {
                    val bonded = i.getIntExtra(BluetoothDevice.EXTRA_BOND_STATE, 0) == BluetoothDevice.BOND_BONDED
                    val g = gatt ?: return
                    if (bonded && rx == null && g.device.bondState == BluetoothDevice.BOND_BONDED) start(g)
                }
            }
        }
    }

    fun send(m: Message) {
        if (state != State.READY) return // the service sends everything again on connecting
        outbox.add(m)
        write()
    }

    fun close() {
        closed = true
        context.unregisterReceiver(events)
        drop()
    }

    private fun connect() {
        main.removeCallbacks(retry)
        if (closed || gatt != null) return
        if (adapter?.isEnabled != true) {
            state = State.BLUETOOTH_OFF
            return
        }
        state = State.SEARCHING
        // autoConnect: Android waits for the knob for as long as it takes, using little battery.
        gatt = adapter.getRemoteDevice(address).connectGatt(context, true, callback, BluetoothDevice.TRANSPORT_LE)
        if (gatt == null) later()
    }

    private val retry = Runnable { connect() }

    private fun later() {
        main.removeCallbacks(retry)
        if (closed) return
        main.postDelayed(retry, retryMs)
        retryMs = minOf(retryMs * 2, LAST_RETRY_MS)
    }

    private fun drop() {
        gatt?.close()
        gatt = null
        rx = null
        writing = false
        outbox.clear()
        receiver.reset()
        state = if (adapter?.isEnabled == true) State.SEARCHING else State.BLUETOOTH_OFF
    }

    /** Connected and paired: ask for long messages, then look for our service. */
    private fun start(g: BluetoothGatt) {
        if (!g.requestMtu(517)) g.discoverServices()
    }

    private fun discovered(g: BluetoothGatt) {
        val service: BluetoothGattService? = g.getService(UUID.fromString(Link.SERVICE))
        val tx = service?.getCharacteristic(UUID.fromString(Link.TX))
        if (service == null || tx == null) {
            // Android remembers the services of a paired device, from before the knob had this one.
            if (!refreshed && forgetServices(g)) {
                refreshed = true
                main.postDelayed({ if (gatt === g) g.discoverServices() }, 1000)
            } else {
                state = State.OLD_FIRMWARE
            }
            return
        }
        rx = service.getCharacteristic(UUID.fromString(Link.RX))
        g.setCharacteristicNotification(tx, true)
        val switch = tx.getDescriptor(UUID.fromString("00002902-0000-1000-8000-00805f9b34fb"))
        if (switch == null || !enable(g, switch)) lost(g)
    }

    // Not in the public API, but there is no other way short of pairing again. Without it, nothing breaks.
    private fun forgetServices(g: BluetoothGatt): Boolean =
        runCatching { g.javaClass.getMethod("refresh").invoke(g) as Boolean }.getOrDefault(false)

    @Suppress("DEPRECATION")
    private fun enable(g: BluetoothGatt, d: BluetoothGattDescriptor): Boolean {
        val on = BluetoothGattDescriptor.ENABLE_NOTIFICATION_VALUE
        if (Build.VERSION.SDK_INT >= 33) return g.writeDescriptor(d, on) == BluetoothStatusCodes.SUCCESS
        d.value = on
        return g.writeDescriptor(d)
    }

    private fun write() {
        val g = gatt ?: return
        val c = rx ?: return
        if (writing || state != State.READY) return
        val piece = outbox.next(minOf(mtu - 3, 512)) ?: return
        writing = put(g, c, piece)
        if (!writing) lost(g) // half a message is no use: start again
    }

    @Suppress("DEPRECATION")
    private fun put(g: BluetoothGatt, c: BluetoothGattCharacteristic, piece: ByteArray): Boolean {
        val type = BluetoothGattCharacteristic.WRITE_TYPE_DEFAULT
        if (Build.VERSION.SDK_INT >= 33) return g.writeCharacteristic(c, piece, type) == BluetoothStatusCodes.SUCCESS
        c.writeType = type
        c.value = piece
        return g.writeCharacteristic(c)
    }

    private fun lost(g: BluetoothGatt) {
        if (gatt !== g) return
        g.disconnect()
        drop()
        later()
    }

    private val callback = object : BluetoothGattCallback() {
        private fun on(g: BluetoothGatt, what: () -> Unit) {
            main.post { if (gatt === g) what() }
        }

        override fun onConnectionStateChange(g: BluetoothGatt, status: Int, now: Int) = on(g) {
            when {
                now == BluetoothProfile.STATE_CONNECTED && status == BluetoothGatt.GATT_SUCCESS -> {
                    refreshed = false
                    // A new knob shows its code now: wait until it is typed.
                    if (g.device.bondState == BluetoothDevice.BOND_BONDED) start(g) else g.device.createBond()
                }
                now == BluetoothProfile.STATE_DISCONNECTED -> lost(g)
            }
        }

        override fun onMtuChanged(g: BluetoothGatt, size: Int, status: Int) = on(g) {
            if (status == BluetoothGatt.GATT_SUCCESS) mtu = size
            if (rx == null) g.discoverServices()
        }

        override fun onServicesDiscovered(g: BluetoothGatt, status: Int) = on(g) {
            if (status == BluetoothGatt.GATT_SUCCESS) discovered(g) else lost(g)
        }

        override fun onDescriptorWrite(g: BluetoothGatt, d: BluetoothGattDescriptor, status: Int) = on(g) {
            if (status != BluetoothGatt.GATT_SUCCESS) return@on lost(g)
            retryMs = FIRST_RETRY_MS
            state = State.READY
        }

        override fun onCharacteristicWrite(g: BluetoothGatt, c: BluetoothGattCharacteristic, status: Int) = on(g) {
            writing = false
            if (status == BluetoothGatt.GATT_SUCCESS) write() else lost(g)
        }

        override fun onCharacteristicChanged(g: BluetoothGatt, c: BluetoothGattCharacteristic, value: ByteArray) =
            on(g) { receiver.feed(value)?.let(onMessage) }

        @Deprecated("Android 12 and earlier")
        @Suppress("DEPRECATION")
        override fun onCharacteristicChanged(g: BluetoothGatt, c: BluetoothGattCharacteristic) {
            if (Build.VERSION.SDK_INT >= 33) return
            val value = c.value.copyOf()
            on(g) { receiver.feed(value)?.let(onMessage) }
        }
    }

    // At the end: connecting uses everything above.
    init {
        val filter = IntentFilter(android.bluetooth.BluetoothAdapter.ACTION_STATE_CHANGED)
        filter.addAction(BluetoothDevice.ACTION_BOND_STATE_CHANGED)
        // Only the phone's Bluetooth may send these two, but it is not the system: a receiver not exported would miss them.
        if (Build.VERSION.SDK_INT >= 33) context.registerReceiver(events, filter, Context.RECEIVER_EXPORTED)
        else context.registerReceiver(events, filter)
        connect()
    }

    private companion object {
        const val FIRST_RETRY_MS = 2_000L
        const val LAST_RETRY_MS = 5 * 60_000L
    }
}
