#pragma once
#include <QMainWindow>
#include <QLabel>
#include <QSlider>
#include <QPushButton>
#include <QComboBox>
#include "Deck.h"
#include "MidiManager.h"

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
    Deck leftDeck;
    Deck rightDeck;
    MidiManager midi;
    QSlider *leftVolume = nullptr;
    QSlider *rightVolume = nullptr;
    QSlider *masterVolume = nullptr;
    QSlider *crossfader = nullptr;
    QSlider *leftSeek = nullptr;
    QSlider *rightSeek = nullptr;
    QLabel *leftTrack = nullptr;
    QLabel *rightTrack = nullptr;
    QLabel *leftTime = nullptr;
    QLabel *rightTime = nullptr;
    QLabel *midiActivity = nullptr;
    QComboBox *midiDevices = nullptr;
    float masterGain = 0.85f;
    void updateMix();
};
