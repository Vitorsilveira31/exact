@file:Suppress("MissingPermission", "DEPRECATION")

package exact.modules.exact_bluetooth

import android.Manifest.permission.*
import android.app.Activity
import android.app.Application
import android.bluetooth.*
import android.bluetooth.le.BluetoothLeScanner
import android.bluetooth.le.ScanCallback
import android.bluetooth.le.ScanFilter
import android.bluetooth.le.ScanSettings
import android.bluetooth.le.ScanResult as ScanResultAndroid
import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent
import android.content.IntentFilter
import android.content.pm.PackageManager
import android.location.LocationManager
import android.os.*
import exact.android.ExactModuleContext
import java.util.UUID
import kotlin.coroutines.resume
import kotlin.coroutines.suspendCoroutine

private fun permissions() = if (Build.VERSION.SDK_INT >= 31) listOf(BLUETOOTH_SCAN, BLUETOOTH_CONNECT)
    else listOf(ACCESS_FINE_LOCATION)

private fun Context.allowed() = permissions().all { checkSelfPermission(it) == PackageManager.PERMISSION_GRANTED }

private suspend fun mainThread() {
    if (Looper.myLooper() != Looper.getMainLooper()) {
        suspendCoroutine { ready -> Handler(Looper.getMainLooper()).post { ready.resume(Unit) } }
    }
}

private suspend fun ExactModuleContext.central(): Central {
    mainThread()
    return service(Central::class.java) {
        val radio = AndroidRadio(androidContext as Activity, stopped)
        Central(radio) { radio.main.postDelayed(it, 10_000) }
    }
}

internal suspend fun requestBluetooth(context: ExactModuleContext): Boolean =
    context.central().request { context.requestPermissions(permissions()) }

private suspend fun <T> ExactModuleContext.observe(emit: suspend (T) -> Unit, open: Central.() -> Reader<T>): T {
    val reader = central().open()
    val main = Handler(Looper.getMainLooper())
    onStop { main.post { reader.close() } }
    try {
        while (true) {
            // A lossless delivery resumes on the host worker.
            mainThread()
            emit(reader.next())
        }
    } finally {
        main.post { reader.close() }
    }
}

internal suspend fun state(context: ExactModuleContext, emit: suspend (BluetoothState) -> Unit) =
    context.observe(emit) { state() }

internal suspend fun scan(context: ExactModuleContext, services: List<String>, emit: suspend (ScanResult) -> Unit) =
    context.observe(emit) { scan(services) }

internal suspend fun notifications(
    context: ExactModuleContext, device: String, service: String, characteristic: String, emit: suspend (Packet) -> Unit,
) = context.observe(emit) { notifications(device, service, characteristic) }

internal suspend fun write(
    context: ExactModuleContext, device: String, service: String, characteristic: String, value: String,
) = context.central().write(device, service, characteristic, value)

private class AndroidRadio(private val owner: Activity, stopped: Boolean) : BroadcastReceiver(), Radio, Application.ActivityLifecycleCallbacks {
    val main = Handler(Looper.getMainLooper())
    private val adapter = owner.getSystemService(BluetoothManager::class.java)?.adapter
    private var scanner: BluetoothLeScanner? = null
    private var callback: ScanCallback? = null
    private lateinit var events: RadioEvents
    private var hidden = stopped

    override fun start(events: RadioEvents) {
        this.events = events
        owner.registerActivityLifecycleCallbacks(this)
        val filter = IntentFilter(BluetoothAdapter.ACTION_STATE_CHANGED)
        if (Build.VERSION.SDK_INT < 31) filter.addAction(LocationManager.MODE_CHANGED_ACTION)
        if (Build.VERSION.SDK_INT >= 33) owner.registerReceiver(this, filter, Context.RECEIVER_EXPORTED)
        else owner.registerReceiver(this, filter)
        refresh()
    }

