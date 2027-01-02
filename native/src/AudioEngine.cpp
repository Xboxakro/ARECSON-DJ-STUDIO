#include "AudioEngine.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <complex>
#include <cstring>
#include <fstream>
#include <limits>
#include <cstdlib>
#include <cstring>

static TrackBpmAnalysis estimateTrackBpm(const std::string& path, const std::atomic<bool>* cancel) noexcept
{
    ma_decoder decoder{};
    const auto config = ma_decoder_config_init(ma_format_f32, 2, 48000);
    if (ma_decoder_init_file(path.c_str(), &config, &decoder) != MA_SUCCESS)
        return {};

    // Analyze up to 90 seconds off the audio callback. A 10 ms RMS envelope
    // keeps the transient detector inexpensive even for long tracks.
    std::array<float, 4096 * 2> pcm{};
    std::vector<float> envelope;
    envelope.reserve(9000);
    float previousRms = 0.0f;
    std::size_t blockFrames = 0;
    double blockEnergy = 0.0;
    ma_uint64 totalFrames = 0;
    while (totalFrames < 48000ull * 90ull && !(cancel && cancel->load(std::memory_order_acquire))) {
        ma_uint64 got = 0;
        const ma_uint64 request = std::min<ma_uint64>(4096, 48000ull * 90ull - totalFrames);
        const auto result = ma_decoder_read_pcm_frames(&decoder, pcm.data(), request, &got);
        if (got == 0 || result != MA_SUCCESS) break;
        totalFrames += got;
        for (ma_uint64 i = 0; i < got; ++i) {
            const float mono = 0.5f * (pcm[static_cast<std::size_t>(i) * 2] +
                                       pcm[static_cast<std::size_t>(i) * 2 + 1]);
            blockEnergy += static_cast<double>(mono) * mono;
            if (++blockFrames == 480) {
                const float rms = static_cast<float>(std::sqrt(blockEnergy / 480.0));
                envelope.push_back(std::max(0.0f, rms - previousRms * 0.92f));
                previousRms = rms;
                blockFrames = 0;
                blockEnergy = 0.0;
            }
        }
    }
    ma_decoder_uninit(&decoder);
    if ((cancel && cancel->load(std::memory_order_acquire)) || envelope.size() < 500)
        return {};

    float maximum = 0.0f;
    for (float v : envelope) maximum = std::max(maximum, v);
    if (maximum < 0.0005f) return {};
    for (float& v : envelope) v /= maximum;

    double bestScore = 0.0;
    int bestLag = 0;
    // 10 ms envelope: 33..86 frames covers roughly 180..70 BPM.
    for (int lag = 33; lag <= 86; ++lag) {
        double score = 0.0, leftEnergy = 0.0, rightEnergy = 0.0;
        for (std::size_t i = static_cast<std::size_t>(lag); i < envelope.size(); ++i) {
            const double a = envelope[i], b = envelope[i - static_cast<std::size_t>(lag)];
            score += a * b;
            leftEnergy += a * a;
            rightEnergy += b * b;
        }
        const double normalized = score / std::sqrt(std::max(1.0e-12, leftEnergy * rightEnergy));
        if (normalized > bestScore) { bestScore = normalized; bestLag = lag; }
    }
    if (bestLag == 0 || bestScore < 0.12) return {};
    std::vector<double> phaseEnergy(static_cast<std::size_t>(bestLag), 0.0);
    for (std::size_t i = 0; i < envelope.size(); ++i)
        phaseEnergy[i % static_cast<std::size_t>(bestLag)] += envelope[i];
    const auto phaseIt = std::max_element(phaseEnergy.begin(), phaseEnergy.end());
    const double phaseMs = static_cast<double>(std::distance(phaseEnergy.begin(), phaseIt)) * 10.0;
    return {6000.0f / static_cast<float>(bestLag), static_cast<float>(phaseMs)};
}

TrackBpmAnalysis AudioEngine::analyzeTrackBpmFile(const std::string& path, const std::atomic<bool>* cancel) noexcept
{
    return estimateTrackBpm(path, cancel);
}

AudioEngine::AudioEngine()
{
    // CI can request a deterministic silent backend. In normal desktop use,
    // enumerate real devices first and fall back to miniaudio's null backend
    // only when the host exposes no playback device or its backend cannot start.
    const char* headlessValue = std::getenv("ARECSON_HEADLESS_AUDIO");
    const bool forceSilent = headlessValue && std::strcmp(headlessValue, "1") == 0;
    ma_backend silentBackend = ma_backend_null;
    const ma_backend* requestedBackends = forceSilent ? &silentBackend : nullptr;
    const ma_uint32 requestedBackendCount = forceSilent ? 1u : 0u;
    if (ma_context_init(requestedBackends, requestedBackendCount, nullptr, &context_) == MA_SUCCESS) {
        contextReady_ = true;
        ma_device_info* playbackInfos = nullptr;
        ma_uint32 playbackCount = 0;
        ma_device_info* captureInfos = nullptr;
        ma_uint32 captureCount = 0;
        if (ma_context_get_devices(&context_, &playbackInfos, &playbackCount,
                                   &captureInfos, &captureCount) == MA_SUCCESS) {
            outputDevices_.reserve(playbackCount);
            for (ma_uint32 i = 0; i < playbackCount; ++i) {
                OutputDevice item;
                item.id = playbackInfos[i].id;
                item.name = playbackInfos[i].name;
                item.isDefault = playbackInfos[i].isDefault != MA_FALSE;
                outputDevices_.push_back(std::move(item));
            }
            inputDevices_.reserve(captureCount);
            for (ma_uint32 i = 0; i < captureCount; ++i) {
                InputDevice item;
                item.id = captureInfos[i].id;
                item.name = captureInfos[i].name;
                item.isDefault = captureInfos[i].isDefault != MA_FALSE;
                inputDevices_.push_back(std::move(item));
            }
        }
        if (!forceSilent && outputDevices_.empty()) {
            ma_context_uninit(&context_);
            contextReady_ = false;
            outputDevices_.clear();
            inputDevices_.clear();
            if (ma_context_init(&silentBackend, 1, nullptr, &context_) == MA_SUCCESS)
                contextReady_ = true;
        }
    } else if (!forceSilent) {
        // A missing/failed OS audio service must not prevent the DJ interface
        // from opening. The null backend supplies silent playback instead.
        if (ma_context_init(&silentBackend, 1, nullptr, &context_) == MA_SUCCESS)
            contextReady_ = true;
    }
    streams_[0].worker = std::thread(&AudioEngine::workerLoop, this, 0);
    streams_[1].worker = std::thread(&AudioEngine::workerLoop, this, 1);
    recordingWorker_ = std::thread(&AudioEngine::recordingLoop, this);
}

AudioEngine::~AudioEngine()
{
    shuttingDown_.store(true, std::memory_order_release);
    if (microphoneReady_) { ma_device_uninit(&microphoneDevice_); microphoneReady_ = false; }
    if (deviceReady_) {
        ma_device_uninit(&device_);
        deviceReady_ = false;
    }
    for (auto& stream : streams_) stream.wake.notify_all();
    for (auto& cancel : bpmCancel_) cancel.store(true, std::memory_order_release);
    recordingAccepting_.store(false, std::memory_order_seq_cst);
    recordingStopRequested_.store(true, std::memory_order_release);
    recordingWake_.notify_all();
    for (auto& stream : streams_) if (stream.worker.joinable()) stream.worker.join();
    for (auto& worker : bpmWorkers_) if (worker.joinable()) worker.join();
    if (recordingWorker_.joinable()) recordingWorker_.join();
    if (contextReady_) {
        ma_context_uninit(&context_);
        contextReady_ = false;
    }
}


