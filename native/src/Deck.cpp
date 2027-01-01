#include "Deck.h"
#include <QFileInfo>
#include <QCryptographicHash>
#include <QSettings>
#include <algorithm>
#include <cmath>
#include <QTimer>

Deck::Deck(AudioEngine* engine, int index, QObject *parent)
    : QObject(parent), engine_(engine), index_(index)
{
}

void Deck::load(const QUrl &url)
{
    ++loadGeneration_;
    jogTouched_ = false;
    if (engine_) engine_->setJogTouch(index_, false);
    pendingPlay_ = false;
    pendingPlayAttempts_ = 0;
    source_ = url;
    cuePositionMs_ = 0;
    hotCues_ = {{-1, -1, -1, -1}};
    if (url.isLocalFile()) {
        const QByteArray trackKey = QCryptographicHash::hash(
            QFileInfo(url.toLocalFile()).canonicalFilePath().toUtf8(),
            QCryptographicHash::Sha256).toHex();
        QSettings settings("ARECSON", "DJ STUDIO");
        settings.beginGroup("tracks/" + QString::fromLatin1(trackKey));
        cuePositionMs_ = settings.value("cue", 0).toLongLong();
        for (int slot = 0; slot < 4; ++slot)
            hotCues_[static_cast<std::size_t>(slot)] =
                settings.value(QString("hotCue%1").arg(slot), -1).toLongLong();
        settings.endGroup();
    }
    loopActive_ = false;
    manualLoopInSet_ = false;
    activeBeatLoopBeats_ = 0.0;
    loopStartMs_ = 0;
    loopEndMs_ = 0;
    if (engine_ && url.isLocalFile())
        engine_->load(index_, url.toLocalFile().toStdString());
    emit trackLoaded(url.isLocalFile() ? QFileInfo(url.toLocalFile()).fileName() : url.fileName());
    emit positionChanged(0);
    emit durationChanged(0);
    playing_ = false;
    jogWasPlaying_ = false;
    emit playbackChanged(false);
}
void Deck::play()
{
    if (!engine_) return;
    if (isLoaded()) {
        if (!engine_->start()) return;
        engine_->play(index_);
        playing_ = true;
        pendingPlay_ = false;
        emit playbackChanged(true);
        return;
    }
    // Loading/decoding runs on the audio worker. Queue PLAY briefly so a
    // quick click after selecting a track is not silently discarded.
    pendingPlay_ = true;
    pendingPlayAttempts_ = 0;
    tryPendingPlay(loadGeneration_);
}

void Deck::tryPendingPlay(int generation)
{
    if (!pendingPlay_ || generation != loadGeneration_ || !engine_) return;
    if (isLoaded()) {
        pendingPlay_ = false;
        if (!engine_->start()) return;
        engine_->play(index_);
        playing_ = true;
        emit playbackChanged(true);
        return;
    }
    if (++pendingPlayAttempts_ >= 250) {
        pendingPlay_ = false;
        emit playbackChanged(false);
        return;
    }
    QTimer::singleShot(40, this, [this, generation] { tryPendingPlay(generation); });
}
void Deck::pause()
{
    pendingPlay_ = false;
    ++loadGeneration_;
    if (engine_) engine_->pause(index_);
    playing_ = false;
    emit playbackChanged(false);
}
void Deck::stop()
{
    pendingPlay_ = false;
    ++loadGeneration_;
    if (engine_) engine_->stop(index_);
    playing_ = false;
    jogWasPlaying_ = false;
    emit playbackChanged(false);
}
void Deck::seek(qint64 positionMs)
{
    if (engine_) engine_->seekMs(index_, static_cast<double>(positionMs));
    emit positionChanged(positionMs);
}
void Deck::setGain(float gain)
{
    gain_ = gain;
    if (engine_) engine_->setDeckGain(index_, gain_);
}
void Deck::setCue()
{
    cuePositionMs_ = position();
    if (!source_.isLocalFile()) return;
    const QByteArray trackKey = QCryptographicHash::hash(
        QFileInfo(source_.toLocalFile()).canonicalFilePath().toUtf8(),
        QCryptographicHash::Sha256).toHex();
    QSettings settings("ARECSON", "DJ STUDIO");
    settings.setValue("tracks/" + QString::fromLatin1(trackKey) + "/cue", cuePositionMs_);
}
void Deck::returnToCue() { pause(); seek(cuePositionMs_); }
void Deck::setPitch(float percent)
{
    pitch_ = std::clamp(percent, -8.0f, 8.0f);
    if (engine_) engine_->setDeckPitch(index_, pitch_);
}
void Deck::setEq(float lowDb, float midDb, float highDb)
{
    if (engine_) engine_->setDeckEq(index_, lowDb, midDb, highDb);
}
void Deck::setFilter(float amount)
{
    if (engine_) engine_->setDeckFilter(index_, amount);
}
void Deck::setHotCue(int slot)
{
    if (slot < 0 || slot >= 4) return;
    const qint64 cue = position();
    hotCues_[static_cast<std::size_t>(slot)] = cue;
    if (!source_.isLocalFile()) return;
    const QByteArray trackKey = QCryptographicHash::hash(
        QFileInfo(source_.toLocalFile()).canonicalFilePath().toUtf8(),
        QCryptographicHash::Sha256).toHex();
    QSettings settings("ARECSON", "DJ STUDIO");
    settings.setValue("tracks/" + QString::fromLatin1(trackKey) +
                      QString("/hotCue%1").arg(slot), cue);
}
bool Deck::hasHotCue(int slot) const noexcept
{
    return slot >= 0 && slot < 4 &&
           hotCues_[static_cast<std::size_t>(slot)] >= 0;
}
void Deck::triggerHotCue(int slot)
{
    if (slot < 0 || slot >= 4) return;
    auto &cue = hotCues_[static_cast<std::size_t>(slot)];
    if (cue < 0) { setHotCue(slot); return; }
    seek(cue);
    play();
}
void Deck::setCueMonitor(bool enabled)
{
    if (engine_) engine_->setDeckCueMonitor(index_, enabled);
}

