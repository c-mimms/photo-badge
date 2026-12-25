package photobadge.app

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
import android.bluetooth.le.ScanCallback
import android.bluetooth.le.ScanResult
import android.bluetooth.le.ScanSettings
import android.content.Context
import android.util.Log
import photobadge.Badge
import java.io.IOException
import java.util.UUID
import java.util.concurrent.LinkedBlockingQueue
import java.util.concurrent.TimeUnit

const val TAG = "PhotoBadge"

/** Every blocking call here belongs on the worker thread. */
@SuppressLint("MissingPermission")
class BleLink(private val context: Context, private val device: BluetoothDevice, private val onLost: () -> Unit) : BluetoothGattCallback() {
    private val events = LinkedBlockingQueue<Pair<String, Int>>()
    private val written = LinkedBlockingQueue<Int>()
    private var gatt: BluetoothGatt? = null
    private lateinit var output: BluetoothGattCharacteristic
    private var packet = 20

    @Volatile private var ready = false
    @Volatile private var lost = false

    val badge = Badge(::send)

    /** With patient, Android waits for the badge to come into range, for up to a day. */
    fun connect(patient: Boolean = false) {
        val g = device.connectGatt(context, patient, this, BluetoothDevice.TRANSPORT_LE) ?: throw IOException("Bluetooth is off.")
        gatt = g
        await("connected", if (patient) 86_400 else 15)
        g.requestConnectionPriority(BluetoothGatt.CONNECTION_PRIORITY_HIGH)
        if (g.requestMtu(517)) packet = minOf(await("mtu", 10) - 3, 512)
        val service = findService(g) ?: run {
            forgetServices(g)
            findService(g)
        } ?: throw IOException("This is not a badge, or it has the original firmware.")
        output = service.getCharacteristic(uuid("ae01"))
        val input = service.getCharacteristic(uuid("ae02"))
        g.setCharacteristicNotification(input, true)
        g.writeDescriptor(input.getDescriptor(uuid("2902")), BluetoothGattDescriptor.ENABLE_NOTIFICATION_VALUE)
        await("subscribed", 10)
        ready = true
        Log.i(TAG, "connected, $packet bytes per packet")
    }

    /** Ends connect() early. Works from any thread. */
    fun cancel() = events.put("lost" to 0)

    /** Saves battery while the app only waits for the badge. */
    fun rest(on: Boolean) {
        if (ready) gatt?.requestConnectionPriority(if (on) BluetoothGatt.CONNECTION_PRIORITY_LOW_POWER else BluetoothGatt.CONNECTION_PRIORITY_HIGH)
    }

    private fun findService(g: BluetoothGatt): BluetoothGattService? {
        g.discoverServices()
        await("services", 15)
        return g.services.find { it.getCharacteristic(uuid("ae01")) != null && it.getCharacteristic(uuid("ae02")) != null }
    }

    /**
     * Android saves the service list of a badge it knows, so after a firmware change it can hold the old one.
     * BluetoothGatt.refresh() deletes that list. It is not in the public interface.
     */
    @SuppressLint("DiscouragedPrivateApi")
    private fun forgetServices(g: BluetoothGatt) {
        val done = runCatching { BluetoothGatt::class.java.getMethod("refresh").invoke(g) }
        Log.i(TAG, "saved services ${g.services.map { it.uuid }} lack ours, refresh: $done")
        Thread.sleep(500)
        events.removeIf { it.first == "services" }
    }

    fun close() {
        ready = false
        badge.close()
        gatt?.close()
        gatt = null
    }

    private fun await(name: String, seconds: Long): Int {
        while (true) {
            val (event, value) = events.poll(seconds, TimeUnit.SECONDS) ?: throw IOException("The badge did not answer over Bluetooth.")
            if (event == name) return value
            if (event == "lost") throw IOException("The badge ended the Bluetooth connection.")
        }
    }

    private fun send(data: ByteArray) {
        val g = gatt ?: throw IOException("The badge is not connected.")
        for (i in data.indices step packet) {
            val part = data.copyOfRange(i, minOf(i + packet, data.size))
            val end = System.nanoTime() + 5_000_000_000
            written.clear()
            while (true) {
                if (lost || System.nanoTime() > end) throw IOException("Bluetooth stopped sending.")
                val status = g.writeCharacteristic(output, part, BluetoothGattCharacteristic.WRITE_TYPE_NO_RESPONSE)
                if (status == BluetoothStatusCodes.SUCCESS) break
                if (status != BluetoothStatusCodes.ERROR_GATT_WRITE_REQUEST_BUSY) throw IOException("Bluetooth error $status.")
                Thread.sleep(2)
            }
            written.poll(5, TimeUnit.SECONDS) ?: throw IOException("Bluetooth stopped sending.")
        }
    }

    override fun onConnectionStateChange(gatt: BluetoothGatt, status: Int, state: Int) {
        Log.i(TAG, "connection state $state, status $status")
        context.stayAwake(20_000)
        if (state == BluetoothProfile.STATE_CONNECTED) {
            events.put("connected" to status)
        } else if (state == BluetoothProfile.STATE_DISCONNECTED) {
            val wasReady = ready
            lost = true
            ready = false
            events.put("lost" to status)
            badge.close()
            written.put(-1)
            if (wasReady) onLost()
        }
    }

    override fun onMtuChanged(gatt: BluetoothGatt, mtu: Int, status: Int) {
        events.put("mtu" to if (status == BluetoothGatt.GATT_SUCCESS) mtu else 23)
    }

    override fun onServicesDiscovered(gatt: BluetoothGatt, status: Int) {
        events.put("services" to status)
    }

    override fun onDescriptorWrite(gatt: BluetoothGatt, descriptor: BluetoothGattDescriptor, status: Int) {
        events.put("subscribed" to status)
    }

    override fun onCharacteristicWrite(gatt: BluetoothGatt, characteristic: BluetoothGattCharacteristic, status: Int) {
        written.put(status)
    }

    override fun onCharacteristicChanged(gatt: BluetoothGatt, characteristic: BluetoothGattCharacteristic, value: ByteArray) {
        badge.receive(value)
    }

    companion object {
        private fun uuid(short: String) = UUID.fromString("0000$short-0000-1000-8000-00805f9b34fb")

        /** Listens for up to 8 seconds. Stops early at the wanted address, or 2 seconds after the first badge. */
        fun scan(context: Context, wanted: String?): List<BluetoothDevice> {
            val scanner = context.getSystemService(BluetoothManager::class.java).adapter?.bluetoothLeScanner
                ?: throw IOException("Bluetooth is off.")
            val heard = LinkedBlockingQueue<BluetoothDevice>()
            val callback = object : ScanCallback() {
                override fun onScanResult(type: Int, result: ScanResult) {
                    val name = result.scanRecord?.deviceName ?: result.device.name ?: return
                    if ("QZ001" in name) heard.put(result.device)
                }
            }
            val found = linkedMapOf<String, BluetoothDevice>()
            val settings = ScanSettings.Builder().setScanMode(ScanSettings.SCAN_MODE_LOW_LATENCY).build()
            scanner.startScan(null, settings, callback)
            try {
                var end = System.nanoTime() + 8_000_000_000
                while (true) {
                    val device = heard.poll(end - System.nanoTime(), TimeUnit.NANOSECONDS) ?: break
                    if (device.address == wanted) return listOf(device)
                    if (found.isEmpty()) end = minOf(end, System.nanoTime() + 2_000_000_000)
                    found[device.address] = device
                }
            } finally {
                runCatching { scanner.stopScan(callback) }
            }
            return found.values.toList()
        }
    }
}
