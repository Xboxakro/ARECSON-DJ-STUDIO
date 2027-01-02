#pragma once

#include <QObject>
#include <QUrl>
#include <array>
#include "AudioEngine.h"

class Deck final : public QObject
{
    Q_OBJECT
public:
    explicit Deck(AudioEngine* engine, int index, QObject *parent = nullptr);
    void load(const QUrl &url);
    void play();
    void pause();
    void stop();
    void seek(qint64 positionMs);
    void setGain(float gain);
    void setCue();
    void returnToCue();
    void setPitch(float percent);
    void setEq(float lowDb, float midDb, float highDb);
    void setFilter(float amount);
    void setEcho(float amount);
    void setFx(int effect, float wet, float parameter = 0.5f);
    void setHotCue(int slot);
    void triggerHotCue(int slot);
    bool hasHotCue(int slot) const noexcept;
    qint64 hotCuePosition(int slot) const noexcept;
    float bpm() const noexcept;
    float beatOffsetMs() const noexcept;
    float pitch() const noexcept;
    void setJogTouch(bool touched);
    void setJogRate(float rate);
    void jogStep(int encoderDelta);
    void setCueMonitor(bool enabled);
    void toggleBeatLoop(double beats);
    void updateLoop();
    void setLoopIn();
    void setLoopOut();
    void toggleLoop();
    bool loopActive() const noexcept;
    qint64 loopStart() const noexcept;
    qint64 loopEnd() const noexcept;
    qint64 position() const;
    qint64 duration() const;
    bool isLoaded() const;

signals:
    void positionChanged(qint64 position);
    void durationChanged(qint64 duration);
    void playbackChanged(bool playing);
    void trackLoaded(const QString &name);

private:
    void tryPendingPlay(int generation);
    AudioEngine* engine_;
    int index_;
    QUrl source_;
    qint64 cuePositionMs_ = 0;
    std::array<qint64, 4> hotCues_{{-1, -1, -1, -1}};
    float gain_ = 0.85f;
    float pitch_ = 0.0f;
    bool jogWasPlaying_ = false;
    bool jogTouched_ = false;
    bool playing_ = false;
    bool pendingPlay_ = false;
    int pendingPlayAttempts_ = 0;
    int loadGeneration_ = 0;
    bool loopActive_ = false;
    double activeBeatLoopBeats_ = 0.0;
    bool manualLoopInSet_ = false;
    qint64 loopStartMs_ = 0;
    qint64 loopEndMs_ = 0;
};
