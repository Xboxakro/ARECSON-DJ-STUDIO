package com.arecson.djstudio;

import android.app.PendingIntent;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.hardware.usb.UsbDevice;
import android.hardware.usb.UsbManager;
import android.os.Build;
import android.webkit.JavascriptInterface;
import android.webkit.WebView;
import org.json.JSONObject;
import java.util.HashSet;
import java.util.Map;
import java.util.Set;

public final class UsbPermissionBridge {
    private static final String ACTION = "com.arecson.djstudio.USB_PERMISSION";
    private final Context context;
    private final UsbManager manager;
    private final WebView web;
    private final Set<Integer> pending = new HashSet<>();
    private final BroadcastReceiver receiver;

    UsbPermissionBridge(Context context, WebView web) {
        this.context = context;
        this.web = web;
        manager = (UsbManager) context.getSystemService(Context.USB_SERVICE);
        receiver = new BroadcastReceiver() {
            @Override public void onReceive(Context c, Intent intent) {
                String action = intent.getAction();
                if (ACTION.equals(action)) {
                    UsbDevice device = getUsbDevice(intent);
                    if (device != null) {
                        pending.remove(device.getDeviceId());
                        status((intent.getBooleanExtra(UsbManager.EXTRA_PERMISSION_GRANTED, false)
                                ? "PERMISO OTG CONCEDIDO: " : "PERMISO OTG DENEGADO: ") + describe(device));
                    }
                    scan();
                } else if (UsbManager.ACTION_USB_DEVICE_ATTACHED.equals(action)) {
                    UsbDevice device = getUsbDevice(intent);
                    if (device != null) requestPermission(device);
                    scan();
                } else if (UsbManager.ACTION_USB_DEVICE_DETACHED.equals(action)) {
                    UsbDevice device = getUsbDevice(intent);
                    if (device != null) pending.remove(device.getDeviceId());
                    scan();
                }
            }
        };
        IntentFilter filter = new IntentFilter();
        filter.addAction(ACTION);
        filter.addAction(UsbManager.ACTION_USB_DEVICE_ATTACHED);
        filter.addAction(UsbManager.ACTION_USB_DEVICE_DETACHED);
        if (Build.VERSION.SDK_INT >= 33) context.registerReceiver(receiver, filter, Context.RECEIVER_NOT_EXPORTED);
        else context.registerReceiver(receiver, filter);
        scan();
    }

    private UsbDevice getUsbDevice(Intent intent) {
        if (Build.VERSION.SDK_INT >= 33) return intent.getParcelableExtra(UsbManager.EXTRA_DEVICE, UsbDevice.class);
        //noinspection deprecation
        return intent.getParcelableExtra(UsbManager.EXTRA_DEVICE);
    }

    @JavascriptInterface public void scan() {
        if (manager == null) { status("USB API NO DISPONIBLE"); return; }
        Map<String, UsbDevice> devices = manager.getDeviceList();
        if (devices.isEmpty()) { status("SIN DISPOSITIVOS USB OTG"); return; }
        int granted = 0;
        StringBuilder list = new StringBuilder();
        for (UsbDevice device : devices.values()) {
            if (list.length() > 0) list.append(" · ");
            list.append(describe(device));
            if (manager.hasPermission(device)) granted++;
            else requestPermission(device);
        }
        status(granted + "/" + devices.size() + " CON PERMISO · " + list);
    }

    private void requestPermission(UsbDevice device) {
        if (manager == null || manager.hasPermission(device) || pending.contains(device.getDeviceId())) return;
        int flags = PendingIntent.FLAG_UPDATE_CURRENT;
        // UsbManager fills the permission-result Intent with device/grant extras.
        if (Build.VERSION.SDK_INT >= 31) flags |= PendingIntent.FLAG_MUTABLE;
        else if (Build.VERSION.SDK_INT >= 23) flags |= PendingIntent.FLAG_IMMUTABLE;
        Intent result = new Intent(ACTION).setPackage(context.getPackageName());
        PendingIntent permissionIntent = PendingIntent.getBroadcast(context, device.getDeviceId(), result, flags);
        pending.add(device.getDeviceId());
        try { manager.requestPermission(device, permissionIntent); }
        catch (RuntimeException error) {
            pending.remove(device.getDeviceId());
            status("ERROR SOLICITANDO PERMISO OTG: " + describe(device));
        }
    }

    private String describe(UsbDevice d) {
        return "USB " + d.getVendorId() + ":" + d.getProductId() + " (" + d.getDeviceName() + ")";
    }

    private void status(String value) {
        if (web != null) web.post(() -> web.evaluateJavascript(
                "window.onNativeUsbPermission&&window.onNativeUsbPermission(" + JSONObject.quote(value) + ")", null));
    }

    void close() {
        try { context.unregisterReceiver(receiver); } catch (Exception ignored) {}
        pending.clear();
    }
}
