#include "MidiManager.h"

#ifdef ARECSON_HAS_RTMIDI
#include <RtMidi.h>
#endif

MidiManager::MidiManager(QObject *parent) : QObject(parent)
{
#ifdef ARECSON_HAS_RTMIDI
    try {
        RtMidiIn midi;
        const unsigned int count = midi.getPortCount();
        for (unsigned int i = 0; i < count; ++i)
            inputs << QString::fromStdString(midi.getPortName(i));
        backendAvailable = true;
    } catch (...) {
        backendAvailable = false;
    }
#endif
}

QStringList MidiManager::availableInputs() const { return inputs; }
bool MidiManager::isAvailable() const { return backendAvailable; }