bool AudioEngine::startRecording(const std::string& path)
{
    if (path.empty() || recordingActive_.load(std::memory_order_acquire) ||
        recordingStarting_.load(std::memory_order_acquire) ||
        recordingRequested_.load(std::memory_order_acquire)) return false;
    {
        std::lock_guard<std::mutex> lock(recordingMutex_);
        // Recheck while holding the same mutex used to publish the pending path.
        // This closes the race where two callers both pass the initial atomic
        // checks before either one marks the recording as starting.
        if (recordingActive_.load(std::memory_order_acquire) ||
            recordingStarting_.load(std::memory_order_acquire) ||
            recordingRequested_.load(std::memory_order_acquire)) return false;
        recordingPath_ = path;
        recordingRead_.store(0, std::memory_order_relaxed);
        recordingWrite_.store(0, std::memory_order_relaxed);
        recordingDroppedFrames_.store(0, std::memory_order_relaxed);
        recordingLimitReached_.store(false, std::memory_order_relaxed);
        recordingStopRequested_.store(false, std::memory_order_release);
        recordingAccepting_.store(false, std::memory_order_seq_cst);
        recordingFailed_.store(false, std::memory_order_release);
        recordingStarting_.store(true, std::memory_order_release);
        recordingRequested_.store(true, std::memory_order_release);
    }
    recordingWake_.notify_one();
    return true;
}

void AudioEngine::stopRecording() noexcept
{
    if (recordingActive_.load(std::memory_order_acquire) ||
        recordingStarting_.load(std::memory_order_acquire) ||
        recordingRequested_.load(std::memory_order_acquire)) {
        recordingAccepting_.store(false, std::memory_order_seq_cst);
        recordingStopRequested_.store(true, std::memory_order_release);
        recordingWake_.notify_one();
    }
}

bool AudioEngine::isRecording() const noexcept
{
    return recordingActive_.load(std::memory_order_acquire) ||
           recordingStarting_.load(std::memory_order_acquire) ||
           recordingRequested_.load(std::memory_order_acquire);
}

bool AudioEngine::recordingFailed() const noexcept
{
    return recordingFailed_.load(std::memory_order_acquire);
}

std::uint64_t AudioEngine::recordingDroppedFrames() const noexcept
{
    return recordingDroppedFrames_.load(std::memory_order_relaxed);
}

bool AudioEngine::recordingLimitReached() const noexcept
{
    return recordingLimitReached_.load(std::memory_order_acquire);
}

static void writeLe16(std::ofstream& f, std::uint16_t v)
{
    const char b[2] = {static_cast<char>(v & 0xff), static_cast<char>((v >> 8) & 0xff)};
    f.write(b, 2);
}
static void writeLe32(std::ofstream& f, std::uint32_t v)
{
    const char b[4] = {static_cast<char>(v & 0xff), static_cast<char>((v >> 8) & 0xff),
                       static_cast<char>((v >> 16) & 0xff), static_cast<char>((v >> 24) & 0xff)};
    f.write(b, 4);
}

void AudioEngine::writeRecordingHeader(std::ofstream& file, std::uint32_t dataBytes)
{
    file.seekp(0);
    file.write("RIFF", 4); writeLe32(file, 36u + dataBytes);
    file.write("WAVEfmt ", 8); writeLe32(file, 16);
    writeLe16(file, 1); writeLe16(file, 2);
    writeLe32(file, 48000); writeLe32(file, 48000u * 2u * 2u);
    writeLe16(file, 4); writeLe16(file, 16);
    file.write("data", 4); writeLe32(file, dataBytes);
}

void AudioEngine::recordingLoop()
{
    std::ofstream file;
    std::string activePath;
    std::array<float, 4096 * 2> samples{};
    std::uint32_t dataBytes = 0;
    bool fileOpen = false;
    for (;;) {
        if (recordingRequested_.exchange(false, std::memory_order_acq_rel)) {
            {
                std::lock_guard<std::mutex> lock(recordingMutex_);
                activePath = recordingPath_;
            }
            if (file.is_open()) file.close();
            file.clear();
            file.open(activePath, std::ios::binary | std::ios::out | std::ios::trunc);
            dataBytes = 0;
            if (file) {
                writeRecordingHeader(file, 0);
                fileOpen = static_cast<bool>(file);
            } else {
                fileOpen = false;
            }
            recordingActive_.store(fileOpen, std::memory_order_release);
            recordingStarting_.store(false, std::memory_order_release);
            recordingAccepting_.store(fileOpen && !recordingStopRequested_.load(std::memory_order_acquire), std::memory_order_release);
            if (!fileOpen) {
                recordingFailed_.store(true, std::memory_order_release);
                recordingStopRequested_.store(false, std::memory_order_release);
                activePath.clear();
                file.close();
                file.clear();
            }
        }

        const auto read = recordingRead_.load(std::memory_order_relaxed);
        const auto write = recordingWrite_.load(std::memory_order_acquire);
        const auto available = static_cast<std::size_t>(write - read);
        // Classic RIFF/WAV uses 32-bit chunk sizes. Stop cleanly before either
        // RIFF or data size can overflow (about 6 h 12 min at 48 kHz stereo/16-bit).
        constexpr std::uint32_t maxDataBytes = (std::numeric_limits<std::uint32_t>::max() - 36u) & ~3u;
        if (fileOpen && dataBytes >= maxDataBytes) {
            recordingAccepting_.store(false, std::memory_order_seq_cst);
            recordingStopRequested_.store(true, std::memory_order_release);
            recordingLimitReached_.store(true, std::memory_order_release);
            recordingRead_.store(write, std::memory_order_release);
        } else if (fileOpen && available > 0) {
            const auto remainingFrames = static_cast<std::size_t>((maxDataBytes - dataBytes) / 4u);
            const auto count = std::min({available, samples.size() / 2, remainingFrames});
            for (std::size_t i = 0; i < count * 2; ++i)
                samples[i] = recordingRing_[static_cast<std::size_t>((read * 2 + i) % (RecordingRingFrames * 2))];
            for (std::size_t i = 0; i < count * 2; ++i) {
                const float v = std::clamp(samples[i], -1.0f, 1.0f);
                const auto pcm = static_cast<std::int16_t>(v < 0.0f ? v * 32768.0f : v * 32767.0f);
                writeLe16(file, static_cast<std::uint16_t>(pcm));
            }
            dataBytes += static_cast<std::uint32_t>(count * 4);
            recordingRead_.store(read + count, std::memory_order_release);
            if (dataBytes >= maxDataBytes) {
                recordingAccepting_.store(false, std::memory_order_seq_cst);
                recordingStopRequested_.store(true, std::memory_order_release);
                recordingLimitReached_.store(true, std::memory_order_release);
            }
            if (!file) {
                recordingFailed_.store(true, std::memory_order_release);
                recordingAccepting_.store(false, std::memory_order_seq_cst);
                recordingStopRequested_.store(true, std::memory_order_release);
            }
            continue;
        } else if (fileOpen && recordingLimitReached_.load(std::memory_order_acquire) && available > 0) {
            // Discard any final callback frames that raced with the size-limit stop.
            recordingRead_.store(write, std::memory_order_release);
            continue;
        }

        const bool stop = recordingStopRequested_.load(std::memory_order_acquire);
        const bool empty = recordingRead_.load(std::memory_order_relaxed) ==
                           recordingWrite_.load(std::memory_order_acquire);
        if (stop && empty &&
            recordingCallbacksInFlight_.load(std::memory_order_seq_cst) == 0) {
            recordingAccepting_.store(false, std::memory_order_seq_cst);
            if (fileOpen) {
                // Finalize the WAV header and flush/close before reporting that
                // recording has stopped, so the UI never claims "saved" too early.
                writeRecordingHeader(file, dataBytes);
                file.flush();
                if (!file) recordingFailed_.store(true, std::memory_order_release);
                file.close();
                if (!file) recordingFailed_.store(true, std::memory_order_release);
                fileOpen = false;
            }
            recordingActive_.store(false, std::memory_order_release);
            recordingStopRequested_.store(false, std::memory_order_release);
            activePath.clear();
        }
        if (shuttingDown_.load(std::memory_order_acquire) &&
            !recordingRequested_.load(std::memory_order_acquire) &&
            !recordingActive_.load(std::memory_order_acquire)) break;
        std::unique_lock<std::mutex> lock(recordingMutex_);
        recordingWake_.wait_for(lock, std::chrono::milliseconds(20));
    }
}