    override fun refresh() {
        events.state(when {
            adapter == null || !owner.packageManager.hasSystemFeature(PackageManager.FEATURE_BLUETOOTH_LE) -> "unsupported"
            !owner.allowed() -> "unauthorized"
            hidden || !adapter.isEnabled -> "off"
            else -> "on"
        })
    }

    private fun locationDisabled() = Build.VERSION.SDK_INT < 31 &&
        owner.getSystemService(LocationManager::class.java)?.isLocationEnabled != true

    override fun onReceive(context: Context, intent: Intent) {
        refresh()
        if (callback != null && locationDisabled()) events.scanFailed("LocationDisabled")
    }
    override fun onActivityStarted(activity: Activity) {
        hidden = false
        refresh()
    }
    override fun onActivityResumed(activity: Activity) = refresh()
    override fun onActivityStopped(activity: Activity) {
        hidden = true
        refresh()
    }
    override fun onActivityCreated(activity: Activity, state: Bundle?) {}
    override fun onActivityPaused(activity: Activity) {}
    override fun onActivitySaveInstanceState(activity: Activity, state: Bundle) {}
    override fun onActivityDestroyed(activity: Activity) {}

    override fun scan(services: Set<UUID>) {
        callback?.let { runCatching { scanner?.stopScan(it) } }
        callback = null
        if (services.isEmpty()) return
        if (locationDisabled()) return events.scanFailed("LocationDisabled")
        val discovery = object : ScanCallback() {
            override fun onScanResult(type: Int, result: ScanResultAndroid) {
                if (callback !== this) return
                if (!owner.allowed()) return refresh()
                val record = result.scanRecord ?: return
                val name = record.deviceName ?: result.device.name.orEmpty()
                events.found(result.device, name, result.rssi.toLong(), record.serviceUuids.orEmpty().map { it.uuid }.toSet())
            }
            override fun onScanFailed(errorCode: Int) {
                if (callback === this) events.scanFailed("ScanFailed")
            }
        }
        try {
            val active = adapter?.bluetoothLeScanner ?: return events.scanFailed("ScanFailed")
            callback = discovery
            scanner = active
            val filters = services.map { ScanFilter.Builder().setServiceUuid(ParcelUuid(it)).build() }
            active.startScan(filters, ScanSettings.Builder().build(), discovery)
        } catch (_: SecurityException) {
            events.state("unauthorized")
        } catch (_: IllegalStateException) {
            events.scanFailed("ScanFailed")
        }
    }

    override fun connect(device: Any, events: LinkEvents): Connection =
        Gatt(owner, main, device as BluetoothDevice, events) { this.events.state("unauthorized") }

    override fun close() {
        owner.unregisterActivityLifecycleCallbacks(this)
        owner.unregisterReceiver(this)
        main.removeCallbacksAndMessages(null)
    }
}

internal fun notificationMode(properties: Int): Int? = when {
    properties and BluetoothGattCharacteristic.PROPERTY_NOTIFY != 0 -> BluetoothGattCharacteristic.PROPERTY_NOTIFY
    properties and BluetoothGattCharacteristic.PROPERTY_INDICATE != 0 -> BluetoothGattCharacteristic.PROPERTY_INDICATE
    else -> null
}

