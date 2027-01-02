package com.arecson.djstudio

import android.content.Context
import android.content.Intent
import android.media.midi.MidiDevice
import android.media.midi.MidiDeviceInfo
import android.media.midi.MidiManager
import android.media.midi.MidiReceiver
import android.hardware.usb.UsbDevice
import android.hardware.usb.UsbManager
import android.net.Uri
import android.os.Bundle
import android.view.View
import android.widget.Button
import android.widget.TextView
import android.widget.Toast
import androidx.activity.result.contract.ActivityResultContracts
import androidx.appcompat.app.AppCompatActivity
import java.io.Closeable
import java.util.concurrent.CopyOnWriteArrayList

class MainActivity : AppCompatActivity() {
    private lateinit var usbManager: UsbManager
    private lateinit var midiManager: MidiManager
    private lateinit var deviceStatus: TextView
    private lateinit var usbDetails: TextView
    private lateinit var midiLog: TextView
    private val openDevices = CopyOnWriteArrayList<MidiDevice>()
    private val openPorts = CopyOnWriteArrayList<Closeable>()
    private val connectedIds = mutableSetOf<Int>()
    private var midiEvents = 0

    private val audioPicker = registerForActivityResult(ActivityResultContracts.OpenDocument()) { uri: Uri? ->
        if (uri != null) {
            contentResolver.takePersistableUriPermission(uri, Intent.FLAG_GRANT_READ_URI_PERMISSION)
            findViewById<TextView>(R.id.recordStatus).text = "ARCHIVO SELECCIONADO · permiso de lectura concedido"
            Toast.makeText(this, "Pista seleccionada. Reproducción pendiente de integrar.", Toast.LENGTH_LONG).show()
        }
    }

    private val callback = object : MidiManager.DeviceCallback() {
        override fun onDeviceAdded(device: MidiDeviceInfo) {
            connectMidiInput(device)
            runOnUiThread { refreshStatus() }
        }
        override fun onDeviceRemoved(device: MidiDeviceInfo) {
            connectedIds.remove(device.id)
            runOnUiThread { refreshStatus() }
        }
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        setContentView(R.layout.activity_main)
        usbManager = getSystemService(Context.USB_SERVICE) as UsbManager
        midiManager = getSystemService(Context.MIDI_SERVICE) as MidiManager
        deviceStatus = findViewById(R.id.deviceStatus)
        usbDetails = findViewById(R.id.usbDetails)
        midiLog = findViewById(R.id.midiLog)
        setupDeck(R.id.deckA, "A")
        setupDeck(R.id.deckB, "B")
        midiManager.registerDeviceCallback(callback, null)
        midiManager.devices.forEach(::connectMidiInput)
        refreshStatus()
    }

    private fun setupDeck(id: Int, name: String) {
        val panel = findViewById<View>(id)
        panel.findViewById<TextView>(R.id.deckTitle).text = "DECK $name"
        panel.findViewById<Button>(R.id.loadTrack).setOnClickListener {
            audioPicker.launch(arrayOf("audio/*"))
        }
        panel.findViewById<Button>(R.id.playButton).setOnClickListener {
            Toast.makeText(this, "PLAY: motor de audio todavía en integración.", Toast.LENGTH_SHORT).show()
        }
        panel.findViewById<Button>(R.id.cueButton).setOnClickListener {
            Toast.makeText(this, "CUE: motor de audio todavía en integración.", Toast.LENGTH_SHORT).show()
        }
    }

    private fun connectMidiInput(info: MidiDeviceInfo) {
        if (!connectedIds.add(info.id)) return
        val outputPorts = info.ports.filter { it.type == MidiDeviceInfo.PortInfo.TYPE_OUTPUT }
        if (outputPorts.isEmpty()) return
        midiManager.openDevice(info, { device ->
            if (device == null) return@openDevice
            openDevices.add(device)
            outputPorts.forEach { portInfo ->
                val receiver = object : MidiReceiver() {
                    override fun onSend(msg: ByteArray, offset: Int, count: Int, timestamp: Long) {
                        val bytes = msg.copyOfRange(offset, offset + count)
                        val hex = bytes.joinToString(" ") { "%02X".format(it.toInt() and 0xFF) }
                        runOnUiThread {
                            midiEvents++
                            midiLog.text = "MIDI IN #$midiEvents\n${info.properties.getString(MidiDeviceInfo.PROPERTY_NAME) ?: "USB MIDI"} · $hex"
                        }
                    }
                }
                val port = device.openOutputPort(portInfo.portNumber)
                if (port != null) {
                    port.connect(receiver)
                    openPorts.add(Closeable { port.close() })
                }
            }
            runOnUiThread { refreshStatus() }
        }, null)
    }

    private fun refreshStatus() {
        val midiDevices = midiManager.devices
        val usbDevices = usbManager.deviceList.values
        val hasInput = midiDevices.any { info -> info.ports.any { it.type == MidiDeviceInfo.PortInfo.TYPE_OUTPUT } }
        deviceStatus.text = if (hasInput) "MIDI · DISPONIBLE" else "MIDI · BUSCANDO"
        deviceStatus.setTextColor(if (hasInput) 0xFF34D399.toInt() else 0xFFFBBF24.toInt())
        val names = usbDevices.joinToString("\n") { usbDeviceLabel(it) }.ifBlank { "Sin dispositivos USB enumerados." }
        usbDetails.text = "USB OTG: ${usbDevices.size} USB · ${midiDevices.size} MIDI\n$names"
    }

    private fun usbDeviceLabel(device: UsbDevice): String =
        "${device.deviceName} · VID %04X / PID %04X".format(device.vendorId, device.productId)

    override fun onDestroy() {
        midiManager.unregisterDeviceCallback(callback)
        openPorts.forEach { runCatching { it.close() } }
        openDevices.forEach { runCatching { it.close() } }
        openPorts.clear()
        openDevices.clear()
        super.onDestroy()
    }
}
