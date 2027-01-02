package com.arecson.djstudio;

import android.app.Activity;
import android.os.Bundle;
import android.os.Build;
import android.view.View;
import android.view.WindowInsets;
import android.webkit.WebChromeClient;
import android.webkit.WebView;
import android.webkit.WebViewClient;
import android.webkit.WebSettings;
import android.webkit.ValueCallback;
import android.net.Uri;
import android.content.Intent;
import android.content.ActivityNotFoundException;
import android.util.Base64;
import android.os.Environment;
import android.webkit.JavascriptInterface;
import android.widget.Toast;
import java.io.File;
import java.io.FileOutputStream;

public class MainActivity extends Activity {
    private WebView webView;
    private ValueCallback<Uri[]> fileCallback;
    private static final int FILE_CHOOSER = 4102;
    private MidiBridge midiBridge;
    private UsbAudioRouter audioRouter;
    private UsbPermissionBridge usbPermissionBridge;
    private int insetTop, insetBottom;

    @Override public void onCreate(Bundle state) {
        super.onCreate(state);
        getWindow().setStatusBarColor(android.graphics.Color.rgb(9,13,24));
        getWindow().setNavigationBarColor(android.graphics.Color.rgb(9,13,24));
        if (Build.VERSION.SDK_INT >= 30) {
            getWindow().setDecorFitsSystemWindows(false);
        }
        webView = new WebView(this);
        webView.setBackgroundColor(android.graphics.Color.rgb(9,13,24));
        webView.setOnApplyWindowInsetsListener((view, insets) -> {
            int top, bottom;
            if (Build.VERSION.SDK_INT >= 30) {
                android.graphics.Insets bars = insets.getInsets(WindowInsets.Type.systemBars() | WindowInsets.Type.displayCutout());
                top = bars.top;
                bottom = bars.bottom;
            } else {
                top = insets.getSystemWindowInsetTop();
                bottom = insets.getSystemWindowInsetBottom();
            }
            if (top != insetTop || bottom != insetBottom) {
                insetTop = top;
                insetBottom = bottom;
                view.setPadding(0, top, 0, bottom);
            }
            return insets;
        });
        WebSettings settings = webView.getSettings();
        settings.setJavaScriptEnabled(true);
        settings.setDomStorageEnabled(true);
        settings.setMediaPlaybackRequiresUserGesture(false);
        settings.setAllowFileAccess(true);
        settings.setAllowContentAccess(true);
        midiBridge = new MidiBridge(this, webView);
        audioRouter = new UsbAudioRouter(this, webView);
        usbPermissionBridge = new UsbPermissionBridge(this, webView);
        webView.addJavascriptInterface(midiBridge, "ArecsonNative");
        webView.addJavascriptInterface(audioRouter, "ArecsonAudio");
        webView.addJavascriptInterface(usbPermissionBridge, "ArecsonUsb");
        webView.setWebViewClient(new WebViewClient());
        webView.setWebChromeClient(new WebChromeClient() {
            @Override public boolean onShowFileChooser(WebView view, ValueCallback<Uri[]> callback, FileChooserParams params) {
                if (fileCallback != null) fileCallback.onReceiveValue(null);
                fileCallback = callback;
                Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT);
                intent.addCategory(Intent.CATEGORY_OPENABLE);
                intent.setType("audio/*");
                intent.putExtra(Intent.EXTRA_ALLOW_MULTIPLE, true);
                try { startActivityForResult(intent, FILE_CHOOSER); return true; }
                catch (ActivityNotFoundException ex) { fileCallback = null; return false; }
            }
        });
        setContentView(webView);
        webView.requestApplyInsets();
        webView.loadUrl("file:///android_asset/www/index.html");
    }

    @Override protected void onResume() {
        super.onResume();
        if (usbPermissionBridge != null) usbPermissionBridge.scan();
        if (midiBridge != null) midiBridge.scanDevices();
        if (audioRouter != null) audioRouter.scan();
    }

    @Override protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        super.onActivityResult(requestCode, resultCode, data);
        if (requestCode == FILE_CHOOSER && fileCallback != null) {
            Uri[] results = null;
            if (resultCode == RESULT_OK && data != null) {
                if (data.getClipData() != null) {
                    int n = data.getClipData().getItemCount();
                    results = new Uri[n];
                    for (int i=0;i<n;i++) results[i] = data.getClipData().getItemAt(i).getUri();
                } else if (data.getData() != null) results = new Uri[]{data.getData()};
            }
            fileCallback.onReceiveValue(results);
            fileCallback = null;
        }
    }

    @JavascriptInterface public void saveRecording(String base64, String filename) {
        try {
            byte[] bytes = Base64.decode(base64, Base64.DEFAULT);
            File dir = new File(getExternalFilesDir(Environment.DIRECTORY_MUSIC), "ARECSON");
            if (!dir.exists()) dir.mkdirs();
            String safe = filename.replaceAll("[^A-Za-z0-9._-]", "_");
            File out = new File(dir, safe);
            try (FileOutputStream stream = new FileOutputStream(out)) { stream.write(bytes); }
            runOnUiThread(() -> Toast.makeText(this, "Grabación guardada: " + out.getName(), Toast.LENGTH_LONG).show());
        } catch (Exception e) {
            runOnUiThread(() -> Toast.makeText(this, "Error guardando la grabación", Toast.LENGTH_LONG).show());
        }
    }

    @Override public void onBackPressed() {
        if (webView != null && webView.canGoBack()) webView.goBack(); else super.onBackPressed();
    }

    @Override protected void onDestroy() {
        if (usbPermissionBridge != null) usbPermissionBridge.close();
        if (audioRouter != null) audioRouter.close();
        if (midiBridge != null) midiBridge.close();
        if (webView != null) webView.destroy();
        super.onDestroy();
    }
}