bool AudioEngine::hasIndependentCueOutput() const noexcept
{
    return deviceReady_ && device_.playback.channels >= 4;
}

std::vector<AudioEngine::OutputDevice> AudioEngine::outputDevices() const
{
    return outputDevices_;
}

bool AudioEngine::start() { return deviceReady_ ? true : start(-1); }

bool AudioEngine::start(int outputDeviceIndex)
{
    if (microphoneReady_) { ma_device_uninit(&microphoneDevice_); microphoneReady_ = false; }
    microphoneRead_.store(microphoneWrite_.load(std::memory_order_acquire), std::memory_order_release);
    if (deviceReady_) {
        ma_device_uninit(&device_);
        deviceReady_ = false;
    }
    const ma_device_id* selectedId = nullptr;
    if (outputDeviceIndex >= 0) {
        if (static_cast<std::size_t>(outputDeviceIndex) >= outputDevices_.size()) return false;
        selectedId = &outputDevices_[static_cast<std::size_t>(outputDeviceIndex)].id;
    }
    ma_device_config config = ma_device_config_init(ma_device_type_playback);
    config.playback.format = ma_format_f32;
    config.playback.channels = 4;
    config.playback.pDeviceID = selectedId;
    config.sampleRate = 48000;
    config.periodSizeInFrames = 256;
    config.dataCallback = &AudioEngine::deviceCallback;
    config.pUserData = this;
    ma_context* ctx = contextReady_ ? &context_ : nullptr;
    if (ma_device_init(ctx, &config, &device_) != MA_SUCCESS) {
        config.playback.channels = 2;
        if (ma_device_init(ctx, &config, &device_) != MA_SUCCESS) return false;
    }
    deviceReady_ = true;
    if (ma_device_start(&device_) != MA_SUCCESS) {
        ma_device_uninit(&device_);
        deviceReady_ = false;
        return false;
    }
    // Capture is a separate device so existing playback-device routing remains unchanged.
    startMicrophone(selectedMicrophoneIndex_);
    return true;
}

std::vector<AudioEngine::InputDevice> AudioEngine::inputDevices() const
{
    return inputDevices_;
}

bool AudioEngine::startMicrophone(int inputDeviceIndex)
{
    if (microphoneReady_) {
        ma_device_uninit(&microphoneDevice_);
        microphoneReady_ = false;
    }
    microphoneEnabled_.store(false, std::memory_order_release);
    microphoneRead_.store(microphoneWrite_.load(std::memory_order_acquire), std::memory_order_release);
    if (inputDeviceIndex < -1 ||
        (inputDeviceIndex >= 0 && static_cast<std::size_t>(inputDeviceIndex) >= inputDevices_.size()))
        return false;
    selectedMicrophoneIndex_ = inputDeviceIndex;
    const ma_device_id* selectedId = inputDeviceIndex >= 0
        ? &inputDevices_[static_cast<std::size_t>(inputDeviceIndex)].id : nullptr;
    ma_device_config inputConfig = ma_device_config_init(ma_device_type_capture);
    inputConfig.capture.format = ma_format_f32;
    inputConfig.capture.channels = 2;
    inputConfig.capture.pDeviceID = selectedId;
    inputConfig.sampleRate = 48000;
    inputConfig.periodSizeInFrames = 256;
    inputConfig.dataCallback = &AudioEngine::microphoneCallback;
    inputConfig.pUserData = this;
    ma_context* ctx = contextReady_ ? &context_ : nullptr;
    if (ma_device_init(ctx, &inputConfig, &microphoneDevice_) != MA_SUCCESS)
        return false;
    if (ma_device_start(&microphoneDevice_) != MA_SUCCESS) {
        ma_device_uninit(&microphoneDevice_);
        return false;
    }
    microphoneReady_ = true;
    return true;
}

bool AudioEngine::microphoneAvailable() const noexcept { return microphoneReady_; }
float AudioEngine::microphonePeak() const noexcept { return microphonePeak_.load(std::memory_order_relaxed); }
void AudioEngine::setMicrophoneEnabled(bool enabled) noexcept { microphoneEnabled_.store(enabled && microphoneReady_, std::memory_order_release); }
void AudioEngine::setMicrophoneGain(float gain) noexcept { microphoneGain_.store(std::clamp(gain, 0.0f, 2.0f), std::memory_order_relaxed); }
void AudioEngine::setMicrophoneEcho(float amount) noexcept { microphoneEcho_.store(std::clamp(amount, 0.0f, 0.85f), std::memory_order_relaxed); }
void AudioEngine::setMicrophoneReverb(float amount) noexcept { microphoneReverb_.store(std::clamp(amount, 0.0f, 0.9f), std::memory_order_relaxed); }
void AudioEngine::setMicrophoneEffect(int effect) noexcept { microphoneEffect_.store(std::clamp(effect, 0, 3), std::memory_order_relaxed); }
void AudioEngine::setMicrophoneFilter(int mode) noexcept { microphoneFilterMode_.store(std::clamp(mode, 0, 3), std::memory_order_relaxed); }
void AudioEngine::setMicrophoneChannel(int channelMode) noexcept { microphoneChannelMode_.store(std::clamp(channelMode, 0, 2), std::memory_order_relaxed); }
void AudioEngine::setRollSubdivision(int subdivisionIndex) noexcept { rollSubdivisionIndex_.store(std::clamp(subdivisionIndex, 0, 3), std::memory_order_relaxed); }
void AudioEngine::setAcidStep(int index, bool enabled, int note, int length) noexcept { acidSynth_.setStep(index, enabled, note, length); }
void AudioEngine::setAcidRunning(bool running) noexcept { acidSynth_.setRunning(running); }
void AudioEngine::setAcidTempo(float bpm) noexcept { acidSynth_.setTempo(bpm); }
void AudioEngine::setAcidWaveform(int waveform) noexcept { acidSynth_.setWaveform(waveform); }
void AudioEngine::setAcidParameters(float cutoff, float resonance, float envMod, float decay, float drive, float volume) noexcept
{ acidSynth_.setParameters(cutoff, resonance, envMod, decay, drive, volume); }
int AudioEngine::activeDeckIndex() const noexcept
{
    const int preferred = std::clamp(activeDeck_.load(std::memory_order_relaxed), 0, 1);
    if (streams_[static_cast<std::size_t>(preferred)].playing.load(std::memory_order_relaxed)) return preferred;
    const int other = 1 - preferred;
    if (streams_[static_cast<std::size_t>(other)].playing.load(std::memory_order_relaxed)) return other;
    return preferred;
}
float AudioEngine::activeDeckBpm() const noexcept
{
    const int deck = activeDeckIndex();
    const float source = detectedBpm_[static_cast<std::size_t>(deck)].load(std::memory_order_relaxed);
    const float pitch = streams_[static_cast<std::size_t>(deck)].pitchRatio.load(std::memory_order_relaxed);
    const float bpm = (std::isfinite(source) && source > 0.0f ? source : 120.0f) *
                      (std::isfinite(pitch) && pitch > 0.0f ? pitch : 1.0f);
    return std::clamp(bpm, 30.0f, 300.0f);
}