void Deck::toggleBeatLoop(double beats)
{
    if (beats <= 0.0) return;
    // Pressing the active size again disables it; choosing another size
    // replaces the current automatic loop instead of unexpectedly stopping it.
    if (loopActive_ && !manualLoopInSet_ &&
        qAbs(activeBeatLoopBeats_ - beats) < 0.001) {
        loopActive_ = false;
        activeBeatLoopBeats_ = 0.0;
        return;
    }
    if (!isLoaded() || duration() <= 0) return;
    const double tempo = bpm();
    const double beatMs = (tempo >= 60.0 && tempo <= 200.0) ? 60000.0 / tempo : 500.0;
    const qint64 currentPosition = position();
    // Quantize the loop entrance to the next beat on the analyzed track grid.
    loopStartMs_ = tempo >= 60.0 && tempo <= 200.0
        ? qRound64(std::ceil(currentPosition / beatMs) * beatMs)
        : currentPosition;
    const qint64 lengthMs = qMax<qint64>(80, qRound64(beats * beatMs));
    loopEndMs_ = qMin(duration(), loopStartMs_ + lengthMs);
    if (loopEndMs_ - loopStartMs_ < 100) return;
    loopActive_ = true;
    manualLoopInSet_ = false;
    activeBeatLoopBeats_ = beats;
}

void Deck::updateLoop()
{
    if (!loopActive_ || !playing_) return;
    if (position() >= loopEndMs_) seek(loopStartMs_);
}

void Deck::setLoopIn()
{
    if (!isLoaded()) return;
    loopStartMs_ = position();
    loopEndMs_ = 0;
    loopActive_ = false;
    manualLoopInSet_ = true;
    activeBeatLoopBeats_ = 0.0;
}

void Deck::setLoopOut()
{
    if (!isLoaded() || !manualLoopInSet_) return;
    const qint64 end = position();
    if (end > loopStartMs_ + 50) {
        loopEndMs_ = end;
        loopActive_ = true;
        manualLoopInSet_ = false;
        activeBeatLoopBeats_ = 0.0;
    }
}

void Deck::toggleLoop()
{
    if (loopActive_) loopActive_ = false;
    else if (loopEndMs_ > loopStartMs_ + 50) loopActive_ = true;
}

bool Deck::loopActive() const noexcept { return loopActive_; }

float Deck::bpm() const noexcept
{
    return engine_ ? engine_->detectedBpm(index_) : 0.0f;
}

float Deck::pitch() const noexcept { return pitch_; }

bool Deck::syncTo(const Deck& master)
{
    if (!isLoaded() || !master.isLoaded()) return false;
    const float ownBpm = bpm();
    const float masterBpm = master.bpm();
    if (ownBpm < 60.0f || ownBpm > 200.0f ||
        masterBpm < 60.0f || masterBpm > 200.0f) return false;

    const double ratio = static_cast<double>(masterBpm) / ownBpm;
    const double pitchPercent = (ratio - 1.0) * 100.0;
    if (pitchPercent < -8.0 || pitchPercent > 8.0) return false;

    // Match the nearest beat-grid phase as well as tempo. The grid is anchored
    // to the beginning of each file; tracks with an intro offset may need a
    // manual nudge after SYNC.
    const double ownBeatMs = 60000.0 / ownBpm;
    const double masterBeatMs = 60000.0 / masterBpm;
    const double masterPhase = std::fmod(
        std::max(0.0, static_cast<double>(master.position())), masterBeatMs);
    const double ownBase = std::floor(
        std::max(0.0, static_cast<double>(position())) / ownBeatMs) * ownBeatMs;
    const qint64 alignedPosition = static_cast<qint64>(std::clamp(
        ownBase + masterPhase * (ownBeatMs / masterBeatMs),
        0.0, std::max(0.0, static_cast<double>(duration() - 1))));

    setPitch(static_cast<float>(pitchPercent));
    seek(alignedPosition);
    return true;
}

void Deck::setJogTouch(bool touched)
{
    if (!engine_ || touched == jogTouched_) return;
    jogTouched_ = touched;
    // Keep the stream running: the audio callback freezes the platter cursor
    // at zero jog rate and follows signed jog motion while touch is active.
    engine_->setJogTouch(index_, touched);
    if (!touched) engine_->setJogRate(index_, 0.0f);
}
void Deck::setJogRate(float rate)
{
    if (engine_ && jogTouched_)
        engine_->setJogRate(index_, std::clamp(rate, -8.0f, 8.0f));
}
void Deck::jogStep(int encoderDelta)
{
    if (engine_ && jogTouched_) engine_->jogStep(index_, encoderDelta);
}
qint64 Deck::position() const
{
    return engine_ ? static_cast<qint64>(engine_->positionMs(index_)) : 0;
}
qint64 Deck::duration() const
{
    return engine_ ? static_cast<qint64>(engine_->durationMs(index_)) : 0;
}
bool Deck::isLoaded() const { return engine_ && engine_->loaded(index_); }
