package com.arecson.djstudio;
import android.content.*;import android.hardware.usb.*;import android.os.*;import android.app.PendingIntent;import android.webkit.*;import java.util.*;
public final class UsbPermissionBridge{
 private static final String ACTION="com.arecson.djstudio.USB_PERMISSION";
 private final Context context;private final UsbManager manager;private final WebView web;private final BroadcastReceiver receiver;
 UsbPermissionBridge(Context c,WebView w){context=c;web=w;manager=(UsbManager)c.getSystemService(Context.USB_SERVICE);
  receiver=new BroadcastReceiver(){@Override public void onReceive(Context x,Intent i){String a=i.getAction();if(ACTION.equals(a)){UsbDevice d=i.getParcelableExtra(UsbManager.EXTRA_DEVICE);boolean ok=i.getBooleanExtra(UsbManager.EXTRA_PERMISSION_GRANTED,false);status(ok?"PERMISO CONCEDIDO":"PERMISO DENEGADO");scan();}else if(UsbManager.ACTION_USB_DEVICE_ATTACHED.equals(a)||UsbManager.ACTION_USB_DEVICE_DETACHED.equals(a)){scan();}}};
  IntentFilter f=new IntentFilter();f.addAction(ACTION);f.addAction(UsbManager.ACTION_USB_DEVICE_ATTACHED);f.addAction(UsbManager.ACTION_USB_DEVICE_DETACHED);
  if(Build.VERSION.SDK_INT>=33)c.registerReceiver(receiver,f,Context.RECEIVER_NOT_EXPORTED);else c.registerReceiver(receiver,f);scan();
 }
 @JavascriptInterface public void scan(){if(manager==null){status("USB API NO DISPONIBLE");return;}int n=manager.getDeviceList().size(),granted=0;for(UsbDevice d:manager.getDeviceList().values()){if(manager.hasPermission(d)){granted++;continue;}PendingIntent pi=PendingIntent.getBroadcast(context,d.getDeviceId(),new Intent(ACTION).setPackage(context.getPackageName()),PendingIntent.FLAG_UPDATE_CURRENT|(Build.VERSION.SDK_INT>=23?PendingIntent.FLAG_IMMUTABLE:0));try{manager.requestPermission(d,pi);}catch(Exception e){status("ERROR PIDIENDO PERMISO");}}status(n==0?"SIN DISPOSITIVOS USB":granted+"/"+n+" PERMISOS USB");}
 private void status(String s){if(web!=null)web.post(()->web.evaluateJavascript("window.onNativeUsbPermission&&window.onNativeUsbPermission("+org.json.JSONObject.quote(s)+")",null));}
 void close(){try{context.unregisterReceiver(receiver);}catch(Exception ignored){}}
}