void AudioEngine::microphoneCallback(ma_device* device, void*, const void* input, ma_uint32 frames)
{
    if (!device || !input) return;
    auto* self = static_cast<AudioEngine*>(device->pUserData);
    if (!self) return;
    const auto* samples = static_cast<const float*>(input);
    const ma_uint32 channels = std::max<ma_uint32>(1, device->capture.channels);
    const int channelMode = self->microphoneChannelMode_.load(std::memory_order_relaxed);
    auto write = self->microphoneWrite_.load(std::memory_order_relaxed);
    const auto read = self->microphoneRead_.load(std::memory_order_acquire);
    const auto available = MicrophoneRingFrames - static_cast<std::size_t>(write - read);
    const auto count = std::min<std::size_t>(frames, available);
    float peak = 0.0f;
    for (std::size_t i = 0; i < count; ++i) {
        const float left = samples[i * channels];
        const float right = channels > 1 ? samples[i * channels + 1] : left;
        const float mono = channelMode == 0 ? left : (channelMode == 1 ? right : 0.5f * (left + right));
        self->microphoneRing_[static_cast<std::size_t>((write + i) % MicrophoneRingFrames)] = mono;
        peak = std::max(peak, std::abs(mono));
    }
    self->microphonePeak_.store(peak, std::memory_order_relaxed);
    self->microphoneWrite_.store(write + count, std::memory_order_release);
}

void AudioEngine::load(int deck, const std::string& path)
{
    if (deck < 0 || deck > 1) return;
    auto& s = streams_[static_cast<std::size_t>(deck)];
    {
        std::lock_guard<std::mutex> lock(s.commandMutex);
        s.requestedPath = path;
        s.loadRequested = true;
        s.seekRequested = false;
    }
    s.playing.store(false, std::memory_order_release);
    s.paused.store(true, std::memory_order_release);
    s.jogTouched.store(false, std::memory_order_release);
    s.jogDeltaFrames.store(0, std::memory_order_relaxed);
    s.jogRate.store(0.0f, std::memory_order_relaxed);
    s.jogBend.store(1.0f, std::memory_order_relaxed);
    s.isLoaded.store(false, std::memory_order_release);
    s.wake.notify_one();
}

void AudioEngine::play(int deck)
{
    if (deck < 0 || deck > 1) return;
    activeDeck_.store(deck, std::memory_order_relaxed);
    auto& s = streams_[static_cast<std::size_t>(deck)];
    if (s.isLoaded.load(std::memory_order_acquire)) {
        s.paused.store(false, std::memory_order_release);
        s.playing.store(true, std::memory_order_release);
        s.wake.notify_one();
    }
}

void AudioEngine::pause(int deck)
{
    if (deck >= 0 && deck < 2) {
        auto& stream = streams_[static_cast<std::size_t>(deck)];
        stream.paused.store(true, std::memory_order_release);
        stream.playing.store(false, std::memory_order_release);
    }
}

void AudioEngine::stop(int deck)
{
    pause(deck);
    seekMs(deck, 0.0);
}

void AudioEngine::seekMs(int deck, double milliseconds)
{
    if (deck < 0 || deck > 1) return;
    auto& s = streams_[static_cast<std::size_t>(deck)];
    {
        std::lock_guard<std::mutex> lock(s.commandMutex);
        s.requestedSeekMs = std::max(0.0, milliseconds);
        s.seekRequested = true;
    }
    s.wake.notify_one();
}

double AudioEngine::positionMs(int deck) const
{
    return deck >= 0 && deck < 2 ? streams_[static_cast<std::size_t>(deck)].position.load(std::memory_order_relaxed) : 0.0;
}

double AudioEngine::durationMs(int deck) const
{
    return deck >= 0 && deck < 2 ? streams_[static_cast<std::size_t>(deck)].duration.load(std::memory_order_relaxed) : 0.0;
}

bool AudioEngine::loaded(int deck) const
{
    return deck >= 0 && deck < 2 && streams_[static_cast<std::size_t>(deck)].isLoaded.load(std::memory_order_acquire);
}

bool AudioEngine::loadSample(int slot, const std::string &path)
{
    if (slot < 0 || slot >= static_cast<int>(sampleVoices_.size()) || path.empty()) return false;
    ma_decoder decoder{};
    const auto config = ma_decoder_config_init(ma_format_f32, 2, 48000);
    if (ma_decoder_init_file(path.c_str(), &config, &decoder) != MA_SUCCESS) return false;
    auto pcm = std::make_unique<std::vector<float>>();
    pcm->reserve(48000u * 2u * 10u);
    std::array<float, 4096 * 2> block{};
    constexpr std::size_t maxFrames = 48000u * 30u;
    std::size_t totalFrames = 0;
    while (totalFrames < maxFrames) {
        ma_uint64 got = 0;
        const ma_uint64 request = std::min<ma_uint64>(4096, maxFrames - totalFrames);
        const auto result = ma_decoder_read_pcm_frames(&decoder, block.data(), request, &got);
        if (got == 0) break;
        pcm->insert(pcm->end(), block.begin(), block.begin() + static_cast<std::ptrdiff_t>(got * 2));
        totalFrames += static_cast<std::size_t>(got);
        if (result != MA_SUCCESS) break;
    }
    ma_decoder_uninit(&decoder);
    if (pcm->empty()) return false;
    const auto *raw = pcm.get();
    {
        std::lock_guard<std::mutex> lock(sampleStorageMutex_);
        sampleStorage_.push_back(std::move(pcm));
    }
    auto &voice = sampleVoices_[static_cast<std::size_t>(slot)];
    voice.playing.store(false, std::memory_order_release);
    voice.position.store(0, std::memory_order_relaxed);
    voice.pcm.store(raw, std::memory_order_release);
    return true;
}

bool AudioEngine::sampleLoaded(int slot) const noexcept
{
    return slot >= 0 && slot < static_cast<int>(sampleVoices_.size()) &&
           sampleVoices_[static_cast<std::size_t>(slot)].pcm.load(std::memory_order_acquire) != nullptr;
}

void AudioEngine::triggerSample(int slot) noexcept
{
    if (slot < 0 || slot >= static_cast<int>(sampleVoices_.size())) return;
    auto &voice = sampleVoices_[static_cast<std::size_t>(slot)];
    if (!voice.pcm.load(std::memory_order_acquire)) return;
    voice.position.store(0, std::memory_order_relaxed);
    voice.playing.store(true, std::memory_order_release);
}

float AudioEngine::deckPeak(int deck) const noexcept
{
    return deck >= 0 && deck < 2 ? deckPeak_[static_cast<std::size_t>(deck)].load(std::memory_order_relaxed) : 0.0f;
}

float AudioEngine::deckChannelPeak(int deck, int channel) const noexcept
{
    if (deck < 0 || deck > 1 || channel < 0 || channel > 1) return 0.0f;
    return deckChannelPeak_[static_cast<std::size_t>(deck)][static_cast<std::size_t>(channel)].load(std::memory_order_relaxed);
}

float AudioEngine::masterPeak() const noexcept
{
    return masterPeak_.load(std::memory_order_relaxed);
}

