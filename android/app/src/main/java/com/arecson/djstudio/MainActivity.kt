package com.arecson.djstudio

import android.content.Context
import android.content.Intent
import android.hardware.usb.UsbDevice
import android.hardware.usb.UsbManager
import android.media.midi.MidiDevice
import android.media.midi.MidiDeviceInfo
import android.media.midi.MidiManager
import android.media.midi.MidiReceiver
import android.net.Uri
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.view.View
import android.widget.Button
import android.widget.SeekBar
import android.widget.TextView
import android.widget.Toast
import androidx.activity.result.contract.ActivityResultContracts
import androidx.appcompat.app.AppCompatActivity
import java.io.Closeable
import java.util.concurrent.CopyOnWriteArrayList
import java.util.concurrent.Executors

class MainActivity : AppCompatActivity() {
    private lateinit var usbManager: UsbManager
    private lateinit var midiManager: MidiManager
    private lateinit var audioEngine: AudioEngine
    private lateinit var deviceStatus: TextView
    private lateinit var usbDetails: TextView
    private lateinit var midiLog: TextView
    private lateinit var recordStatus: TextView
    private lateinit var recordButton: Button
    private val openDevices = CopyOnWriteArrayList<MidiDevice>()
    private val openPorts = CopyOnWriteArrayList<Closeable>()
    private val connectedIds = java.util.concurrent.ConcurrentHashMap.newKeySet<Int>()
    private val ioExecutor = Executors.newSingleThreadExecutor()
    private val handler = Handler(Looper.getMainLooper())
    private val deckUis = mutableListOf<DeckUi>()
    private var pendingDeck = 0
    private var midiEvents = 0
    private var recording = false

    private data class DeckUi(
        val root: View,
        val title: TextView,
        val time: TextView,
        val seek: SeekBar,
        val waveform: WaveformView,
        val play: Button,
        val cue: Button,
        var durationMs: Long = 0,
        var seeking: Boolean = false
    )

