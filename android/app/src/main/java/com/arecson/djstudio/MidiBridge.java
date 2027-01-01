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
import java.util.HashMap;
import java.util.Map;

public final class MidiBridge {
    private final Context context;
    private final WebView web;
    private final MidiManager manager;
    private final Handler main = new Handler(Looper.getMainLooper());
    private final Map<Integer, MidiDevice> opened = new HashMap<>();
    private final Map<Integer, MidiOutputPort> outputs = new HashMap<>();
    private final MidiManager.DeviceCallback callback;

    MidiBridge(Context context, WebView web) {
        this.context = context;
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

    private void scan() {
        if (manager == null) { js("window.onNativeMidiStatus && window.onNativeMidiStatus('MIDI API NO DISPONIBLE')"); return; }
        StringBuilder names = new StringBuilder();
        for (MidiDeviceInfo info : manager.getDevices()) {
            CharSequence name = info.getProperties().getString(MidiDeviceInfo.PROPERTY_NAME);
            if (names.length() > 0) names.append(", ");
            names.append(name == null ? "USB MIDI" : name);
            open(info);
        }
        final String result = names.length() == 0 ? "NO HAY CONTROLADORA MIDI" : names.toString();
        js("window.onNativeMidiStatus && window.onNativeMidiStatus(" + quote(result) + ")");
    }

    private void open(MidiDeviceInfo info) {
        if (manager == null || opened.containsKey(info.getId())) return;
        manager.openDevice(info, device -> {
            if (device == null) return;
            opened.put(info.getId(), device);
            MidiDeviceInfo.PortInfo[] ports = info.getPorts();
            for (MidiDeviceInfo.PortInfo port : ports) {
                if (port.getType() == MidiDeviceInfo.PortInfo.TYPE_OUTPUT) {
                    MidiOutputPort output = device.openOutputPort(port.getPortNumber());
                    if (output != null) {
                        try {
                            output.connect(new MidiReceiver() {
                                @Override public void onSend(byte[] data, int offset, int count, long timestamp) {
                                    StringBuilder hex = new StringBuilder();
                                    for (int i=offset; i<offset+count; i++) {
                                        if (hex.length()>0) hex.append(',');
                                        hex.append(data[i] & 0xff);
                                    }
                                    js("window.onNativeMidiMessage && window.onNativeMidiMessage([" + hex + "])");
                                }
                            });
                            outputs.put(info.getId(), output);
                        } catch (IOException error) {
                            try { output.close(); } catch (IOException ignored) {}
                        }
                    }
                }
            }
            scan();
        }, main);
    }

    private void closeDevice(int id) {
        MidiOutputPort out = outputs.remove(id);
        if (out != null) try { out.close(); } catch (IOException ignored) {}
        MidiDevice dev = opened.remove(id);
        if (dev != null) try { dev.close(); } catch (IOException ignored) {}
    }

    private void js(String script) { main.post(() -> { if (web != null) web.evaluateJavascript(script, null); }); }
    private static String quote(String s) {
        return "\"" + s.replace("\\", "\\\\").replace("\"", "\\\"").replace("\n", " ") + "\"";
    }
    void close() {
        if (manager != null) manager.unregisterDeviceCallback(callback);
        for (Integer id : opened.keySet().toArray(new Integer[0])) closeDevice(id);
    }
}
