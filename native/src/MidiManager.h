#pragma once
#include <QObject>
#include <QStringList>
#include <vector>
#include <memory>
#ifdef Q_OS_ANDROID
#include <atomic>
#endif
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <mmsystem.h>
#endif

#ifdef ARECSON_HAS_RTMIDI
class RtMidiIn;
#endif

class MidiManager final : public QObject
{
    Q_OBJECT
public:
    explicit MidiManager(QObject *parent = nullptr);
    ~MidiManager() override;
    QStringList availableInputs() const;
    bool isAvailable() const;
    void refresh();
    bool openInput(int index);
    void closeInput();
    QString lastError() const;
#ifdef Q_OS_ANDROID
    static MidiManager *instanceForAndroid() noexcept;
#endif

signals:
    void midiMessage(int status, int data1, int data2);
    void inputOpened(const QString &name);
    void inputError(const QString &message);

private:
    void refreshInputs();
    QStringList inputs;
    bool backendAvailable = false;
    QString errorText;
#ifdef Q_OS_ANDROID
    static std::atomic<MidiManager*> androidInstance;
#endif
#ifdef ARECSON_HAS_RTMIDI
    std::unique_ptr<RtMidiIn> input;
    static void midiCallback(double deltaTime, std::vector<unsigned char> *message, void *userData);
#endif
#ifdef _WIN32
    HMIDIIN winMidiInput = nullptr;
    static void CALLBACK winMidiCallback(HMIDIIN, UINT, DWORD_PTR, DWORD_PTR, DWORD_PTR);
#endif
};