float AudioEngine::frequencyLevel(int deck, int band) const noexcept
{
    if (deck < 0 || deck > 1 || band < 0 || band >= 8) return 0.0f;
    return frequencyBands_[static_cast<std::size_t>(deck)][static_cast<std::size_t>(band)].load(std::memory_order_relaxed);
}

float AudioEngine::masterFrequencyLevel(int band) const noexcept
{
    if (band < 0 || band >= 8) return 0.0f;
    return masterFrequencyBands_[static_cast<std::size_t>(band)].load(std::memory_order_relaxed);
}

float AudioEngine::detectedBpm(int deck) const noexcept
{
    if (deck < 0 || deck > 1) return 0.0f;
    return detectedBpm_[static_cast<std::size_t>(deck)].load(std::memory_order_relaxed);
}

float AudioEngine::detectedBeatOffsetMs(int deck) const noexcept
{
    if (deck < 0 || deck > 1) return -1.0f;
    return detectedBeatOffsetMs_[static_cast<std::size_t>(deck)].load(std::memory_order_relaxed);
}

void AudioEngine::setDeckGain(int deck, float gain)
{
    if (deck < 0 || deck > 1) return;
    deckControls_[deck].gain = gain;
    mixer_.setDeckControls(deck, deckControls_[deck]);
}
void AudioEngine::setDeckEq(int deck, float low, float mid, float high)
{
    if (deck < 0 || deck > 1) return;
    deckControls_[deck].lowDb = low;
    deckControls_[deck].midDb = mid;
    deckControls_[deck].highDb = high;
    mixer_.setDeckControls(deck, deckControls_[deck]);
}
void AudioEngine::setDeckFilter(int deck, float filter)
{
    if (deck < 0 || deck > 1) return;
    deckControls_[deck].filter = filter;
    mixer_.setDeckControls(deck, deckControls_[deck]);
}
void AudioEngine::setDeckEcho(int deck, float amount)
{
    if (deck < 0 || deck > 1) return;
    deckControls_[deck].echo = std::clamp(amount, 0.0f, 1.0f);
    mixer_.setDeckControls(deck, deckControls_[deck]);
}
void AudioEngine::setDeckFx(int deck, int effect, float wet, float parameter)
{
    if (deck < 0 || deck > 1) return;
    deckControls_[deck].fxType = std::clamp(effect, 0, 5);
    deckControls_[deck].fxWet = std::clamp(wet, 0.0f, 1.0f);
    deckControls_[deck].fxParameter = std::clamp(parameter, 0.0f, 1.0f);
    deckControls_[deck].echo = 0.0f;
    mixer_.setDeckControls(deck, deckControls_[deck]);
}
void AudioEngine::setDeckPitch(int deck, float percent)
{
    if (deck < 0 || deck > 1) return;
    const float bounded = std::clamp(percent, -8.0f, 8.0f);
    streams_[static_cast<std::size_t>(deck)].pitchRatio.store(1.0f + bounded / 100.0f, std::memory_order_relaxed);
}
void AudioEngine::setJogTouch(int deck, bool touched)
{
    if (deck < 0 || deck > 1) return;
    auto &stream = streams_[static_cast<std::size_t>(deck)];
    // Discard encoder movement/rate left at the edge of a touch gesture.
    // Otherwise a final MIDI tick racing with NOTE-OFF could be replayed as
    // a sudden jump the next time the platter is touched.
    if (!touched) {
        stream.jogDeltaFrames.store(0, std::memory_order_relaxed);
        stream.jogRate.store(0.0f, std::memory_order_relaxed);
        stream.jogBend.store(1.0f, std::memory_order_relaxed);
    }
    stream.jogTouched.store(touched, std::memory_order_release);
}
void AudioEngine::setJogRate(int deck, float rate)
{
    if (deck < 0 || deck > 1) return;
    streams_[static_cast<std::size_t>(deck)].jogRate.store(
        std::clamp(rate, -8.0f, 8.0f), std::memory_order_relaxed);
}
void AudioEngine::setJogBend(int deck, float bend)
{
    if (deck < 0 || deck > 1) return;
    streams_[static_cast<std::size_t>(deck)].jogBend.store(
        std::clamp(bend, 0.5f, 1.5f), std::memory_order_relaxed);
}

void AudioEngine::jogStep(int deck, int encoderDelta)
{
    if (deck < 0 || deck > 1 || encoderDelta == 0) return;
    // The Party Mix mapping uses 310 encoder ticks per vinyl revolution.
    // At 33 1/3 RPM and 48 kHz, one tick is about 279 audio frames.
    constexpr std::int64_t framesPerTick = 279;
    streams_[static_cast<std::size_t>(deck)].jogDeltaFrames.fetch_add(
        static_cast<std::int64_t>(encoderDelta) * framesPerTick, std::memory_order_relaxed);
}
void AudioEngine::setMasterGain(float gain) { mixer_.setMasterGain(gain); }
void AudioEngine::setDeckCueMonitor(int deck, bool enabled)
{
    if (deck >= 0 && deck < 2) cueMonitor_[static_cast<std::size_t>(deck)].store(enabled, std::memory_order_relaxed);
}
void AudioEngine::setCueMix(float position) { mixer_.setCueMix(position); }
void AudioEngine::setCueGain(float gain) { mixer_.setCueGain(gain); }
void AudioEngine::setCrossfader(float value) { mixer_.setCrossfader(value); }

void AudioEngine::deviceCallback(ma_device* device, void* output, const void*, ma_uint32 frames)
{
    auto* self = static_cast<AudioEngine*>(device->pUserData);
    if (self) self->render(static_cast<float*>(output), frames);
}

std::size_t AudioEngine::readFrames(Stream& s, float* destination, std::size_t frames) noexcept
{
    if (s.paused.load(std::memory_order_acquire)) {
        std::fill_n(destination, frames * 2, 0.0f);
        return 0;
    }

    auto read = s.readFrame.load(std::memory_order_relaxed);
    const auto write = s.writeFrame.load(std::memory_order_acquire);
    // Linear interpolation needs two consecutive decoded frames. Holding the
    // cursor at write-1 made the next callback emit silence while the decoder
    // was still filling the ring. Keep it on the last fully interpolable frame.
    if (write < 2 || write <= read) {
        std::fill_n(destination, frames * 2, 0.0f);
        return 0;
    }

    // Keep a short history in the ring so a touched platter can move the
    // playback cursor in either direction without decoder seeks or locks.
    const auto oldest = write > RingFrames ? write - RingFrames : 0;
    const auto newestInterpolable = write - 2;
    double cursor = static_cast<double>(read) + s.readPhase.load(std::memory_order_relaxed);
    cursor = std::clamp(cursor, static_cast<double>(oldest),
                        static_cast<double>(newestInterpolable));

    const bool scratching = s.jogTouched.load(std::memory_order_acquire);
    // MIDI jog messages describe incremental platter movement. Spread the
    // accumulated signed frame delta across this audio block instead of
    // jumping once and repeating one frozen sample for the whole block.
    // This preserves forward/reverse motion and produces an interpolated
    // scratch waveform at the device sample rate.
    const auto scratchDelta = scratching
        ? s.jogDeltaFrames.exchange(0, std::memory_order_relaxed) : 0;
    const double scratchRate = scratchDelta != 0
        ? (frames > 0 ? static_cast<double>(scratchDelta) / static_cast<double>(frames) : 0.0)
        : static_cast<double>(s.jogRate.load(std::memory_order_relaxed));
    const double ratio = scratching
        ? scratchRate
        : static_cast<double>(s.pitchRatio.load(std::memory_order_relaxed) * s.jogBend.load(std::memory_order_relaxed));

    std::size_t produced = 0;
    while (produced < frames) {
        const auto index = static_cast<std::uint64_t>(std::floor(cursor));
        if (index < oldest || index + 1 >= write) break;
        const float fraction = static_cast<float>(cursor - static_cast<double>(index));
        const auto slot0 = static_cast<std::size_t>(index % RingFrames) * 2;
        const auto slot1 = static_cast<std::size_t>((index + 1) % RingFrames) * 2;
        destination[produced * 2] = s.ring[slot0] + (s.ring[slot1] - s.ring[slot0]) * fraction;
        destination[produced * 2 + 1] = s.ring[slot0 + 1] +
            (s.ring[slot1 + 1] - s.ring[slot0 + 1]) * fraction;

        if (ratio != 0.0) {
            cursor += ratio;
            cursor = std::clamp(cursor, static_cast<double>(oldest),
                                static_cast<double>(newestInterpolable));
        }
        ++produced;
    }

    const auto whole = static_cast<std::uint64_t>(std::floor(cursor));
    s.readPhase.store(cursor - static_cast<double>(whole), std::memory_order_relaxed);
    s.readFrame.store(whole, std::memory_order_release);
    s.position.store(s.positionBaseMs.load(std::memory_order_relaxed) +
                     cursor * 1000.0 / 48000.0, std::memory_order_relaxed);
    if (produced < frames)
        std::fill(destination + produced * 2, destination + frames * 2, 0.0f);
    return produced;
}

