#pragma once

#include <QObject>
#include <QMediaPlayer>
#include <QAudioOutput>
#include <QUrl>
#include <array>

class Deck final : public QObject
{
    Q_OBJECT
public:
    explicit Deck(QObject *parent = nullptr);

    void load(const QUrl &url);
    void play();
    void pause();
    void stop();
    void seek(qint64 positionMs);
    void setGain(float gain);
    void setCue();
    void returnToCue();
    void setPitch(float percent);
    void setHotCue(int slot);
    void triggerHotCue(int slot);

    qint64 position() const;
    qint64 duration() const;
    bool isLoaded() const;

signals:
    void positionChanged(qint64 position);
    void durationChanged(qint64 duration);
    void playbackChanged(bool playing);
    void trackLoaded(const QString &name);

private:
    QMediaPlayer player;
    QAudioOutput output;
    qint64 cuePositionMs = 0;
    std::array<qint64, 4> hotCues{{-1, -1, -1, -1}};
    bool loaded = false;
};
