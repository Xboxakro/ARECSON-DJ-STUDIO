package com.arecson.djstudio;

import android.content.Context;
import android.media.AudioDeviceCallback;
import android.media.AudioDeviceInfo;
import android.media.AudioManager;
import android.os.Build;
import android.webkit.JavascriptInterface;
import android.webkit.WebView;
import java.util.HashMap;
import java.util.Map;
import org.json.JSONArray;
import org.json.JSONObject;

public final class UsbAudioRouter {
    private final AudioManager audio;
    private final WebView web;
    private final Map<Integer, AudioDeviceInfo> outputs = new HashMap<>();
    private final AudioDeviceCallback callback;
    private int selectedId = -1;

    UsbAudioRouter(Context context, WebView web) {
        this.web = web;
        audio = (AudioManager) context.getSystemService(Context.AUDIO_SERVICE);
        callback = new AudioDeviceCallback() {
            @Override public void onAudioDevicesAdded(AudioDeviceInfo[] devices) { scan(); }
            @Override public void onAudioDevicesRemoved(AudioDeviceInfo[] devices) {
                for (AudioDeviceInfo d : devices) if (d.getId() == selectedId) selectedId = -1;
                scan();
            }
        };
        if (Build.VERSION.SDK_INT >= 23 && audio != null) audio.registerAudioDeviceCallback(callback, null);
        scan();
    }

    @JavascriptInterface public void scan() {
        outputs.clear();
        String label = "ALTAVOZ DEL TELÉFONO";
        int channels = 0;
        if (Build.VERSION.SDK_INT >= 23 && audio != null) {
            for (AudioDeviceInfo device : audio.getDevices(AudioManager.GET_DEVICES_OUTPUTS)) {
                if (device.getType() == AudioDeviceInfo.TYPE_USB_DEVICE ||
                    device.getType() == AudioDeviceInfo.TYPE_USB_HEADSET) {
                    outputs.put(device.getId(), device);
                    CharSequence product = device.getProductName();
                    label = product == null ? "AUDIO USB" : product.toString();
                    int[] counts = device.getChannelCounts();
                    if (counts != null) for (int count : counts) channels = Math.max(channels, count);
                }
            }
        }
        if (selectedId != -1 && !outputs.containsKey(selectedId)) selectedId = -1;
        final String result = outputs.isEmpty() ? "AUDIO: " + label : "AUDIO USB: " + label;
        final int count = outputs.size(), maxChannels = channels, chosen = selectedId;
        post("window.onNativeAudioStatus&&window.onNativeAudioStatus(" +
                JSONObject.quote(result) + "," + count + "," + maxChannels + "," + chosen + ")");
    }

    @JavascriptInterface public String getOutputs() {
        JSONArray array = new JSONArray();
        for (AudioDeviceInfo device : outputs.values()) {
            JSONObject item = new JSONObject();
            try {
                item.put("id", device.getId());
                item.put("name", String.valueOf(device.getProductName()));
                item.put("channels", new JSONArray(device.getChannelCounts()));
                item.put("type", device.getType());
            } catch (Exception ignored) {}
            array.put(item);
        }
        return array.toString();
    }

    @JavascriptInterface public void selectUsb(int id) {
        AudioDeviceInfo target = outputs.get(id);
        if (target == null) {
            post("window.onNativeAudioRoute&&window.onNativeAudioRoute('SALIDA USB DESCONECTADA')");
            return;
        }
        selectedId = id;
        boolean routed = false;
        String message = "USB DETECTADO; SALIDA MULTIMEDIA SEGÚN ANDROID/WEBVIEW";
        if (Build.VERSION.SDK_INT >= 31) {
            AudioDeviceInfo communication = null;
            for (AudioDeviceInfo device : audio.getAvailableCommunicationDevices()) {
                if (device.getId() == id) { communication = device; break; }
            }
            if (communication != null) {
                audio.setMode(AudioManager.MODE_IN_COMMUNICATION);
                routed = audio.setCommunicationDevice(communication);
                message = routed
                        ? "USB SELECCIONADO COMO DISPOSITIVO DE COMUNICACIÓN; WEBVIEW PUEDE REQUERIR setSinkId"
                        : "ANDROID NO ACEPTÓ LA RUTA DE COMUNICACIÓN USB";
            }
        }
        final String status = message;
        post("window.onNativeAudioRoute&&window.onNativeAudioRoute(" + JSONObject.quote(status) + ")");
        scan();
    }

    private void post(String script) {
        if (web != null) web.post(() -> web.evaluateJavascript(script, null));
    }

    void close() {
        if (Build.VERSION.SDK_INT >= 23 && audio != null) audio.unregisterAudioDeviceCallback(callback);
        if (Build.VERSION.SDK_INT >= 31 && audio != null) {
            audio.clearCommunicationDevice();
            audio.setMode(AudioManager.MODE_NORMAL);
        }
    }
}