// Android serializes these callbacks on the handler passed to connectGatt.
// Descriptor writes and acknowledged control writes use the same queue.
private class Gatt(
    val owner: Activity, main: Handler, device: BluetoothDevice, val events: LinkEvents, val denied: () -> Unit,
) : BluetoothGattCallback(), Connection {
    private var gatt: BluetoothGatt? = device.connectGatt(owner, false, this, BluetoothDevice.TRANSPORT_LE,
        BluetoothDevice.PHY_LE_1M_MASK, main)
    private var ready = false
    private var pending: Command? = null

    private fun attempt(block: () -> Boolean) {
        try {
            if (!block()) events.failed("GattError")
        } catch (_: SecurityException) {
            denied()
        } catch (_: IllegalArgumentException) {
            events.failed("GattError")
        }
    }

    override fun onConnectionStateChange(client: BluetoothGatt, status: Int, newState: Int) {
        if (client !== gatt) return
        if (!owner.allowed()) return denied()
        if (status != BluetoothGatt.GATT_SUCCESS || newState == BluetoothProfile.STATE_DISCONNECTED) {
            events.failed("Disconnected")
        } else if (newState == BluetoothProfile.STATE_CONNECTED) attempt { client.discoverServices() }
    }

    override fun onServicesDiscovered(client: BluetoothGatt, status: Int) {
        if (client !== gatt) return
        if (status != BluetoothGatt.GATT_SUCCESS) return events.failed("GattError")
        ready = true
        pending?.let { send(it) }
    }

    override fun send(command: Command) {
        val client = gatt ?: return events.failed("Disconnected")
        pending = command
        if (!ready) return
        val key = command.key
        val characteristic = client.getService(key.service)?.getCharacteristic(key.characteristic)
            ?: return events.failed("NotFound")
        attempt {
            when (command) {
                is Command.Notify -> {
                    val mode = notificationMode(characteristic.properties) ?: return@attempt false
                    val ccc = characteristic.getDescriptor(UUID.fromString("00002902-0000-1000-8000-00805f9b34fb"))
                        ?: return@attempt false
                    if (!client.setCharacteristicNotification(characteristic, command.enable)) return@attempt false
                    val bytes = when {
                        !command.enable -> BluetoothGattDescriptor.DISABLE_NOTIFICATION_VALUE
                        mode == BluetoothGattCharacteristic.PROPERTY_NOTIFY ->
                            BluetoothGattDescriptor.ENABLE_NOTIFICATION_VALUE
                        else -> BluetoothGattDescriptor.ENABLE_INDICATION_VALUE
                    }
                    if (Build.VERSION.SDK_INT >= 33) client.writeDescriptor(ccc, bytes) == BluetoothStatusCodes.SUCCESS
                    else ccc.setValue(bytes) && client.writeDescriptor(ccc)
                }
                is Command.Write -> {
                    val type = BluetoothGattCharacteristic.WRITE_TYPE_DEFAULT
                    if (Build.VERSION.SDK_INT >= 33) client.writeCharacteristic(characteristic, command.bytes, type) == BluetoothStatusCodes.SUCCESS
                    else {
                        characteristic.writeType = type
                        characteristic.setValue(command.bytes) && client.writeCharacteristic(characteristic)
                    }
                }
            }
        }
    }

    private fun complete(client: BluetoothGatt, value: BluetoothGattCharacteristic, status: Int, notify: Boolean) {
        if (client !== gatt) return
        val operation = pending ?: return
        if ((operation is Command.Notify) != notify || value.key() != operation.key) return
        pending = null
        if (!owner.allowed()) denied()
        else if (status == BluetoothGatt.GATT_SUCCESS) events.done()
        else events.failed("GattError")
    }

    private fun BluetoothGattCharacteristic.key() = Attribute(service.uuid, uuid)

    override fun onDescriptorWrite(client: BluetoothGatt, descriptor: BluetoothGattDescriptor, status: Int) =
        complete(client, descriptor.characteristic, status, true)

    override fun onCharacteristicWrite(client: BluetoothGatt, characteristic: BluetoothGattCharacteristic, status: Int) =
        complete(client, characteristic, status, false)

    override fun onCharacteristicChanged(client: BluetoothGatt, characteristic: BluetoothGattCharacteristic, value: ByteArray) {
        if (client !== gatt) return
        if (!owner.allowed()) denied() else events.packet(characteristic.key(), value)
    }

    override fun onCharacteristicChanged(client: BluetoothGatt, characteristic: BluetoothGattCharacteristic) {
        if (Build.VERSION.SDK_INT < 33) onCharacteristicChanged(client, characteristic, characteristic.value)
    }

    override fun close() {
        val client = gatt ?: return
        gatt = null
        runCatching { client.disconnect() }
        runCatching { client.close() }
    }
}
