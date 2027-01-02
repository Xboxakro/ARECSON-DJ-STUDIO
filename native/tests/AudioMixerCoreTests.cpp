#include "AudioMixerCore.h"
#include "AcidSynthCore.h"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <vector>

namespace {
void requireNear(float actual, float expected, const char *message)
{
    if (std::abs(actual - expected) > 0.0005f) {
        std::cerr << message << ": expected " << expected << ", got " << actual << '\n';
        std::exit(EXIT_FAILURE);
    }
}

float renderSineRms(AudioMixerCore &mixer, double frequency, std::size_t frames)
{
    constexpr double pi = 3.14159265358979323846;
    constexpr double sampleRate = 48000.0;
    std::vector<float> input(frames * 2);
    std::vector<float> other(frames * 2, 0.0f);
    std::vector<float> output(frames * 2);
    for (std::size_t i = 0; i < frames; ++i) {
        const float sample = static_cast<float>(0.25 * std::sin(2.0 * pi * frequency * i / sampleRate));
        input[i * 2] = sample;
        input[i * 2 + 1] = sample;
    }
    mixer.process(input.data(), other.data(), output.data(), frames);
    // Ignore the initial transient and measure the remaining signal.
    double sum = 0.0;
    std::size_t count = 0;
    for (std::size_t i = frames / 2; i < frames; ++i) {
        sum += static_cast<double>(output[i * 2]) * output[i * 2];
        ++count;
    }
    return static_cast<float>(std::sqrt(sum / count));
}
}

