package com.arecson.djstudio;

import android.content.Context;
import android.media.AudioDeviceCallback;
import android.media.AudioDeviceInfo;
import android.media.AudioManager;
import android.os.Build;
import android.webkit.JavascriptInterface;
import android.webkit.WebView;
import java.util.*;
import org.json.*;

public final class UsbAudioRouter {
    private final AudioManager audio; private final WebView web;
    private final Map<Integer,AudioDeviceInfo> outputs=new HashMap<>();
    private final AudioDeviceCallback callback;
    UsbAudioRouter(Context context,WebView web){
        this.web=web;audio=(AudioManager)context.getSystemService(Context.AUDIO_SERVICE);
        callback=new AudioDeviceCallback(){@Override public void onAudioDevicesAdded(AudioDeviceInfo[] d){scan();}@Override public void onAudioDevicesRemoved(AudioDeviceInfo[] d){scan();}};
        if(Build.VERSION.SDK_INT>=23)audio.registerAudioDeviceCallback(callback,null);
        scan();
    }
    @JavascriptInterface public void scan(){outputs.clear();String name="ALTAVOZ TELÉFONO";int channels=0;
        if(Build.VERSION.SDK_INT>=23)for(AudioDeviceInfo d:audio.getDevices(AudioManager.GET_DEVICES_OUTPUTS)){
            if(d.getType()==AudioDeviceInfo.TYPE_USB_DEVICE||d.getType()==AudioDeviceInfo.TYPE_USB_HEADSET){
                outputs.put(d.getId(),d);CharSequence p=d.getProductName();name=p==null?"USB AUDIO":p.toString();
                int[] cs=d.getChannelCounts();if(cs!=null)for(int c:cs)channels=Math.max(channels,c);
            }
        }
        final String label=outputs.isEmpty()?"AUDIO: "+name:"AUDIO: "+name;final int count=outputs.size(),ch=channels;
        post("window.onNativeAudioStatus&&window.onNativeAudioStatus("+JSONObject.quote(label)+","+count+","+ch+")");
    }
    @JavascriptInterface public String getOutputs(){JSONArray a=new JSONArray();for(AudioDeviceInfo d:outputs.values()){JSONObject o=new JSONObject();try{o.put("id",d.getId());o.put("name",String.valueOf(d.getProductName()));o.put("channels",new JSONArray(d.getChannelCounts()));}catch(Exception ignored){}a.put(o);}return a.toString();}
    @JavascriptInterface public void selectUsb(int id){
        AudioDeviceInfo target=outputs.get(id);if(target==null){post("window.onNativeAudioRoute&&window.onNativeAudioRoute('SALIDA USB DESCONECTADA')");return;}
        if(Build.VERSION.SDK_INT>=31){
            AudioDeviceInfo comm=null;for(AudioDeviceInfo d:audio.getAvailableCommunicationDevices())if(d.getId()==id){comm=d;break;}
            if(comm!=null){boolean ok=audio.setCommunicationDevice(comm);audio.setMode(AudioManager.MODE_IN_COMMUNICATION);post("window.onNativeAudioRoute&&window.onNativeAudioRoute("+JSONObject.quote(ok?"USB ELEGIDO COMO DISPOSITIVO DE COMUNICACIÓN":"ANDROID RECHAZÓ LA RUTA")+")");}
            else post("window.onNativeAudioRoute&&window.onNativeAudioRoute('USB DETECTADO; ANDROID NO LO OFRECE COMO RUTA DE COMUNICACIÓN')");
        }else post("window.onNativeAudioRoute&&window.onNativeAudioRoute('USB DETECTADO; SELECCIÓN DE RUTA AUTOMÁTICA DEL SISTEMA')");
        scan();
    }
    private void post(String js){if(web!=null)web.post(()->web.evaluateJavascript(js,null));}
    void close(){if(Build.VERSION.SDK_INT>=23)audio.unregisterAudioDeviceCallback(callback);if(Build.VERSION.SDK_INT>=31){audio.clearCommunicationDevice();audio.setMode(AudioManager.MODE_NORMAL);}}
}