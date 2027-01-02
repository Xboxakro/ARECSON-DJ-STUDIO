package com.arecson.djstudio;

import android.content.Context;
import android.media.midi.MidiDevice;
import android.media.midi.MidiDeviceInfo;
import android.media.midi.MidiInputPort;
import android.media.midi.MidiManager;
import android.media.midi.MidiOutputPort;
import android.media.midi.MidiReceiver;
import android.os.Handler;
import android.os.Looper;
import android.webkit.JavascriptInterface;
import android.webkit.WebView;
import java.io.IOException;
import java.util.Arrays;
import java.util.HashMap;
import java.util.Map;

public final class MidiBridge {
    private final WebView web;
    private final MidiManager manager;
    private final Handler main = new Handler(Looper.getMainLooper());
    private final Map<Integer, MidiDevice> opened = new HashMap<>();
    private final Map<Integer, MidiOutputPort> outputs = new HashMap<>();
    private final Map<Integer, MidiInputPort> inputs = new HashMap<>();
    private final Map<Integer, String> names = new HashMap<>();
    private final MidiManager.DeviceCallback callback;

    MidiBridge(Context context, WebView web) {
        this.web = web;
        manager = (MidiManager) context.getSystemService(Context.MIDI_SERVICE);
        callback = new MidiManager.DeviceCallback() {
            @Override public void onDeviceAdded(MidiDeviceInfo info) { open(info); scan(); }
            @Override public void onDeviceRemoved(MidiDeviceInfo info) { closeDevice(info.getId()); scan(); }
        };
        if (manager != null) {
            manager.registerDeviceCallback(callback, main);
            for (MidiDeviceInfo info : manager.getDevices()) open(info);
        }
    }

    @JavascriptInterface public void scanDevices() { main.post(this::scan); }

    // Web -> controller MIDI output (for supported LED/feedback messages).
    @JavascriptInterface public void sendMidi(int[] bytes) {
        if (bytes == null || bytes.length == 0 || bytes.length > 1024) return;
        byte[] data = new byte[bytes.length];
        for (int i = 0; i < bytes.length; i++) data[i] = (byte) (bytes[i] & 0xff);
        main.post(() -> {
            for (MidiInputPort port : inputs.values()) {
                try { port.send(data, 0, data.length); } catch (IOException ignored) {}
            }
        });
    }

    private void scan() {
        if (manager == null) {
            js("window.onNativeMidiStatus && window.onNativeMidiStatus('MIDI API NO DISPONIBLE')");
            return;
        }
        StringBuilder namesText = new StringBuilder();
        for (MidiDeviceInfo info : manager.getDevices()) {
            CharSequence name = info.getProperties().getString(MidiDeviceInfo.PROPERTY_NAME);
            String label = name == null ? "USB MIDI" : name.toString();
            if (namesText.length() > 0) namesText.append(", ");
            namesText.append(label);
            names.put(info.getId(), label);
            open(info);
        }
        String result = namesText.length() == 0 ? "NO HAY CONTROLADORA MIDI" : namesText.toString();
        js("window.onNativeMidiStatus && window.onNativeMidiStatus(" + quote(result) + ")");
    }

    private void open(MidiDeviceInfo info) {
        if (manager == null || opened.containsKey(info.getId())) return;
        manager.openDevice(info, device -> {
            if (device == null) {
                js("window.onNativeMidiStatus && window.onNativeMidiStatus('ERROR ABRIENDO MIDI')");
                return;
            }
            opened.put(info.getId(), device);
            names.put(info.getId(), String.valueOf(info.getProperties().get(MidiDeviceInfo.PROPERTY_NAME)));
            for (MidiDeviceInfo.PortInfo port : info.getPorts()) {
                if (port.getType() == MidiDeviceInfo.PortInfo.TYPE_OUTPUT) {
                    // A device OUTPUT is data sent by the controller to Android.
                    MidiOutputPort output = device.openOutputPort(port.getPortNumber());
                    if (output != null) {
                        output.connect(new MidiReceiver() {
                            @Override public void onSend(byte[] data, int offset, int count, long timestamp) {
                                if (count <= 0) return;
                                int[] packet = new int[count];
                                for (int i = 0; i < count; i++) packet[i] = data[offset + i] & 0xff;
                                String payload = Arrays.toString(packet);
                                js("window.onNativeMidiMessage && window.onNativeMidiMessage(" + payload + "," + timestamp + ")");
                            }
                        });
                        outputs.put(info.getId() * 1000 + port.getPortNumber(), output);
                    }
                } else if (port.getType() == MidiDeviceInfo.PortInfo.TYPE_INPUT) {
                    // A device INPUT accepts MIDI sent from Android to the controller.
                    MidiInputPort input = device.openInputPort(port.getPortNumber());
                    if (input != null) inputs.put(info.getId() * 1000 + port.getPortNumber(), input);
                }
            }
            scan();
        }, main);
    }

    private void closeDevice(int id) {
        for (Integer key : outputs.keySet().toArray(new Integer[0])) {
            if (key / 1000 == id) {
                MidiOutputPort port = outputs.remove(key);
                if (port != null) try { port.close(); } catch (IOException ignored) {}
            }
        }
        for (Integer key : inputs.keySet().toArray(new Integer[0])) {
            if (key / 1000 == id) {
                MidiInputPort port = inputs.remove(key);
                if (port != null) try { port.close(); } catch (IOException ignored) {}
            }
        }
        MidiDevice dev = opened.remove(id);
        names.remove(id);
        if (dev != null) try { dev.close(); } catch (IOException ignored) {}
    }

    private void js(String script) {
        main.post(() -> { if (web != null) web.evaluateJavascript(script, null); });
    }

    private static String quote(String s) {
        return "\"" + s.replace("\\", "\\\\").replace("\"", "\\\"").replace("\n", " ") + "\"";
    }

    void close() {
        if (manager != null) manager.unregisterDeviceCallback(callback);
        for (Integer id : opened.keySet().toArray(new Integer[0])) closeDevice(id);
    }
}
