#include "MidiManager.h"
#include <QMetaObject>
#include <vector>
#include <QPointer>
#ifdef Q_OS_ANDROID
#include <jni.h>
#include <atomic>
#endif
#ifdef ARECSON_HAS_RTMIDI
#include <RtMidi.h>
#endif

#ifdef Q_OS_ANDROID
std::atomic<MidiManager*> MidiManager::androidInstance{nullptr};
#endif

MidiManager::MidiManager(QObject *parent) : QObject(parent)
{
#ifdef Q_OS_ANDROID
    androidInstance.store(this, std::memory_order_release);
#endif
    refreshInputs();
}
MidiManager *MidiManager::instanceForAndroid() noexcept
{
    return androidInstance.load(std::memory_order_acquire);
}

MidiManager::~MidiManager()
{
    closeInput();
#ifdef Q_OS_ANDROID
    MidiManager *expected = this;
    androidInstance.compare_exchange_strong(expected, nullptr, std::memory_order_acq_rel);
#endif
}

void MidiManager::refreshInputs()
{
    inputs.clear();
#ifdef ARECSON_HAS_RTMIDI
    try {
        RtMidiIn scan;
        const unsigned int count = scan.getPortCount();
        for (unsigned int i = 0; i < count; ++i)
            inputs << QString::fromStdString(scan.getPortName(i));
        backendAvailable = true;
        errorText.clear();
    } catch (const RtMidiError &e) {
        backendAvailable = false;
        errorText = QString::fromStdString(e.getMessage());
    }
#elif defined(Q_OS_ANDROID)
    inputs << "Android system MIDI (USB MIDI devices)";
    backendAvailable = true;
    errorText.clear();
#elif defined(_WIN32)
    const UINT count = midiInGetNumDevs();
    for (UINT i = 0; i < count; ++i) {
        MIDIINCAPSW caps{};
        if (midiInGetDevCapsW(i, &caps, sizeof(caps)) == MMSYSERR_NOERROR)
            inputs << QString::fromWCharArray(caps.szPname);
    }
    backendAvailable = true;
    errorText.clear();
#else
    backendAvailable = false;
    errorText = "No MIDI backend is available in this build.";
#endif
}
void MidiManager::refresh() { closeInput(); refreshInputs(); }
QStringList MidiManager::availableInputs() const { return inputs; }
bool MidiManager::isAvailable() const { return backendAvailable; }
QString MidiManager::lastError() const { return errorText; }

#ifdef ARECSON_HAS_RTMIDI
void MidiManager::midiCallback(double, std::vector<unsigned char> *message, void *userData)
{
    if (!message || message->empty() || !userData) return;
    auto *self = static_cast<MidiManager *>(userData);
    const int status = message->at(0);
    const int data1 = message->size() > 1 ? message->at(1) : 0;
    const int data2 = message->size() > 2 ? message->at(2) : 0;
    QMetaObject::invokeMethod(self, [self, status, data1, data2] {
        emit self->midiMessage(status, data1, data2);
    }, Qt::QueuedConnection);
}
#endif
#ifdef _WIN32
void CALLBACK MidiManager::winMidiCallback(HMIDIIN, UINT message, DWORD_PTR instance, DWORD_PTR param1, DWORD_PTR)
{
    if (message != MIM_DATA || !instance) return;
    auto *self = reinterpret_cast<MidiManager *>(instance);
    const DWORD packed = static_cast<DWORD>(param1);
    const int status = packed & 0xFF;
    const int data1 = (packed >> 8) & 0x7F;
    const int data2 = (packed >> 16) & 0x7F;
    QMetaObject::invokeMethod(self, [self, status, data1, data2] {
        emit self->midiMessage(status, data1, data2);
    }, Qt::QueuedConnection);
}
#endif

