#pragma once
#include <array>
#include <atomic>
#include <cstddef>

class AcidSynthCore final
{
public:
    explicit AcidSynthCore(double sampleRate = 48000.0) noexcept;
    void setStep(int index, bool enabled, int note, int length) noexcept;
    void setRunning(bool running) noexcept;
    void setTempo(float bpm) noexcept;
    void setWaveform(int waveform) noexcept;
    void setParameters(float cutoff, float resonance, float envMod, float decay, float drive, float volume) noexcept;
    void render(float *stereo, std::size_t frames) noexcept;

private:
    struct Step {
        std::atomic<int> note{48};
        std::atomic<int> length{1};
        std::atomic<bool> enabled{false};
    };
    double sampleRate_;
    std::array<Step, 16> steps_{};
    std::atomic<bool> running_{false};
    std::atomic<float> bpm_{120.0f};
    std::atomic<int> waveform_{0};
    std::atomic<float> cutoff_{0.55f}, resonance_{0.62f}, envMod_{0.55f};
    std::atomic<float> decay_{0.35f}, drive_{0.45f}, volume_{0.55f};
    double stepClock_ = 0.0;
    double phase_ = 0.0;
    float frequency_ = 110.0f;
    float targetFrequency_ = 110.0f;
    float slideRemaining_ = 0.0f;
    float envelope_ = 0.0f;
    float filter1_ = 0.0f, filter2_ = 0.0f, filter3_ = 0.0f, filter4_ = 0.0f;
    int currentStep_ = -1;
};
