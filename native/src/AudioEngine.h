#pragma once

#include "AudioMixerCore.h"
#include "AcidSynthCore.h"
#include <miniaudio.h>
#include <array>
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <fstream>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

struct TrackBpmAnalysis { float bpm = 0.0f; float beatOffsetMs = 0.0f; };

class AudioEngine final
{
public:
    // Shared offline file analyzer for deck loading and whole-library analysis.
    static TrackBpmAnalysis analyzeTrackBpmFile(const std::string& path, const std::atomic<bool>* cancel = nullptr) noexcept;
    struct OutputDevice { ma_device_id id{}; std::string name; bool isDefault = false; ma_uint32 maxChannels = 0; };
    struct InputDevice { ma_device_id id{}; std::string name; bool isDefault = false; };
    AudioEngine();
    ~AudioEngine();
    AudioEngine(const AudioEngine&) = delete;
    AudioEngine& operator=(const AudioEngine&) = delete;

    bool start();
    bool start(int outputDeviceIndex);
    bool microphoneAvailable() const noexcept;
    float microphonePeak() const noexcept;
    std::vector<InputDevice> inputDevices() const;
    bool startMicrophone(int inputDeviceIndex = -1);
    void setMicrophoneEnabled(bool enabled) noexcept;
    void setMicrophoneGain(float gain) noexcept;
    void setMicrophoneEcho(float amount) noexcept;
    void setMicrophoneReverb(float amount) noexcept;
    void setMicrophoneEffect(int effect) noexcept;
    void setMicrophoneFilter(int mode) noexcept;
    void setMicrophoneChannel(int channelMode) noexcept;
    void setRollSubdivision(int subdivisionIndex) noexcept;
    void setAcidStep(int index, bool enabled, int note, int length) noexcept;
    void setAcidRunning(bool running) noexcept;
    void setAcidTempo(float bpm) noexcept;
    void setAcidWaveform(int waveform) noexcept;
    void setAcidParameters(float cutoff, float resonance, float envMod, float decay, float drive, float volume) noexcept;
    float activeDeckBpm() const noexcept;
    int activeDeckIndex() const noexcept;
    std::vector<OutputDevice> outputDevices() const;
    bool hasIndependentCueOutput() const noexcept;
    bool startRecording(const std::string& path);
    void stopRecording() noexcept;
    bool isRecording() const noexcept;
    bool recordingFailed() const noexcept;
    std::uint64_t recordingDroppedFrames() const noexcept;
    bool recordingLimitReached() const noexcept;
    void load(int deck, const std::string& path);
    void play(int deck);
    void pause(int deck);
    void stop(int deck);
    void seekMs(int deck, double milliseconds);
    double positionMs(int deck) const;
    double durationMs(int deck) const;
    bool loaded(int deck) const;
    bool loadSample(int slot, const std::string &path);
    bool sampleLoaded(int slot) const noexcept;
    void triggerSample(int slot) noexcept;
    float deckPeak(int deck) const noexcept;
    float deckChannelPeak(int deck, int channel) const noexcept;
    float masterPeak() const noexcept;
    float frequencyLevel(int deck, int band) const noexcept;
    float masterFrequencyLevel(int band) const noexcept;
    float detectedBpm(int deck) const noexcept;
    float detectedBeatOffsetMs(int deck) const noexcept;

    void setDeckGain(int deck, float gain);
    void setDeckEq(int deck, float low, float mid, float high);
    void setDeckFilter(int deck, float filter);
    void setDeckEcho(int deck, float amount);
    void setDeckFx(int deck, int effect, float wet, float parameter = 0.5f);
    void setDeckPitch(int deck, float percent);
    void setJogTouch(int deck, bool touched);
    void setJogRate(int deck, float rate);
    void setJogBend(int deck, float bend);
    void jogStep(int deck, int encoderDelta);
    void setMasterGain(float gain);
    void setCrossfader(float value);
    void setDeckCueMonitor(int deck, bool enabled);
    void setCueMix(float position);
    void setCueGain(float gain);

private:
    // Keep about 10.9 seconds of stereo audio history at 48 kHz so the
    // platter can be moved backwards for longer scratch gestures before
    // reaching the oldest buffered sample.
    static constexpr std::size_t RingFrames = 524288;
    struct Stream {
        std::vector<float> ring = std::vector<float>(RingFrames * 2, 0.0f);
        std::atomic<std::uint64_t> readFrame{0};
        std::atomic<std::uint64_t> writeFrame{0};
        std::atomic<bool> playing{false};
        std::atomic<bool> paused{true};
        std::atomic<float> pitchRatio{1.0f};
        std::atomic<float> jogRate{0.0f};
        std::atomic<float> jogBend{1.0f};
        std::atomic<std::int64_t> jogDeltaFrames{0};
        std::atomic<bool> jogTouched{false};
        std::atomic<double> readPhase{0.0};
        std::atomic<bool> isLoaded{false};
        std::atomic<double> position{0.0};
        std::atomic<double> positionBaseMs{0.0};
        std::atomic<double> duration{0.0};
        std::mutex commandMutex;
        std::condition_variable wake;
        std::string requestedPath;
        bool loadRequested = false;
        bool seekRequested = false;
        double requestedSeekMs = 0.0;
        std::thread worker;
        ma_decoder decoder{};
        bool decoderReady = false;
    };