    private val audioPicker = registerForActivityResult(ActivityResultContracts.OpenDocument()) { uri: Uri? ->
        if (uri != null) loadTrack(pendingDeck, uri)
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

    private val positionTicker = object : Runnable {
        override fun run() {
            if (!isFinishing && ::audioEngine.isInitialized) {
                deckUis.forEachIndexed { index, ui ->
                    val (positionMs, playing) = audioEngine.state(index)
                    if (!ui.seeking && ui.durationMs > 0) {
                        ui.seek.progress = ((positionMs.toDouble() / ui.durationMs) * ui.seek.max)
                            .toInt().coerceIn(0, ui.seek.max)
                    }
                    ui.waveform.setProgress(if (ui.durationMs > 0) positionMs.toFloat() / ui.durationMs else 0f)
                    ui.time.text = "${formatTime(positionMs)}  /  ${formatTime(ui.durationMs)}"
                    ui.play.text = if (playing) "Ⅱ PAUSE" else "▶ PLAY"
                }
                handler.postDelayed(this, 160)
            }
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
        recordStatus = findViewById(R.id.recordStatus)
        recordButton = findViewById(R.id.recordButton)

        audioEngine = AudioEngine(this)
        runCatching { audioEngine.start() }.onFailure {
            recordStatus.text = "AUDIO ERROR · ${it.message ?: "no se pudo iniciar"}"
        }

        setupDeck(R.id.deckA, 0, "A")
        setupDeck(R.id.deckB, 1, "B")
        findViewById<SeekBar>(R.id.crossfader).setOnSeekBarChangeListener(object : SeekBar.OnSeekBarChangeListener {
            override fun onProgressChanged(seekBar: SeekBar, progress: Int, fromUser: Boolean) {
                if (fromUser) audioEngine.setCrossfade(progress / 100f)
            }
            override fun onStartTrackingTouch(seekBar: SeekBar) = Unit
            override fun onStopTrackingTouch(seekBar: SeekBar) = Unit
        })
        recordButton.setOnClickListener { toggleRecording() }

        midiManager.registerDeviceCallback(callback, handler)
        midiManager.devices.forEach(::connectMidiInput)
        refreshStatus()
        handler.post(positionTicker)
    }

    private fun setupDeck(id: Int, index: Int, name: String) {
        val panel = findViewById<View>(id)
        panel.findViewById<TextView>(R.id.deckTitle).text = "DECK $name"
        val ui = DeckUi(
            root = panel,
            title = panel.findViewById(R.id.trackName),
            time = panel.findViewById(R.id.deckTime),
            seek = panel.findViewById(R.id.deckSeek),
            waveform = panel.findViewById(R.id.deckWaveform),
            play = panel.findViewById(R.id.playButton),
            cue = panel.findViewById(R.id.cueButton)
        )
        deckUis.add(ui)
        panel.findViewById<Button>(R.id.loadTrack).setOnClickListener {
            pendingDeck = index
            audioPicker.launch(arrayOf("audio/*"))
        }
        ui.play.setOnClickListener {
            audioEngine.togglePlay(index)
            val playing = audioEngine.state(index).second
            ui.play.text = if (playing) "Ⅱ PAUSE" else "▶ PLAY"
        }
        ui.cue.setOnClickListener {
            audioEngine.cue(index)
            Toast.makeText(this, "CUE DECK $name", Toast.LENGTH_SHORT).show()
        }
        ui.seek.setOnSeekBarChangeListener(object : SeekBar.OnSeekBarChangeListener {
            override fun onProgressChanged(seekBar: SeekBar, progress: Int, fromUser: Boolean) = Unit
            override fun onStartTrackingTouch(seekBar: SeekBar) { ui.seeking = true }
            override fun onStopTrackingTouch(seekBar: SeekBar) {
                if (ui.durationMs > 0) audioEngine.seek(index, seekBar.progress.toFloat() / seekBar.max)
                ui.seeking = false
            }
        })
    }

    private fun loadTrack(index: Int, uri: Uri) {
        runCatching {
            contentResolver.takePersistableUriPermission(uri, Intent.FLAG_GRANT_READ_URI_PERMISSION)
        }
        val ui = deckUis[index]
        ui.title.text = "DECODIFICANDO AUDIO…"
        ioExecutor.execute {
            val result = runCatching { audioEngine.load(index, uri) }
            runOnUiThread {
                result.onSuccess { loaded ->
                    ui.title.text = loaded.title
                    ui.durationMs = loaded.durationMs
                    ui.seek.progress = 0
                    ui.seek.max = loaded.durationMs.coerceAtMost(Int.MAX_VALUE.toLong()).toInt().coerceAtLeast(1)
                    ui.waveform.setPeaks(loaded.waveform)
                    ui.waveform.setProgress(0f)
                    ui.time.text = "00:00  /  ${formatTime(loaded.durationMs)}"
                    Toast.makeText(this, "Pista cargada en DECK ${if (index == 0) "A" else "B"}", Toast.LENGTH_SHORT).show()
                }.onFailure { error ->
                    ui.title.text = "No se pudo cargar la pista"
                    Toast.makeText(this, "Error de audio: ${error.message ?: "formato no compatible"}", Toast.LENGTH_LONG).show()
                }
            }
        }
    }

    private fun toggleRecording() {
        if (!recording) {
            if (audioEngine.startRecording()) {
                recording = true
                recordButton.text = "■  STOP & SAVE WAV"
                recordStatus.text = "● GRABANDO MASTER · Music/ArecsonDJ"
                recordStatus.setTextColor(0xFFFF6685.toInt())
            } else {
                Toast.makeText(this, "No se pudo iniciar la grabación.", Toast.LENGTH_LONG).show()
            }
            return
        }
        recording = false
        recordButton.isEnabled = false
        recordButton.text = "GUARDANDO WAV…"
        ioExecutor.execute {
            val result = runCatching { audioEngine.stopRecording() }
            runOnUiThread {
                recordButton.isEnabled = true
                recordButton.text = "●  START MASTER RECORD"
                result.onSuccess { uri ->
                    recordStatus.text = if (uri != null) "WAV GUARDADO · Music/ArecsonDJ" else "No se pudo guardar el WAV."
                    recordStatus.setTextColor(0xFF7E8BA2.toInt())
                    Toast.makeText(this, if (uri != null) "Grabación guardada." else "Error al guardar la grabación.", Toast.LENGTH_LONG).show()
                }.onFailure {
                    recordStatus.text = "ERROR AL GUARDAR · ${it.message ?: "WAV"}"
                }
            }
        }
    }

    private fun connectMidiInput(info: MidiDeviceInfo) {
        if (!connectedIds.add(info.id)) return
        val outputPorts = info.ports.filter { it.type == MidiDeviceInfo.PortInfo.TYPE_OUTPUT }
        if (outputPorts.isEmpty()) return
        midiManager.openDevice(info, { device ->
            if (device == null) {
                connectedIds.remove(info.id)
                return@openDevice
            }
            openDevices.add(device)
            outputPorts.forEach { portInfo ->
                val receiver = object : MidiReceiver() {
                    override fun onSend(msg: ByteArray, offset: Int, count: Int, timestamp: Long) {
                        val bytes = msg.copyOfRange(offset, offset + count)
                        val hex = bytes.joinToString(" ") { "%02X".format(it.toInt() and 0xFF) }
                        runOnUiThread {
                            midiEvents++
                            val deviceName = info.properties.getString(MidiDeviceInfo.PROPERTY_NAME) ?: "USB MIDI"
                            midiLog.text = "MIDI IN #$midiEvents\n$deviceName · $hex"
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
        }, handler)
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

    private fun formatTime(milliseconds: Long): String {
        val seconds = (milliseconds.coerceAtLeast(0) / 1000)
        return "%02d:%02d".format(seconds / 60, seconds % 60)
    }

    override fun onDestroy() {
        handler.removeCallbacks(positionTicker)
        runCatching { midiManager.unregisterDeviceCallback(callback) }
        openPorts.forEach { runCatching { it.close() } }
        openDevices.forEach { runCatching { it.close() } }
        openPorts.clear()
        openDevices.clear()
        ioExecutor.shutdownNow()
        if (::audioEngine.isInitialized) runCatching { audioEngine.close() }
        super.onDestroy()
    }
}
