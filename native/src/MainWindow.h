#pragma once
#include <QMainWindow>
#include <QFrame>
#include <QResizeEvent>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QLabel>
#include <QSlider>
#include <QPushButton>
#include <QComboBox>
#include <QHash>
#include <QDial>
#include <QProgressBar>
#include <QPlainTextEdit>
#include "WaveformWidget.h"
#include "Deck.h"
#include "MidiManager.h"

class JogPlatterWidget;

class MainWindow final : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);
private:
    QWidget *buildDeck(const QString &name, Deck *deck, QLabel **trackLabel,
                       QSlider **volume, QSlider **seek, QLabel **timeLabel);
    void refreshDeck(Deck *deck, QSlider *seek, QLabel *timeLabel, qint64 position);
    void refreshMidiDevices();
    void refreshAudioDevices();
    void beginMidiLearn(const QString &action, const QString &label);
    void handleMidiMessage(int status, int data1, int data2);
    void activateMidiAction(const QString &action, int value);
    AudioEngine engine;
    Deck leftDeck;
    Deck rightDeck;
    MidiManager midi;
    QSlider *leftVolume = nullptr;
    QSlider *rightVolume = nullptr;
    QDial *masterVolume = nullptr;
    QSlider *crossfader = nullptr;
    QSlider *cueMix = nullptr;
    QDial *cueVolume = nullptr;
    QSlider *leftSeek = nullptr;
    QSlider *rightSeek = nullptr;
    QSlider *leftPitch = nullptr;
    QSlider *rightPitch = nullptr;
    QLabel *leftTrack = nullptr;
    QLabel *rightTrack = nullptr;
    QLabel *leftTime = nullptr;
    QLabel *rightTime = nullptr;
    QLabel *midiActivity = nullptr;
    QPlainTextEdit *midiMonitor = nullptr;
    QComboBox *midiDevices = nullptr;
    QComboBox *midiOutputDevices = nullptr;
    QComboBox *audioOutputs = nullptr;
    QStringList knownAudioOutputNames;
    WaveformWidget *leftWaveform = nullptr;
    WaveformWidget *rightWaveform = nullptr;
    JogPlatterWidget *leftJogWidget = nullptr;
    JogPlatterWidget *rightJogWidget = nullptr;
    QProgressBar *leftMeter = nullptr;
    QProgressBar *rightMeter = nullptr;
    QProgressBar *masterMeter = nullptr;
    float masterGain = 0.85f;
    float leftTrim = 1.0f;
    float rightTrim = 1.0f;
    QHash<QString, QString> midiMap;
    QHash<QString, QDial*> midiDials;
    QHash<QString, QSlider*> midiSliders;
    QHash<QString, QPushButton*> midiButtons;
    QHash<QString, QAction*> keyboardActions;
    QString learningAction;
    bool midiJogTouchA = false;
    bool midiJogTouchB = false;
    QFrame *controllerShell = nullptr;
    void updateMix();
    void loadTrackIntoDeck(Deck *deck, WaveformWidget *waveform);
    void stopSessionRecording();
    void finishRecordingIfReady();
    QString mp3RecordingTempPath;
    QString mp3RecordingFinalPath;
protected:
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dropEvent(QDropEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
};