static std::array<float, 8> fftSpectrumBands(const float* stereo, std::size_t frames) noexcept
{
    constexpr std::size_t fftSize = 1024;
    std::array<std::complex<float>, fftSize> samples{};
    const std::size_t used = std::min(frames, fftSize);
    if (used < 2) return {};

    // Hann-windowed stereo-mono frame, zero-padded to the FFT size.
    for (std::size_t i = 0; i < used; ++i) {
        const float window = 0.5f - 0.5f * std::cos(
            6.28318530718f * static_cast<float>(i) / static_cast<float>(used - 1));
        const float mono = (stereo[i * 2] + stereo[i * 2 + 1]) * 0.5f;
        samples[i] = std::complex<float>(mono * window, 0.0f);
    }

    // Iterative radix-2 Cooley-Tukey FFT; allocation-free in the audio callback.
    for (std::size_t i = 1, j = 0; i < fftSize; ++i) {
        std::size_t bit = fftSize >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap(samples[i], samples[j]);
    }
    for (std::size_t length = 2; length <= fftSize; length <<= 1) {
        const float angle = -6.28318530718f / static_cast<float>(length);
        const std::complex<float> step(std::cos(angle), std::sin(angle));
        for (std::size_t base = 0; base < fftSize; base += length) {
            std::complex<float> twiddle(1.0f, 0.0f);
            const std::size_t half = length >> 1;
            for (std::size_t k = 0; k < half; ++k) {
                const auto even = samples[base + k];
                const auto odd = samples[base + k + half] * twiddle;
                samples[base + k] = even + odd;
                samples[base + k + half] = even - odd;
                twiddle *= step;
            }
        }
    }

    constexpr std::array<float, 9> edges{
        46.875f, 93.75f, 187.5f, 375.0f, 750.0f,
        1500.0f, 3000.0f, 6000.0f, 12000.0f
    };
    std::array<float, 8> bands{};
    for (std::size_t band = 0; band < bands.size(); ++band) {
        const auto first = std::max<std::size_t>(1, static_cast<std::size_t>(std::ceil(edges[band] * fftSize / 48000.0f)));
        const auto last = std::min<std::size_t>(fftSize / 2,
            static_cast<std::size_t>(std::ceil(edges[band + 1] * fftSize / 48000.0f)));
        float peak = 0.0f;
        for (std::size_t bin = first; bin < last; ++bin)
            peak = std::max(peak, std::abs(samples[bin]) * (2.0f / static_cast<float>(used)));
        bands[band] = std::clamp(peak * 2.0f, 0.0f, 1.0f);
    }
    return bands;
}

