#pragma once

#include <atomic>
#include <cstddef>
#include <array>
#include <memory>

class AudioMixerCore final
{
public:
    struct DeckControls {
        float gain = 1.0f;
        float lowDb = 0.0f;
        float midDb = 0.0f;
        float highDb = 0.0f;
        float filter = 0.0f; // -1 = low-pass, 0 = neutral, +1 = high-pass
        float echo = 0.0f;  // Legacy FX4 echo amount
        int fxType = 0;      // 0 off, 1 echo, 2 reverb, 3 flanger, 4 phaser, 5 quarter-beat roll
        float fxWet = 0.0f;
        float fxParameter = 0.5f;
        float rollQuarterBeatFrames = 6000.0f;
        bool enabled = true;
    };

    explicit AudioMixerCore(double sampleRate = 48000.0);

    void setSampleRate(double sampleRate);
    void setDeckControls(int deck, const DeckControls &controls);
    void setDeckRollQuarterBeatFrames(int deck, float frames) noexcept;
    void setMasterGain(float gain);
    void setCrossfader(float position); // 0 = A, 0.5 = centre, 1 = B
    void setCueMix(float position);
    void setCueGain(float gain);

    // Audio-thread entry point. Buffers are interleaved stereo float PCM.
    // The function performs no allocation, logging, file I/O, or locking.
    void process(const float *deckA, const float *deckB, float *output,
                 std::size_t frames, float *cueOutput = nullptr,
                 bool cueDeckA = false, bool cueDeckB = false) noexcept;

private:
    struct AtomicControls {
        std::atomic<float> gain{1.0f};
        std::atomic<float> lowDb{0.0f};
        std::atomic<float> midDb{0.0f};
        std::atomic<float> highDb{0.0f};
        std::atomic<float> filter{0.0f};
        std::atomic<float> echo{0.0f};
        std::atomic<int> fxType{0};
        std::atomic<float> fxWet{0.0f};
        std::atomic<float> fxParameter{0.5f};
        std::atomic<float> rollQuarterBeatFrames{6000.0f};
        std::atomic<bool> enabled{true};
    };
    struct Biquad {
        double b0=1.0, b1=0.0, b2=0.0, a1=0.0, a2=0.0;
        double z1=0.0, z2=0.0;
        float run(float input) noexcept;
        void reset() noexcept { z1 = z2 = 0.0; }
    };
    struct DeckDsp {
        std::array<Biquad, 2> low, mid, high, lowPass, highPass;
        std::array<float, 2> lastLowDb{{999.0f, 999.0f}};
        std::array<float, 2> lastMidDb{{999.0f, 999.0f}};
        std::array<float, 2> lastHighDb{{999.0f, 999.0f}};
        std::array<float, 2> lastFilter{{999.0f, 999.0f}};
        static constexpr std::size_t EchoDelayFrames = 96000; // up to 2 s at 48 kHz (one beat at 30 BPM)
        std::array<std::array<float, EchoDelayFrames>, 2> echoDelay{};
        std::array<std::size_t, 2> echoIndex{{0, 0}};
        std::array<std::array<float, 4>, 2> phaserState{};
        std::array<double, 2> fxPhase{{0.0, 0.0}};
        std::array<float, 2> smoothedRollDelay{{6000.0f, 6000.0f}};
    };

    static float clamp(float value, float low, float high) noexcept;
    static void makePeaking(Biquad &filter, double sampleRate, double frequency,
                            double gainDb, double q) noexcept;
    static void makeLowShelf(Biquad &filter, double sampleRate, double frequency,
                             double gainDb) noexcept;
    static void makeHighShelf(Biquad &filter, double sampleRate, double frequency,
                              double gainDb) noexcept;
    static void makeLowPass(Biquad &filter, double sampleRate, double frequency,
                            double q) noexcept;
    static void makeHighPass(Biquad &filter, double sampleRate, double frequency,
                             double q) noexcept;
    float processDeckSample(float sample, DeckDsp &dsp, std::size_t channel,
                            const DeckControls &controls) noexcept;
    DeckControls readControls(const AtomicControls &controls) const noexcept;

    double sampleRate_;
    AtomicControls controls_[2];
    std::atomic<float> masterGain_{0.85f};
    std::atomic<float> crossfader_{0.5f};
    std::atomic<float> cueMix_{0.0f};
    std::atomic<float> cueGain_{1.0f};
    // The delay buffers are large (~1.5 MiB). Keep them off the caller's stack
    // so constructing MainWindow is safe on the 1 MiB default Windows stack.
    std::unique_ptr<DeckDsp[]> dsp_;
};