    static void deviceCallback(ma_device* device, void* output, const void* input, ma_uint32 frames);
    static void microphoneCallback(ma_device* device, void* output, const void* input, ma_uint32 frames);
    void render(float* output, ma_uint32 frames) noexcept;
    void workerLoop(int index);
    void closeDecoder(Stream& stream) noexcept;
    void recordingLoop();
    void writeRecordingHeader(std::ofstream& file, std::uint32_t dataBytes);
    std::size_t readFrames(Stream& stream, float* destination, std::size_t frames) noexcept;

    ma_context context_{};
    bool contextReady_ = false;
    std::vector<OutputDevice> outputDevices_;
    std::vector<InputDevice> inputDevices_;
    int selectedMicrophoneIndex_ = -1;
    ma_device device_{};
    bool deviceReady_ = false;
    ma_device microphoneDevice_{};
    bool microphoneReady_ = false;
    static constexpr std::size_t MicrophoneRingFrames = 96000;
    std::array<float, MicrophoneRingFrames> microphoneRing_{};
    std::atomic<std::uint64_t> microphoneWrite_{0};
    std::atomic<std::uint64_t> microphoneRead_{0};
    std::atomic<bool> microphoneEnabled_{false};
    std::atomic<float> microphoneGain_{0.8f};
    std::atomic<float> microphoneEcho_{0.0f};
    std::atomic<float> microphoneReverb_{0.0f};
    std::atomic<float> microphonePeak_{0.0f};
    std::atomic<int> microphoneEffect_{0};
    std::atomic<int> microphoneFilterMode_{0};
    std::atomic<int> microphoneChannelMode_{2};
    std::atomic<int> rollSubdivisionIndex_{1};
    float microphoneFilterModeSmoothed_ = 0.0f;
    float microphoneVoiceHpIn_ = 0.0f;
    float microphoneVoiceHpOut_ = 0.0f;
    float microphoneVoiceBandLp_ = 0.0f;
    float microphoneVoiceLowLp_ = 0.0f;
    float microphoneLowpassState_ = 0.0f;
    float microphoneHighpassInput_ = 0.0f;
    float microphoneHighpassOutput_ = 0.0f;
    float microphoneLfoPhase_ = 0.0f;
    std::array<float, 24000> microphoneDelay_{};
    std::array<float, 12000> microphoneReverbDelay_{};
    std::size_t microphoneReverbPosition_ = 0;
    std::size_t microphoneDelayPosition_ = 0;
    std::array<Stream, 2> streams_;
    struct SampleVoice {
        std::atomic<const std::vector<float>*> pcm{nullptr};
        std::atomic<std::size_t> position{0};
        std::atomic<bool> playing{false};
    };
    std::array<SampleVoice, 8> sampleVoices_;
    std::mutex sampleStorageMutex_;
    std::vector<std::unique_ptr<std::vector<float>>> sampleStorage_;
    AudioMixerCore mixer_{48000.0};
    AcidSynthCore acidSynth_{48000.0};
    std::atomic<int> activeDeck_{0};
    AudioMixerCore::DeckControls deckControls_[2];
    std::array<std::atomic<bool>, 2> cueMonitor_{{false, false}};
    std::array<std::atomic<float>, 2> deckPeak_{{0.0f, 0.0f}};
    std::array<std::array<std::atomic<float>, 2>, 2> deckChannelPeak_{};
    std::atomic<float> masterPeak_{0.0f};
    std::array<std::array<std::atomic<float>, 8>, 2> frequencyBands_{};
    std::array<std::atomic<float>, 8> masterFrequencyBands_{};
    std::array<std::atomic<float>, 2> detectedBpm_{{0.0f, 0.0f}};
    std::array<std::atomic<float>, 2> detectedBeatOffsetMs_{{-1.0f, -1.0f}};
    std::array<std::atomic<bool>, 2> bpmCancel_{{false, false}};
    std::array<std::thread, 2> bpmWorkers_;
    std::atomic<bool> shuttingDown_{false};
    static constexpr std::size_t RecordingRingFrames = 262144;
    std::vector<float> recordingRing_ = std::vector<float>(RecordingRingFrames * 2, 0.0f);
    std::atomic<std::uint64_t> recordingWrite_{0};
    std::atomic<std::uint64_t> recordingRead_{0};
    std::atomic<bool> recordingRequested_{false};
    std::atomic<bool> recordingStarting_{false};
    std::atomic<bool> recordingActive_{false};
    std::atomic<bool> recordingFailed_{false};
    std::atomic<bool> recordingAccepting_{false};
    std::atomic<bool> recordingStopRequested_{false};
    std::atomic<std::uint64_t> recordingDroppedFrames_{0};
    std::atomic<bool> recordingLimitReached_{false};
    // Prevent WAV finalization while the real-time callback is publishing its last block.
    std::atomic<std::uint32_t> recordingCallbacksInFlight_{0};
    std::mutex recordingMutex_;
    std::condition_variable recordingWake_;
    std::string recordingPath_;
    std::thread recordingWorker_;
};
