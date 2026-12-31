#pragma once
#include <QObject>
#include <QStringList>
#include <vector>
#include <memory>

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

signals:
    void midiMessage(int status, int data1, int data2);
    void inputOpened(const QString &name);
    void inputError(const QString &message);

private:
    void refreshInputs();
    QStringList inputs;
    bool backendAvailable = false;
    QString errorText;
#ifdef ARECSON_HAS_RTMIDI
    std::unique_ptr<RtMidiIn> input;
    static void midiCallback(double deltaTime, std::vector<unsigned char> *message, void *userData);
#endif
};
