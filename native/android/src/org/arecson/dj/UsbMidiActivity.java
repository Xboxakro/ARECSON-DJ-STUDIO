package org.arecson.dj;

import android.content.Context;
import android.media.midi.MidiDevice;
import android.media.midi.MidiDeviceInfo;
import android.media.midi.MidiOutputPort;
import android.media.midi.MidiManager;
import android.media.midi.MidiReceiver;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.util.Log;
import org.qtproject.qt.android.bindings.QtActivity;

public class UsbMidiActivity extends QtActivity {
    private static final String TAG = "ArecsonUsbMidi";
    private MidiManager midiManager;
    private MidiDevice openedDevice;
    private MidiOutputPort outputPort;
    private MidiReceiver midiReceiver;
    private final Handler handler = new Handler(Looper.getMainLooper());

    private static native void nativeOnMidiMessage(int status, int data1, int data2);
    private static native void nativeOnMidiDevice(String name, boolean connected);

    @Override public void onCreate(Bundle state) {
        super.onCreate(state);
        midiManager = (MidiManager)getSystemService(Context.MIDI_SERVICE);
        if (midiManager != null) {
            midiManager.registerDeviceCallback(new MidiManager.DeviceCallback() {
                @Override public void onDeviceAdded(MidiDeviceInfo info) { connectFirstInput(); }
                @Override public void onDeviceRemoved(MidiDeviceInfo info) { connectFirstInput(); }
            }, handler);
            handler.postDelayed(this::connectFirstInput, 1800);
        }
    }

    private void connectFirstInput() {
        if (midiManager == null) return;
        MidiDeviceInfo[] devices = midiManager.getDevices();
        for (MidiDeviceInfo info : devices) {
            // Only bind to the physical USB controller, not Android virtual MIDI ports.
            if (info.getType() != MidiDeviceInfo.TYPE_USB) continue;
            for (MidiDeviceInfo.PortInfo port : info.getPorts()) {
                if (port.getType() == MidiDeviceInfo.PortInfo.TYPE_OUTPUT) {
                    midiManager.openDevice(info, device -> {
                        if (device == null) return;
                        closeCurrent();
                        openedDevice = device;
                        outputPort = device.openOutputPort(port.getPortNumber());
                        if (outputPort == null) { closeCurrent(); return; }
                        midiReceiver = new MidiReceiver() {
                            private int runningStatus = 0;
                            private int first = -1;
                            @Override public void onSend(byte[] data, int offset, int count,
                                                         long timestamp) {
                                for (int i = offset; i < offset + count; i++) {
                                    int value = data[i] & 0xff;
                                    if (value >= 0xF8) continue;
                                    if (value >= 0x80) {
                                        runningStatus = value;
                                        first = -1;
                                    } else if (runningStatus >= 0x80 && runningStatus < 0xF0) {
                                        if (first < 0) first = value;
                                        else {
                                            nativeOnMidiMessage(runningStatus, first, value);
                                            first = -1;
                                        }
                                    }
                                }
                            }
                        };
                        outputPort.registerReceiver(midiReceiver);
                        nativeOnMidiDevice(info.getProperties().getString(
                            MidiDeviceInfo.PROPERTY_NAME), true);
                    }, handler);
                    return;
                }
            }
        }
        closeCurrent();
    }

    private void closeCurrent() {
        final boolean wasConnected = openedDevice != null;
        if (outputPort != null) {
            try { if (midiReceiver != null) outputPort.unregisterReceiver(midiReceiver); outputPort.close(); } catch (Exception ignored) {}
            outputPort = null;
            midiReceiver = null;
        }
        if (openedDevice != null) {
            try { openedDevice.close(); } catch (Exception ignored) {}
            openedDevice = null;
        }
        if (wasConnected) nativeOnMidiDevice("USB MIDI", false);
    }

    @Override protected void onDestroy() {
        closeCurrent();
        super.onDestroy();
    }
}