void AudioEngine::render(float* output, ma_uint32 frames) noexcept
{
    if (!output) return;
    constexpr std::size_t chunkFrames = 1024;
    std::array<float, chunkFrames * 2> a{};
    std::array<float, chunkFrames * 2> b{};
    std::array<float, chunkFrames * 2> mixed{};
    std::array<float, chunkFrames * 2> cue{};
    const ma_uint32 channels = device_.playback.channels;
    const bool fourChannel = channels >= 4;
    const bool cueA = cueMonitor_[0].load(std::memory_order_relaxed);
    const bool cueB = cueMonitor_[1].load(std::memory_order_relaxed);
    std::size_t done = 0;
    while (done < frames) {
        const auto count = std::min<std::size_t>(chunkFrames, frames - done);
        const auto gotA = readFrames(streams_[0], a.data(), count);
        const auto gotB = readFrames(streams_[1], b.data(), count);
        // Clear any unfilled frames before measuring meters or spectrum so
        // stale samples from the previous callback cannot create false peaks.
        if (gotA < count) std::fill(a.begin() + static_cast<std::ptrdiff_t>(gotA * 2), a.begin() + static_cast<std::ptrdiff_t>(count * 2), 0.0f);
        if (gotB < count) std::fill(b.begin() + static_cast<std::ptrdiff_t>(gotB * 2), b.begin() + static_cast<std::ptrdiff_t>(count * 2), 0.0f);
        // Route each sample bank through its matching deck channel so channel
        // gain, crossfader, master level and headphone CUE remain coherent.
        for (std::size_t voiceIndex = 0; voiceIndex < sampleVoices_.size(); ++voiceIndex) {
            auto &voice = sampleVoices_[voiceIndex];
            if (!voice.playing.load(std::memory_order_acquire)) continue;
            const auto *pcm = voice.pcm.load(std::memory_order_acquire);
            if (!pcm || pcm->empty()) { voice.playing.store(false, std::memory_order_release); continue; }
            std::size_t pos = voice.position.load(std::memory_order_relaxed);
            const std::size_t sampleFrames = pcm->size() / 2;
            const std::size_t take = std::min(count, sampleFrames > pos ? sampleFrames - pos : 0);
            float *deckBuffer = voiceIndex < 4 ? a.data() : b.data();
            for (std::size_t frame = 0; frame < take; ++frame) {
                deckBuffer[frame * 2] += (*pcm)[(pos + frame) * 2] * 0.35f;
                deckBuffer[frame * 2 + 1] += (*pcm)[(pos + frame) * 2 + 1] * 0.35f;
            }
            pos += take;
            voice.position.store(pos, std::memory_order_relaxed);
            if (pos >= sampleFrames) voice.playing.store(false, std::memory_order_release);
        }
        for (std::size_t i = 0; i < count * 2; ++i) {
            a[i] = std::clamp(a[i], -1.0f, 1.0f);
            b[i] = std::clamp(b[i], -1.0f, 1.0f);
        }
        float peakA = 0.0f, peakB = 0.0f;
        float peakAL = 0.0f, peakAR = 0.0f, peakBL = 0.0f, peakBR = 0.0f;
        for (std::size_t i = 0; i < count; ++i) {
            peakAL = std::max(peakAL, std::abs(a[i * 2]));
            peakAR = std::max(peakAR, std::abs(a[i * 2 + 1]));
            peakBL = std::max(peakBL, std::abs(b[i * 2]));
            peakBR = std::max(peakBR, std::abs(b[i * 2 + 1]));
        }
        peakA = std::max(peakAL, peakAR);
        peakB = std::max(peakBL, peakBR);
        deckPeak_[0].store(peakA, std::memory_order_relaxed);
        deckPeak_[1].store(peakB, std::memory_order_relaxed);
        deckChannelPeak_[0][0].store(peakAL, std::memory_order_relaxed);
        deckChannelPeak_[0][1].store(peakAR, std::memory_order_relaxed);
        deckChannelPeak_[1][0].store(peakBL, std::memory_order_relaxed);
        deckChannelPeak_[1][1].store(peakBR, std::memory_order_relaxed);
        const auto spectrumA = fftSpectrumBands(a.data(), count);
        const auto spectrumB = fftSpectrumBands(b.data(), count);
        for (std::size_t band = 0; band < spectrumA.size(); ++band) {
            frequencyBands_[0][band].store(spectrumA[band], std::memory_order_relaxed);
            frequencyBands_[1][band].store(spectrumB[band], std::memory_order_relaxed);
        }
        // Follow each deck's audible tempo: analyzed source BPM multiplied by
        // the current pitch-fader ratio. Invalid BPM safely falls back to 120.
        for (int deck = 0; deck < 2; ++deck) {
            const float detected = detectedBpm_[static_cast<std::size_t>(deck)].load(std::memory_order_relaxed);
            const float pitchRatio = streams_[static_cast<std::size_t>(deck)].pitchRatio.load(std::memory_order_relaxed);
            const float sourceBpm = std::isfinite(detected) && detected > 0.0f ? detected : 120.0f;
            const float safeRatio = std::isfinite(pitchRatio) && pitchRatio > 0.0f ? pitchRatio : 1.0f;
            const float effectiveBpm = std::clamp(sourceBpm * safeRatio, 30.0f, 300.0f);
            const float beatMs = 60000.0f / effectiveBpm;
            const int subdivision = rollSubdivisionIndex_.load(std::memory_order_relaxed);
            constexpr float subdivisionMultipliers[4] = {0.5f, 1.0f, 2.0f, 4.0f};
            const float rollFrames = beatMs * 0.25f * subdivisionMultipliers[subdivision] * 48.0f;
            mixer_.setDeckRollQuarterBeatFrames(deck, rollFrames);
        }
        mixer_.process(a.data(), b.data(), mixed.data(), count, fourChannel ? cue.data() : nullptr, cueA, cueB);
        acidSynth_.setTempo(activeDeckBpm());
        acidSynth_.render(mixed.data(), count);
        for (std::size_t i = 0; i < count * 2; ++i)
            mixed[i] = std::clamp(mixed[i], -1.0f, 1.0f);
        const bool voiceOn = microphoneEnabled_.load(std::memory_order_acquire);
        const float voiceGain = microphoneGain_.load(std::memory_order_relaxed);
        const float echoAmount = microphoneEcho_.load(std::memory_order_relaxed);
        const float reverbAmount = microphoneReverb_.load(std::memory_order_relaxed);
        const int voiceEffect = microphoneEffect_.load(std::memory_order_relaxed);
        const int voiceFilterMode = microphoneFilterMode_.load(std::memory_order_relaxed);
        auto micRead = microphoneRead_.load(std::memory_order_relaxed);
        const auto micWrite = microphoneWrite_.load(std::memory_order_acquire);
        for (std::size_t frame = 0; frame < count; ++frame) {
            float voice = 0.0f;
            if (micRead < micWrite) {
                const float captured = microphoneRing_[static_cast<std::size_t>(micRead % MicrophoneRingFrames)];
                ++micRead;
                if (voiceOn) voice = captured;
            }
            float shaped = voice * voiceGain;
            // Real-time voice modes run in the existing master callback:
            // RADIO narrows the band, DISTORTION adds controlled saturation,
            // and ROBOT applies a low-frequency ring modulator.
            if (voiceEffect == 1) {
                const float highPassed = 0.96f * (microphoneHighpassOutput_ +
                    shaped - microphoneHighpassInput_);
                microphoneHighpassInput_ = shaped;
                microphoneHighpassOutput_ = highPassed;
                microphoneLowpassState_ += 0.19f * (highPassed - microphoneLowpassState_);
                shaped = std::clamp(microphoneLowpassState_ * 2.2f, -0.72f, 0.72f);
            } else if (voiceEffect == 2) {
                shaped = std::tanh(shaped * 3.2f) * 0.78f;
            } else if (voiceEffect == 3) {
                microphoneLfoPhase_ += 2.0f * 3.14159265358979323846f * 72.0f / 48000.0f;
                if (microphoneLfoPhase_ >= 2.0f * 3.14159265358979323846f)
                    microphoneLfoPhase_ -= 2.0f * 3.14159265358979323846f;
                shaped *= 0.15f + 0.85f * (0.5f + 0.5f * std::sin(microphoneLfoPhase_));
            }
            // Dedicated vocal filter: bypass, high-pass, band-pass or low-pass.
            // Run the filter states continuously and slew the mode selector to
            // avoid discontinuities when the user changes modes during playback.
            const float hp = 0.995f * (microphoneVoiceHpOut_ + shaped - microphoneVoiceHpIn_);
            microphoneVoiceHpIn_ = shaped;
            microphoneVoiceHpOut_ = hp;
            microphoneVoiceBandLp_ += 0.30f * (hp - microphoneVoiceBandLp_);
            microphoneVoiceLowLp_ += 0.12f * (shaped - microphoneVoiceLowLp_);
            microphoneFilterModeSmoothed_ +=
                (static_cast<float>(voiceFilterMode) - microphoneFilterModeSmoothed_) * 0.0015f;
            const float modePosition = std::clamp(microphoneFilterModeSmoothed_, 0.0f, 3.0f);
            const int modeA = static_cast<int>(modePosition);
            const int modeB = std::min(3, modeA + 1);
            const float modeBlend = modePosition - static_cast<float>(modeA);
            const float filterOutputs[4] = {shaped, hp, microphoneVoiceBandLp_, microphoneVoiceLowLp_};
            const float filtered = filterOutputs[modeA] +
                (filterOutputs[modeB] - filterOutputs[modeA]) * modeBlend;
            shaped = filtered;
            const float delayed = microphoneDelay_[microphoneDelayPosition_];
            microphoneDelay_[microphoneDelayPosition_] = shaped + delayed * 0.35f;
            microphoneDelayPosition_ = (microphoneDelayPosition_ + 1) % microphoneDelay_.size();
            const float echoSignal = shaped + delayed * echoAmount;
            // Compact feedback room reverb runs before the master recording ring.
            const float room = microphoneReverbDelay_[microphoneReverbPosition_];
            microphoneReverbDelay_[microphoneReverbPosition_] = shaped + room * 0.62f;
            microphoneReverbPosition_ = (microphoneReverbPosition_ + 1) % microphoneReverbDelay_.size();
            const float processed = echoSignal + room * reverbAmount;
            mixed[frame * 2] = std::clamp(mixed[frame * 2] + processed, -1.0f, 1.0f);
            mixed[frame * 2 + 1] = std::clamp(mixed[frame * 2 + 1] + processed, -1.0f, 1.0f);
        }
        microphoneRead_.store(micRead, std::memory_order_release);
        const auto masterSpectrum = fftSpectrumBands(mixed.data(), count);
        for (std::size_t band = 0; band < masterSpectrum.size(); ++band)
            masterFrequencyBands_[band].store(masterSpectrum[band], std::memory_order_relaxed);
        float peakMaster = 0.0f;
        for (std::size_t i = 0; i < count * 2; ++i)
            peakMaster = std::max(peakMaster, std::abs(mixed[i]));
        masterPeak_.store(peakMaster, std::memory_order_relaxed);
        // Pair the in-flight counter with the accepting flag so the writer can
        // close the WAV only after every callback that could publish audio has exited.
        recordingCallbacksInFlight_.fetch_add(1, std::memory_order_seq_cst);
        if (recordingAccepting_.load(std::memory_order_seq_cst)) {
            const auto write = recordingWrite_.load(std::memory_order_relaxed);
            const auto read = recordingRead_.load(std::memory_order_acquire);
            const auto freeFrames = RecordingRingFrames - static_cast<std::size_t>(write - read);
            const auto copyFrames = std::min(count, freeFrames);
            for (std::size_t frame = 0; frame < copyFrames; ++frame) {
                const auto slot = static_cast<std::size_t>((write + frame) % RecordingRingFrames) * 2;
                recordingRing_[slot] = mixed[frame * 2];
                recordingRing_[slot + 1] = mixed[frame * 2 + 1];
            }
            recordingWrite_.store(write + copyFrames, std::memory_order_release);
            if (copyFrames < count)
                recordingDroppedFrames_.fetch_add(count - copyFrames, std::memory_order_relaxed);
        }
        recordingCallbacksInFlight_.fetch_sub(1, std::memory_order_seq_cst);
        if (fourChannel) {
            for (std::size_t frame = 0; frame < count; ++frame) {
                const auto dst = (done + frame) * 4;
                const auto src = frame * 2;
                output[dst] = mixed[src]; output[dst + 1] = mixed[src + 1];
                output[dst + 2] = cue[src]; output[dst + 3] = cue[src + 1];
            }
        } else {
            std::copy_n(mixed.data(), count * 2, output + done * 2);
        }
        done += count;
    }
}

