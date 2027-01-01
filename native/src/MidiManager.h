#pragma once
#include <QObject>
#include <QStringList>
#include <vector>
#include <memory>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <mmsystem.h>
#endif

#ifdef ARECSON_HAS_RTMIDI
class RtMidiIn;
class RtMidiOut;
#endif

class MidiManager final : public QObject
{
    Q_OBJECT
public:
    explicit MidiManager(QObject *parent = nullptr);
    ~MidiManager() override;
    QStringList availableInputs() const;
    QStringList availableOutputs() const;
    bool isAvailable() const;
    void refresh();
    bool checkForDeviceChanges();
    bool openInput(int index);
    bool openOutput(int index);
    void closeOutput();
    bool sendOutputMessage(int status, int data1, int data2);
    void closeInput();
    QString lastError() const;

signals:
    void midiMessage(int status, int data1, int data2);
    void inputOpened(const QString &name);
    void inputError(const QString &message);

private:
    void refreshInputs();
    void refreshOutputs();
    QStringList inputs;
    QStringList outputs;
    bool backendAvailable = false;
    QString errorText;
#ifdef ARECSON_HAS_RTMIDI
    std::unique_ptr<RtMidiIn> input;
    std::unique_ptr<RtMidiOut> output;
    static void midiCallback(double deltaTime, std::vector<unsigned char> *message, void *userData);
#endif
#ifdef _WIN32
    HMIDIIN winMidiInput = nullptr;
    HMIDIOUT winMidiOutput = nullptr;
    static void CALLBACK winMidiCallback(HMIDIIN, UINT, DWORD_PTR, DWORD_PTR, DWORD_PTR);
#endif
};
