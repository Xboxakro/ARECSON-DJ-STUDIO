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
}
MidiManager::~MidiManager() { closeInput(); }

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
#else
    backendAvailable = false;
    errorText = "RtMidi support was not included in this build.";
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
#else
    Q_UNUSED(index);
    emit inputError(errorText);
    return false;
#endif
}