int main()
{
    auto mixer = std::make_unique<AudioMixerCore>(48000.0);
    mixer->setMasterGain(1.0f);
    mixer->setCrossfader(0.0f);

    // Left and right channels must retain independent filter state.
    const float deckA[] = {1.0f, 0.0f, 0.0f, 0.0f};
    const float deckB[] = {0.0f, 0.0f, 0.0f, 0.0f};
    float output[4] = {};
    mixer->process(deckA, deckB, output, 2);
    requireNear(output[0], 1.0f, "Deck A left sample");
    requireNear(output[1], 0.0f, "Deck A right-channel isolation");

    // Hard-right crossfader must select deck B and reject deck A.
    mixer->setCrossfader(1.0f);
    const float a2[] = {0.7f, 0.7f};
    const float b2[] = {0.25f, -0.25f};
    float output2[2] = {};
    mixer->process(a2, b2, output2, 1);
    requireNear(output2[0], 0.25f, "Hard-right crossfader left");
    requireNear(output2[1], -0.25f, "Hard-right crossfader right");

    // Hard-left must select A and reject B.
    mixer->setCrossfader(0.0f);
    float output3[2] = {};
    mixer->process(a2, b2, output3, 1);
    requireNear(output3[0], 0.7f, "Hard-left crossfader left");
    requireNear(output3[1], 0.7f, "Hard-left crossfader right");

    // Master gain is applied after deck selection.
    mixer->setMasterGain(0.5f);
    float output4[2] = {};
    mixer->process(a2, b2, output4, 1);
    requireNear(output4[0], 0.35f, "Master gain left");
    requireNear(output4[1], 0.35f, "Master gain right");

    // A disabled deck contributes silence even when its input contains audio.
    AudioMixerCore::DeckControls controls;
    controls.enabled = false;
    mixer->setDeckControls(0, controls);
    mixer->setCrossfader(0.0f);
    float output5[2] = {1.0f, 1.0f};
    mixer->process(a2, b2, output5, 1);
    requireNear(output5[0], 0.0f, "Disabled deck left");
    requireNear(output5[1], 0.0f, "Disabled deck right");

    // Low EQ must attenuate bass while leaving a high tone substantially intact.
    auto lowEq = std::make_unique<AudioMixerCore>(48000.0);
    lowEq->setMasterGain(1.0f);
    lowEq->setCrossfader(0.0f);
    AudioMixerCore::DeckControls lowCut;
    lowCut.lowDb = -18.0f;
    lowEq->setDeckControls(0, lowCut);
    const float lowTone = renderSineRms(*lowEq, 60.0, 48000);
    auto lowReference = std::make_unique<AudioMixerCore>(48000.0);
    lowReference->setMasterGain(1.0f);
    lowReference->setCrossfader(0.0f);
    const float lowDry = renderSineRms(*lowReference, 60.0, 48000);
    if (!(lowTone < lowDry * 0.45f)) {
        std::cerr << "Low EQ did not sufficiently attenuate bass\n";
        return EXIT_FAILURE;
    }

    // High EQ must attenuate treble.
    auto highEq = std::make_unique<AudioMixerCore>(48000.0);
    highEq->setMasterGain(1.0f);
    highEq->setCrossfader(0.0f);
    AudioMixerCore::DeckControls highCut;
    highCut.highDb = -18.0f;
    highEq->setDeckControls(0, highCut);
    const float highTone = renderSineRms(*highEq, 12000.0, 48000);
    auto highReference = std::make_unique<AudioMixerCore>(48000.0);
    highReference->setMasterGain(1.0f);
    highReference->setCrossfader(0.0f);
    const float highDry = renderSineRms(*highReference, 12000.0, 48000);
    if (!(highTone < highDry * 0.45f)) {
        std::cerr << "High EQ did not sufficiently attenuate treble\n";
        return EXIT_FAILURE;
    }

    // Fully negative filter setting must act as a low-pass.
    auto filtered = std::make_unique<AudioMixerCore>(48000.0);
    filtered->setMasterGain(1.0f);
    filtered->setCrossfader(0.0f);
    AudioMixerCore::DeckControls filterControls;
    filterControls.filter = -1.0f;
    filtered->setDeckControls(0, filterControls);
    const float filteredTone = renderSineRms(*filtered, 8000.0, 48000);
    auto filterReference = std::make_unique<AudioMixerCore>(48000.0);
    filterReference->setMasterGain(1.0f);
    filterReference->setCrossfader(0.0f);
    const float filterDry = renderSineRms(*filterReference, 8000.0, 48000);
    if (!(filteredTone < filterDry * 0.15f)) {
        std::cerr << "Low-pass filter did not sufficiently attenuate high frequencies\n";
        return EXIT_FAILURE;
    }

    // Mid EQ must attenuate the vocal/presence band around 1 kHz.
    auto midEq = std::make_unique<AudioMixerCore>(48000.0);
    midEq->setMasterGain(1.0f);
    midEq->setCrossfader(0.0f);
    AudioMixerCore::DeckControls midCut;
    midCut.midDb = -18.0f;
    midEq->setDeckControls(0, midCut);
    const float midTone = renderSineRms(*midEq, 1000.0, 48000);
    auto midReference = std::make_unique<AudioMixerCore>(48000.0);
    midReference->setMasterGain(1.0f);
    midReference->setCrossfader(0.0f);
    const float midDry = renderSineRms(*midReference, 1000.0, 48000);
    if (!(midTone < midDry * 0.45f)) {
        std::cerr << "Mid EQ did not sufficiently attenuate the midrange\n";
        return EXIT_FAILURE;
    }

    // Fully positive filter setting must act as a high-pass.
    auto highPassed = std::make_unique<AudioMixerCore>(48000.0);
    highPassed->setMasterGain(1.0f);
    highPassed->setCrossfader(0.0f);
    AudioMixerCore::DeckControls highPassControls;
    highPassControls.filter = 1.0f;
    highPassed->setDeckControls(0, highPassControls);
    const float highPassedTone = renderSineRms(*highPassed, 60.0, 48000);
    auto highPassReference = std::make_unique<AudioMixerCore>(48000.0);
    highPassReference->setMasterGain(1.0f);
    highPassReference->setCrossfader(0.0f);
    const float highPassDry = renderSineRms(*highPassReference, 60.0, 48000);
    if (!(highPassedTone < highPassDry * 0.15f)) {
        std::cerr << "High-pass filter did not sufficiently attenuate bass\n";
        return EXIT_FAILURE;
    }

    // Headphone cue is pre-crossfader and independent from the master bus.
    auto cueMixer = std::make_unique<AudioMixerCore>(48000.0);
    cueMixer->setMasterGain(1.0f);
    cueMixer->setCrossfader(1.0f); // master selects B only
    const float cueAInput[] = {0.4f, -0.4f};
    const float cueBInput[] = {0.2f, 0.2f};
    float cueMaster[2] = {};
    float cueOutput[2] = {};
    cueMixer->process(cueAInput, cueBInput, cueMaster, 1, cueOutput, true, false);
    requireNear(cueMaster[0], 0.2f, "Cue test master remains on deck B");
    requireNear(cueMaster[1], 0.2f, "Cue test master right remains on deck B");
    requireNear(cueOutput[0], 0.4f, "Cue bus monitors deck A pre-crossfader");
    requireNear(cueOutput[1], -0.4f, "Cue bus preserves deck A stereo");

    // The cue mix knob blends the selected PFL decks with the master preview
    // without changing the master output itself.
    auto cueBlendMixer = std::make_unique<AudioMixerCore>(48000.0);
    cueBlendMixer->setMasterGain(1.0f);
    cueBlendMixer->setCrossfader(1.0f);
    cueBlendMixer->setCueMix(0.5f);
    cueBlendMixer->setCueGain(0.5f);
    float cueBlendMaster[2] = {};
    float cueBlendOutput[2] = {};
    cueBlendMixer->process(cueAInput, cueBInput, cueBlendMaster, 1,
                           cueBlendOutput, true, true);
    requireNear(cueBlendMaster[0], 0.2f, "Cue blend leaves master left unchanged");
    requireNear(cueBlendMaster[1], 0.2f, "Cue blend leaves master right unchanged");
    requireNear(cueBlendOutput[0], 0.2f, "Cue mix blends PFL and master preview");
    requireNear(cueBlendOutput[1], 0.0f, "Cue mix blend preserves stereo sum");

    // Each FX must remain finite and measurably differ from the dry signal.
    // Comparing against a dry render prevents the input impulse itself from
    // making a broken or bypassed effect pass this test.
    for (int effect = 1; effect <= 4; ++effect) {
        auto fxMixer = std::make_unique<AudioMixerCore>(48000.0);
        auto dryMixer = std::make_unique<AudioMixerCore>(48000.0);
        fxMixer->setMasterGain(1.0f);
        dryMixer->setMasterGain(1.0f);
        fxMixer->setCrossfader(0.0f);
        dryMixer->setCrossfader(0.0f);
        AudioMixerCore::DeckControls fxControls;
        fxControls.fxType = effect;
        fxControls.fxWet = 0.85f; // Explicit wet mix; test verifies a real processed-signal difference.
        fxMixer->setDeckControls(0, fxControls);
        constexpr std::size_t fxFrames = 24000;
        std::vector<float> impulse(fxFrames * 2, 0.0f);
        std::vector<float> silence(fxFrames * 2, 0.0f);
        std::vector<float> fxOutput(fxFrames * 2, 0.0f);
        std::vector<float> dryOutput(fxFrames * 2, 0.0f);
        impulse[0] = impulse[1] = 0.8f;
        fxMixer->process(impulse.data(), silence.data(), fxOutput.data(), fxFrames);
        dryMixer->process(impulse.data(), silence.data(), dryOutput.data(), fxFrames);
        double differenceEnergy = 0.0;
        for (std::size_t i = 0; i < fxOutput.size(); ++i) {
            if (!std::isfinite(fxOutput[i])) {
                std::cerr << "FX " << effect << " generated non-finite audio\\n";
                return EXIT_FAILURE;
            }
            const double difference = static_cast<double>(fxOutput[i]) - dryOutput[i];
            differenceEnergy += difference * difference;
        }
        if (!(differenceEnergy > 1.0e-7)) {
            std::cerr << "FX " << effect << " is indistinguishable from dry output\\n";
            return EXIT_FAILURE;
        }
    }

    // TB-303 acid oscillator/filter must generate finite, non-silent audio.
    AcidSynthCore acidSaw(48000.0);
    acidSaw.setStep(0, true, 48, 2);
    acidSaw.setStep(4, true, 55, 1);
    acidSaw.setTempo(128.0f);
    acidSaw.setWaveform(0);
    acidSaw.setParameters(0.62f, 0.72f, 0.66f, 0.4f, 0.55f, 0.7f);
    acidSaw.setRunning(true);
    std::vector<float> acidOutput(48000 * 2, 0.0f);
    acidSaw.render(acidOutput.data(), 48000);
    double acidEnergy = 0.0;
    for (float sample : acidOutput) {
        if (!std::isfinite(sample)) {
            std::cerr << "Acid synth generated non-finite audio\\n";
            return EXIT_FAILURE;
        }
        acidEnergy += static_cast<double>(sample) * sample;
    }
    if (!(acidEnergy > 0.01)) {
        std::cerr << "Acid synth produced silence\\n";
        return EXIT_FAILURE;
    }
    AcidSynthCore acidSquare(48000.0);
    acidSquare.setStep(0, true, 48, 2);
    acidSquare.setStep(4, true, 55, 1);
    acidSquare.setTempo(128.0f);
    acidSquare.setWaveform(1);
    acidSquare.setParameters(0.62f, 0.72f, 0.66f, 0.4f, 0.55f, 0.7f);
    acidSquare.setRunning(true);
    std::vector<float> squareOutput(48000 * 2, 0.0f);
    acidSquare.render(squareOutput.data(), 48000);
    double waveformDifference = 0.0;
    for (std::size_t i = 0; i < acidOutput.size(); ++i)
        waveformDifference += std::abs(static_cast<double>(acidOutput[i]) - squareOutput[i]);
    if (!(waveformDifference > 1.0)) {
        std::cerr << "Sawtooth and square acid oscillators are indistinguishable\\n";
        return EXIT_FAILURE;
    }

    std::cout << "AudioMixerCore tests passed\n";
    return EXIT_SUCCESS;
}
