#include "MidiManager.h"
#include <QMetaObject>
#include <vector>
#include <QPointer>
#ifdef ARECSON_HAS_RTMIDI
#include <RtMidi.h>
#endif

MidiManager::MidiManager(QObject *parent) : QObject(parent)
{
    refreshInputs();
    refreshOutputs();
}
MidiManager::~MidiManager() { closeInput(); closeOutput(); }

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
void MidiManager::refreshOutputs()
{
    outputs.clear();
#ifdef ARECSON_HAS_RTMIDI
    try {
        RtMidiOut scan;
        const unsigned int count = scan.getPortCount();
        for (unsigned int i = 0; i < count; ++i)
            outputs << QString::fromStdString(scan.getPortName(i));
    } catch (const RtMidiError &e) {
        if (errorText.isEmpty()) errorText = QString::fromStdString(e.getMessage());
    }
#elif defined(_WIN32)
    const UINT count = midiOutGetNumDevs();
    for (UINT i = 0; i < count; ++i) {
        MIDIOUTCAPSW caps{};
        if (midiOutGetDevCapsW(i, &caps, sizeof(caps)) == MMSYSERR_NOERROR)
            outputs << QString::fromWCharArray(caps.szPname);
    }
#endif
}

void MidiManager::refresh() { closeInput(); closeOutput(); refreshInputs(); refreshOutputs(); }

bool MidiManager::checkForDeviceChanges()
{
    QStringList detectedInputs;
    QStringList detectedOutputs;
#ifdef ARECSON_HAS_RTMIDI
    try {
        RtMidiIn inputScan;
        RtMidiOut outputScan;
        for (unsigned int i = 0; i < inputScan.getPortCount(); ++i)
            detectedInputs << QString::fromStdString(inputScan.getPortName(i));
        for (unsigned int i = 0; i < outputScan.getPortCount(); ++i)
            detectedOutputs << QString::fromStdString(outputScan.getPortName(i));
    } catch (const RtMidiError &e) {
        // Keep the current active ports intact if a transient scan fails.
        errorText = QString::fromStdString(e.getMessage());
        return false;
    }
#elif defined(_WIN32)
    const UINT inputCount = midiInGetNumDevs();
    const UINT outputCount = midiOutGetNumDevs();
    for (UINT i = 0; i < inputCount; ++i) {
        MIDIINCAPSW caps{};
        if (midiInGetDevCapsW(i, &caps, sizeof(caps)) == MMSYSERR_NOERROR)
            detectedInputs << QString::fromWCharArray(caps.szPname);
    }
    for (UINT i = 0; i < outputCount; ++i) {
        MIDIOUTCAPSW caps{};
        if (midiOutGetDevCapsW(i, &caps, sizeof(caps)) == MMSYSERR_NOERROR)
            detectedOutputs << QString::fromWCharArray(caps.szPname);
    }
#else
    return false;
#endif
    return detectedInputs != inputs || detectedOutputs != outputs;
}
QStringList MidiManager::availableInputs() const { return inputs; }
QStringList MidiManager::availableOutputs() const { return outputs; }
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
    // The MIDI callback runs on a backend-owned thread. Use the QObject as
    // the queued-call context and guard the captured pointer so a late event
    // cannot dereference MidiManager while the input is being closed.
    QPointer<MidiManager> guard(self);
    QMetaObject::invokeMethod(self, [guard, status, data1, data2] {
        if (!guard) return;
        emit guard->midiMessage(status, data1, data2);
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
    // The WinMM callback runs on a backend-owned thread. Guard the queued
    // delivery so shutdown cannot leave a stale MidiManager pointer behind.
    QPointer<MidiManager> guard(self);
    QMetaObject::invokeMethod(self, [guard, status, data1, data2] {
        if (!guard) return;
        emit guard->midiMessage(status, data1, data2);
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

void MidiManager::closeOutput()
{
#ifdef _WIN32
    if (winMidiOutput) {
        midiOutReset(winMidiOutput);
        midiOutClose(winMidiOutput);
        winMidiOutput = nullptr;
    }
#endif
#ifdef ARECSON_HAS_RTMIDI
    if (output) {
        try { if (output->isPortOpen()) output->closePort(); } catch (...) {}
        output.reset();
    }
#endif
}

bool MidiManager::openOutput(int index)
{
#ifdef ARECSON_HAS_RTMIDI
    try {
        closeOutput();
        output = std::make_unique<RtMidiOut>();
        if (index < 0 || static_cast<unsigned int>(index) >= output->getPortCount()) {
            errorText = "Selected MIDI output is no longer available.";
            output.reset();
            return false;
        }
        output->openPort(static_cast<unsigned int>(index), "ARECSON DJ STUDIO LED");
        return true;
    } catch (const RtMidiError &e) {
        errorText = QString::fromStdString(e.getMessage());
        output.reset();
        return false;
    }
#elif defined(_WIN32)
    closeOutput();
    if (index < 0 || static_cast<UINT>(index) >= midiOutGetNumDevs()) {
        errorText = "Selected MIDI output is no longer available.";
        return false;
    }
    const MMRESULT result = midiOutOpen(&winMidiOutput, static_cast<UINT>(index), 0, 0, CALLBACK_NULL);
    if (result != MMSYSERR_NOERROR) {
        winMidiOutput = nullptr;
        errorText = QString("Windows MIDI output error %1").arg(result);
        return false;
    }
    return true;
#else
    Q_UNUSED(index);
    return false;
#endif
}

bool MidiManager::sendOutputMessage(int status, int data1, int data2)
{
    if (status < 0x80 || status > 0xEF || data1 < 0 || data1 > 127 || data2 < 0 || data2 > 127)
        return false;
#ifdef ARECSON_HAS_RTMIDI
    if (output && output->isPortOpen()) {
        std::vector<unsigned char> message{static_cast<unsigned char>(status),
            static_cast<unsigned char>(data1), static_cast<unsigned char>(data2)};
        try { output->sendMessage(&message); return true; } catch (...) { return false; }
    }
#endif
#ifdef _WIN32
    if (winMidiOutput) {
        const DWORD packed = static_cast<DWORD>(status | (data1 << 8) | (data2 << 16));
        return midiOutShortMsg(winMidiOutput, packed) == MMSYSERR_NOERROR;
    }
#endif
    return false;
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
        // Register the callback before opening the port so the first hardware
        // event cannot arrive in the small window between openPort and
        // setCallback (notably when a controller sends its initial state).
        input->setCallback(&MidiManager::midiCallback, this);
        input->openPort(static_cast<unsigned int>(index), "ARECSON DJ STUDIO");
        emit inputOpened(QString::fromStdString(name));
        return true;
    } catch (const RtMidiError &e) {
        errorText = QString::fromStdString(e.getMessage());
        input.reset();
        emit inputError(errorText);
        return false;
    }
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
