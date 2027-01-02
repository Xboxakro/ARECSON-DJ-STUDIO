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
import java.util.HashSet;
import java.util.Map;
import java.util.Set;

public final class MidiBridge {
    private final WebView web;
    private final MidiManager manager;
    private final Handler main = new Handler(Looper.getMainLooper());
    private final Map<Integer, MidiDevice> opened = new HashMap<>();
    private final Map<Integer, MidiOutputPort> outputs = new HashMap<>();
    private final Map<Integer, MidiInputPort> inputs = new HashMap<>();
    private final Set<Integer> opening = new HashSet<>();
    private final MidiManager.DeviceCallback callback;

    MidiBridge(Context context, WebView web) {
        this.web = web;
        manager = (MidiManager) context.getSystemService(Context.MIDI_SERVICE);
        callback = new MidiManager.DeviceCallback() {
            @Override public void onDeviceAdded(MidiDeviceInfo info) { openAll(info); scan(); }
            @Override public void onDeviceRemoved(MidiDeviceInfo info) { closeDevice(info.getId()); scan(); }
        };
        if (manager != null) {
            manager.registerDeviceCallback(callback, main);
            scan();
        }
    }

    @JavascriptInterface public void scanDevices() { main.post(this::scan); }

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
            js("window.onNativeMidiStatus&&window.onNativeMidiStatus('MIDI API NO DISPONIBLE',0)");
            return;
        }
        MidiDeviceInfo[] devices = manager.getDevices();
        StringBuilder labels = new StringBuilder();
        for (MidiDeviceInfo info : devices) {
            CharSequence name = info.getProperties().getString(MidiDeviceInfo.PROPERTY_NAME);
            if (labels.length() > 0) labels.append(" · ");
            labels.append(name == null ? "USB MIDI" : name);
            openAll(info);
        }
        String status = devices.length == 0 ? "SIN DISPOSITIVOS MIDI" : labels.toString();
        js("window.onNativeMidiStatus&&window.onNativeMidiStatus(" +
                quote(status) + "," + devices.length + ")");
    }

    // Open every advertised port on every MIDI device; do not filter by product name.
    private void openAll(MidiDeviceInfo info) {
        if (manager == null || opened.containsKey(info.getId()) || !opening.add(info.getId())) return;
        manager.openDevice(info, device -> {
            opening.remove(info.getId());
            if (device == null) {
                js("window.onNativeMidiStatus&&window.onNativeMidiStatus('ERROR ABRIENDO DISPOSITIVO MIDI',0)");
                return;
            }
            opened.put(info.getId(), device);
            for (MidiDeviceInfo.PortInfo port : info.getPorts()) {
                int key = info.getId() * 1000 + port.getPortNumber();
                if (port.getType() == MidiDeviceInfo.PortInfo.TYPE_OUTPUT) {
                    MidiOutputPort output = device.openOutputPort(port.getPortNumber());
                    if (output != null) {
                        output.connect(new MidiReceiver() {
                            @Override public void onSend(byte[] data, int offset, int count, long timestamp) {
                                if (count <= 0) return;
                                int[] packet = new int[count];
                                for (int i = 0; i < count; i++) packet[i] = data[offset + i] & 0xff;
                                js("window.onNativeMidiMessage&&window.onNativeMidiMessage(" +
                                        Arrays.toString(packet) + "," + timestamp + ")");
                            }
                        });
                        outputs.put(key, output);
                    }
                } else if (port.getType() == MidiDeviceInfo.PortInfo.TYPE_INPUT) {
                    MidiInputPort input = device.openInputPort(port.getPortNumber());
                    if (input != null) inputs.put(key, input);
                }
            }
            scan();
        }, main);
    }

    private void closeDevice(int id) {
        opening.remove(id);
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
        MidiDevice device = opened.remove(id);
        if (device != null) try { device.close(); } catch (IOException ignored) {}
    }

    private void js(String script) {
        main.post(() -> { if (web != null) web.evaluateJavascript(script, null); });
    }

    private static String quote(String value) {
        return "\"" + value.replace("\\", "\\\\").replace("\"", "\\\"").replace("\n", " ") + "\"";
    }

    void close() {
        if (manager != null) manager.unregisterDeviceCallback(callback);
        for (Integer id : opened.keySet().toArray(new Integer[0])) closeDevice(id);
    }
}
