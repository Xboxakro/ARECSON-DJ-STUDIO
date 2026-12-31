#include "Deck.h"
#include <QFileInfo>

Deck::Deck(QObject *parent) : QObject(parent)
{
    player.setAudioOutput(&output);
    output.setVolume(0.85);
    connect(&player, &QMediaPlayer::positionChanged, this, &Deck::positionChanged);
    connect(&player, &QMediaPlayer::durationChanged, this, &Deck::durationChanged);
    connect(&player, &QMediaPlayer::playbackStateChanged, this, [this](QMediaPlayer::PlaybackState state) {
        emit playbackChanged(state == QMediaPlayer::PlayingState);
    });
    connect(&player, &QMediaPlayer::mediaStatusChanged, this, [this](QMediaPlayer::MediaStatus status) {
        if (status == QMediaPlayer::LoadedMedia || status == QMediaPlayer::BufferedMedia)
            loaded = true;
        if (status == QMediaPlayer::NoMedia)
            loaded = false;
    });
}

void Deck::load(const QUrl &url)
{
    loaded = false;
    cuePositionMs = 0;
    hotCues = {{-1, -1, -1, -1}};
    player.stop();
    player.setSource(url);
    emit trackLoaded(url.isLocalFile() ? QFileInfo(url.toLocalFile()).fileName() : url.fileName());
}
void Deck::play() { if (loaded || !player.source().isEmpty()) player.play(); }
void Deck::pause() { player.pause(); }
void Deck::stop() { player.stop(); }
void Deck::seek(qint64 ms) { player.setPosition(ms); }
void Deck::setGain(float gain) { output.setVolume(qBound(0.0f, gain, 1.0f)); }
void Deck::setCue() { cuePositionMs = player.position(); }
void Deck::returnToCue() { player.pause(); player.setPosition(cuePositionMs); }
void Deck::setPitch(float percent) { player.setPlaybackRate(qBound(0.92, 1.0 + percent / 100.0, 1.08)); }
void Deck::setHotCue(int slot) { if (slot >= 0 && slot < 4) hotCues[static_cast<size_t>(slot)] = player.position(); }
void Deck::triggerHotCue(int slot) { if (slot < 0 || slot >= 4) return; auto &cue = hotCues[static_cast<size_t>(slot)]; if (cue < 0) { cue = player.position(); return; } player.setPosition(cue); player.play(); }
qint64 Deck::position() const { return player.position(); }
qint64 Deck::duration() const { return player.duration(); }
bool Deck::isLoaded() const { return loaded || !player.source().isEmpty(); }