void MidiManager::closeInput()
{
#ifdef ARECSON_HAS_RTMIDI
    if (input) {
        try {
            if (input->isPortOpen()) input->closePort();
        } catch (...) {}
        input.reset();
    }
#endif
#ifdef _WIN32
    if (winMidiInput) {
        midiInStop(winMidiInput);
        midiInReset(winMidiInput);
        midiInClose(winMidiInput);
        winMidiInput = nullptr;
    }
#endif
}

bool MidiManager::openInput(int index)
{
    closeInput();
#ifdef ARECSON_HAS_RTMIDI
    try {
        input = std::make_unique<RtMidiIn>();
        if (index < 0 || static_cast<unsigned int>(index) >= input->getPortCount()) {
            errorText = "Selected MIDI input is no longer available.";
            input.reset();
            emit inputError(errorText);
            return false;
        }
        const std::string name = input->getPortName(static_cast<unsigned int>(index));
        input->ignoreTypes(false, false, false);
        input->openPort(static_cast<unsigned int>(index), "ARECSON DJ STUDIO");
        input->setCallback(&MidiManager::midiCallback, this);
        emit inputOpened(QString::fromStdString(name));
        return true;
    } catch (const RtMidiError &e) {
        errorText = QString::fromStdString(e.getMessage());
        input.reset();
        emit inputError(errorText);
        return false;
    }
#elif defined(Q_OS_ANDROID)
    if (index != 0) {
        errorText = "Android MIDI input index is unavailable.";
        emit inputError(errorText);
        return false;
    }
    emit inputOpened("Android system MIDI — USB devices are detected by Android");
    return true;
#elif defined(_WIN32)
    if (index < 0 || static_cast<UINT>(index) >= midiInGetNumDevs()) {
        errorText = "Selected MIDI input is no longer available.";
        emit inputError(errorText);
        return false;
    }
    const MMRESULT opened = midiInOpen(&winMidiInput, static_cast<UINT>(index),
        reinterpret_cast<DWORD_PTR>(&MidiManager::winMidiCallback),
        reinterpret_cast<DWORD_PTR>(this), CALLBACK_FUNCTION);
    if (opened != MMSYSERR_NOERROR) {
        winMidiInput = nullptr;
        errorText = QString("Windows MIDI input error %1").arg(opened);
        emit inputError(errorText);
        return false;
    }
    const MMRESULT started = midiInStart(winMidiInput);
    if (started != MMSYSERR_NOERROR) {
        midiInClose(winMidiInput);
        winMidiInput = nullptr;
        errorText = QString("Windows MIDI start error %1").arg(started);
        emit inputError(errorText);
        return false;
    }
    emit inputOpened(inputs.value(index));
    return true;
#else
    Q_UNUSED(index);
    emit inputError(errorText);
    return false;
#endif
}

#ifdef Q_OS_ANDROID
extern "C" JNIEXPORT void JNICALL
Java_org_arecson_dj_UsbMidiActivity_nativeOnMidiMessage(
    JNIEnv*, jclass, jint status, jint data1, jint data2)
{
    MidiManager *self = MidiManager::instanceForAndroid();
    if (!self) return;
    QMetaObject::invokeMethod(self, [self, status, data1, data2] {
        emit self->midiMessage(status, data1, data2);
    }, Qt::QueuedConnection);
}

extern "C" JNIEXPORT void JNICALL
Java_org_arecson_dj_UsbMidiActivity_nativeOnMidiDevice(
    JNIEnv *env, jclass, jstring name, jboolean connected)
{
    MidiManager *self = MidiManager::androidInstance.load(std::memory_order_acquire);
    if (!self) return;
    QString deviceName;
    if (name) {
        const jchar *chars = env->GetStringChars(name, nullptr);
        const jsize length = env->GetStringLength(name);
        deviceName = QString::fromUtf16(reinterpret_cast<const char16_t*>(chars), length);
        env->ReleaseStringChars(name, chars);
    }
    QMetaObject::invokeMethod(self, [self, deviceName, connected] {
        if (connected) emit self->inputOpened(deviceName);
        else emit self->inputError("USB MIDI device disconnected or unavailable.");
    }, Qt::QueuedConnection);
}
#endif
