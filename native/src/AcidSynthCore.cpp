#include "AcidSynthCore.h"
#include <algorithm>
#include <cmath>

namespace {
constexpr double kPi = 3.14159265358979323846;
constexpr float kTwoPi = 6.28318530718f;
}

AcidSynthCore::AcidSynthCore(double sampleRate) noexcept
    : sampleRate_(std::max(8000.0, sampleRate)) {}

void AcidSynthCore::setStep(int index, bool enabled, int note, int length) noexcept
{
    if (index < 0 || index >= 16) return;
    auto &step = steps_[static_cast<std::size_t>(index)];
    step.note.store(std::clamp(note, 24, 84), std::memory_order_relaxed);
    step.length.store(std::clamp(length, 1, 4), std::memory_order_relaxed);
    step.enabled.store(enabled, std::memory_order_release);
}
void AcidSynthCore::setRunning(bool running) noexcept { running_.store(running, std::memory_order_release); }
void AcidSynthCore::setTempo(float bpm) noexcept
{
    if (std::isfinite(bpm)) bpm_.store(std::clamp(bpm, 30.0f, 300.0f), std::memory_order_relaxed);
}
void AcidSynthCore::setWaveform(int waveform) noexcept { waveform_.store(std::clamp(waveform, 0, 1), std::memory_order_relaxed); }
void AcidSynthCore::setParameters(float cutoff, float resonance, float envMod, float decay,
                                  float drive, float volume) noexcept
{
    cutoff_.store(std::clamp(cutoff, 0.0f, 1.0f), std::memory_order_relaxed);
    resonance_.store(std::clamp(resonance, 0.0f, 1.0f), std::memory_order_relaxed);
    envMod_.store(std::clamp(envMod, 0.0f, 1.0f), std::memory_order_relaxed);
    decay_.store(std::clamp(decay, 0.03f, 1.0f), std::memory_order_relaxed);
    drive_.store(std::clamp(drive, 0.0f, 1.0f), std::memory_order_relaxed);
    volume_.store(std::clamp(volume, 0.0f, 1.0f), std::memory_order_relaxed);
}

void AcidSynthCore::render(float *stereo, std::size_t frames) noexcept
{
    if (!stereo || !running_.load(std::memory_order_acquire)) return;
    const float bpm = bpm_.load(std::memory_order_relaxed);
    const double stepFrames = sampleRate_ * 60.0 / std::max(30.0f, bpm) / 4.0;
    const float cutoff = cutoff_.load(std::memory_order_relaxed);
    const float resonance = resonance_.load(std::memory_order_relaxed);
    const float envMod = envMod_.load(std::memory_order_relaxed);
    const float decay = decay_.load(std::memory_order_relaxed);
    const float drive = 1.0f + drive_.load(std::memory_order_relaxed) * 11.0f;
    const float volume = volume_.load(std::memory_order_relaxed);
    const int waveform = waveform_.load(std::memory_order_relaxed);
    const float release = std::exp(-1.0f / (static_cast<float>(sampleRate_) * (0.025f + decay * 0.32f)));
    for (std::size_t i = 0; i < frames; ++i) {
        const int stepIndex = static_cast<int>(std::fmod(std::floor(stepClock_ / stepFrames), 16.0));
        const double stepPosition = std::fmod(stepClock_, stepFrames);
        if (stepIndex != currentStep_) {
            const int previous = (stepIndex + 15) % 16;
            const bool slide = steps_[static_cast<std::size_t>(previous)].enabled.load(std::memory_order_relaxed) &&
                steps_[static_cast<std::size_t>(previous)].length.load(std::memory_order_relaxed) > 1;
            const auto &step = steps_[static_cast<std::size_t>(stepIndex)];
            if (step.enabled.load(std::memory_order_acquire)) {
                const int midi = step.note.load(std::memory_order_relaxed);
                targetFrequency_ = 440.0f * std::pow(2.0f, (static_cast<float>(midi) - 69.0f) / 12.0f);
                if (slide) slideRemaining_ = static_cast<float>(stepFrames * 0.82);
                else { frequency_ = targetFrequency_; slideRemaining_ = 0.0f; }
                envelope_ = 1.0f;
            }
            currentStep_ = stepIndex;
        }
        const auto &step = steps_[static_cast<std::size_t>(stepIndex)];
        const bool gate = step.enabled.load(std::memory_order_relaxed) &&
            stepPosition < stepFrames * step.length.load(std::memory_order_relaxed);
        if (gate) envelope_ = std::max(envelope_, 0.0001f) * release;
        else envelope_ *= release;
        if (slideRemaining_ > 0.0f) {
            frequency_ += (targetFrequency_ - frequency_) / slideRemaining_;
            slideRemaining_ -= 1.0f;
        }
        phase_ += static_cast<double>(frequency_) / sampleRate_;
        phase_ -= std::floor(phase_);
        const float oscillator = waveform == 0
            ? static_cast<float>(2.0 * phase_ - 1.0)
            : (phase_ < 0.5 ? 0.92f : -0.92f);
        const float envCutoff = std::clamp(cutoff * 9000.0f + envelope_ * envMod * 7000.0f, 90.0f, 14500.0f);
        const float coefficient = 1.0f - std::exp(-kTwoPi * envCutoff / static_cast<float>(sampleRate_));
        const float driven = std::tanh((oscillator - filter4_ * resonance * 3.7f) * drive);
        filter1_ += coefficient * (driven - filter1_);
        filter2_ += coefficient * (filter1_ - filter2_);
        filter3_ += coefficient * (filter2_ - filter3_);
        filter4_ += coefficient * (filter3_ - filter4_);
        const float sample = std::clamp(filter4_ * envelope_ * volume * 0.72f, -0.95f, 0.95f);
        stereo[i * 2] += sample;
        stereo[i * 2 + 1] += sample;
        stepClock_ += 1.0;
    }
}