void AudioEngine::closeDecoder(Stream& s) noexcept
{
    if (s.decoderReady) {
        ma_decoder_uninit(&s.decoder);
        s.decoderReady = false;
    }
}

void AudioEngine::workerLoop(int index)
{
    auto& s = streams_[static_cast<std::size_t>(index)];
    std::array<float, 1024 * 2> decoded{};
    while (!shuttingDown_.load(std::memory_order_acquire)) {
        std::string path;
        bool doLoad = false, doSeek = false;
        double seekMs = 0.0;
        {
            std::lock_guard<std::mutex> lock(s.commandMutex);
            if (s.loadRequested) {
                path = s.requestedPath;
                s.loadRequested = false;
                doLoad = true;
            }
            if (s.seekRequested) {
                seekMs = s.requestedSeekMs;
                s.seekRequested = false;
                doSeek = true;
            }
        }
        if (doLoad) {
            const auto deckIndex = static_cast<std::size_t>(index);
            bpmCancel_[deckIndex].store(true, std::memory_order_release);
            if (bpmWorkers_[deckIndex].joinable()) bpmWorkers_[deckIndex].join();
            bpmCancel_[deckIndex].store(false, std::memory_order_release);
            detectedBpm_[deckIndex].store(0.0f, std::memory_order_release);
            detectedBeatOffsetMs_[deckIndex].store(-1.0f, std::memory_order_release);
            closeDecoder(s);
            s.readFrame.store(0, std::memory_order_relaxed);
            s.writeFrame.store(0, std::memory_order_relaxed);
            s.readPhase.store(0.0, std::memory_order_relaxed);
            s.jogDeltaFrames.store(0, std::memory_order_relaxed);
            s.jogRate.store(0.0f, std::memory_order_relaxed);
            ma_decoder_config cfg = ma_decoder_config_init(ma_format_f32, 2, 48000);
            if (ma_decoder_init_file(path.c_str(), &cfg, &s.decoder) == MA_SUCCESS) {
                s.decoderReady = true;
                s.isLoaded.store(true, std::memory_order_release);
                ma_uint64 totalFrames = 0;
                const bool hasLength = ma_data_source_get_length_in_pcm_frames(&s.decoder, &totalFrames) == MA_SUCCESS;
                const double ms = hasLength && s.decoder.outputSampleRate > 0
                    ? static_cast<double>(totalFrames) * 1000.0 / s.decoder.outputSampleRate : 0.0;
                s.duration.store(ms, std::memory_order_relaxed);
                s.positionBaseMs.store(0.0, std::memory_order_relaxed);
                s.position.store(0.0, std::memory_order_relaxed);
                // Analyze tempo independently so the decoder worker can keep
                // filling the playback ring while the user starts the track.
                bpmWorkers_[deckIndex] = std::thread([this, deckIndex, path] {
                    const TrackBpmAnalysis analysis = analyzeTrackBpmFile(path, &bpmCancel_[deckIndex]);
                    if (!bpmCancel_[deckIndex].load(std::memory_order_acquire)) {
                        detectedBpm_[deckIndex].store(analysis.bpm, std::memory_order_release);
                        detectedBeatOffsetMs_[deckIndex].store(analysis.bpm > 0.0f ? analysis.beatOffsetMs : -1.0f,
                                                               std::memory_order_release);
                    }
                });
            } else {
                s.isLoaded.store(false, std::memory_order_release);
                s.duration.store(0.0, std::memory_order_relaxed);
                detectedBpm_[static_cast<std::size_t>(index)].store(0.0f, std::memory_order_release);
                detectedBeatOffsetMs_[static_cast<std::size_t>(index)].store(-1.0f, std::memory_order_release);
            }
        }
        if (doSeek && s.decoderReady) {
            const auto frame = static_cast<ma_uint64>(seekMs * s.decoder.outputSampleRate / 1000.0);
            ma_decoder_seek_to_pcm_frame(&s.decoder, frame);
            s.readFrame.store(0, std::memory_order_relaxed);
            s.writeFrame.store(0, std::memory_order_relaxed);
            s.readPhase.store(0.0, std::memory_order_relaxed);
            s.jogDeltaFrames.store(0, std::memory_order_relaxed);
            s.jogRate.store(0.0f, std::memory_order_relaxed);
            s.positionBaseMs.store(seekMs, std::memory_order_relaxed);
            s.position.store(seekMs, std::memory_order_relaxed);
        }
        if (s.decoderReady && s.playing.load(std::memory_order_acquire)) {
            const auto read = s.readFrame.load(std::memory_order_acquire);
            const auto write = s.writeFrame.load(std::memory_order_relaxed);
            const auto used = static_cast<std::size_t>(write - read);
            const auto freeFrames = RingFrames - std::min(used, RingFrames);
            if (freeFrames > 1024) {
                ma_uint64 got = 0;
                const auto result = ma_decoder_read_pcm_frames(&s.decoder, decoded.data(), 1024, &got);
                if (result == MA_SUCCESS && got > 0) {
                    for (ma_uint64 i = 0; i < got; ++i) {
                        const auto slot = static_cast<std::size_t>((write + i) % RingFrames) * 2;
                        s.ring[slot] = decoded[static_cast<std::size_t>(i) * 2];
                        s.ring[slot + 1] = decoded[static_cast<std::size_t>(i) * 2 + 1];
                    }
                    s.writeFrame.store(write + got, std::memory_order_release);
                    // Playback position is published by the audio callback from
                    // the actual read cursor, including backward scratch motion.
                } else if (got == 0) {
                    s.playing.store(false, std::memory_order_release);
                }
            } else {
                std::this_thread::sleep_for(std::chrono::milliseconds(2));
            }
        } else {
            std::unique_lock<std::mutex> lock(s.commandMutex);
            s.wake.wait_for(lock, std::chrono::milliseconds(10), [&] {
                return shuttingDown_.load(std::memory_order_acquire) || s.loadRequested || s.seekRequested ||
                       s.playing.load(std::memory_order_acquire);
            });
        }
    }
    closeDecoder(s);
}
