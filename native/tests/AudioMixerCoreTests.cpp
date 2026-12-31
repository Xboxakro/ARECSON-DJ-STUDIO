#include "AudioMixerCore.h"

#include <cmath>
#include <cstdlib>
#include <iostream>

namespace {
void requireNear(float actual, float expected, const char *message)
{
    if (std::abs(actual - expected) > 0.0005f) {
        std::cerr << message << ": expected " << expected << ", got " << actual << '\n';
        std::exit(EXIT_FAILURE);
    }
}
}

int main()
{
    AudioMixerCore mixer(48000.0);
    mixer.setMasterGain(1.0f);
    mixer.setCrossfader(0.0f);

    // Left and right channels must retain independent filter state.
    const float deckA[] = {1.0f, 0.0f, 0.0f, 0.0f};
    const float deckB[] = {0.0f, 0.0f, 0.0f, 0.0f};
    float output[4] = {};
    mixer.process(deckA, deckB, output, 2);
    requireNear(output[0], 1.0f, "Deck A left sample");
    requireNear(output[1], 0.0f, "Deck A right-channel isolation");

    // Hard-right crossfader must select deck B and reject deck A.
    mixer.setCrossfader(1.0f);
    const float a2[] = {0.7f, 0.7f};
    const float b2[] = {0.25f, -0.25f};
    float output2[2] = {};
    mixer.process(a2, b2, output2, 1);
    requireNear(output2[0], 0.25f, "Hard-right crossfader left");
    requireNear(output2[1], -0.25f, "Hard-right crossfader right");

    // Hard-left must select A and reject B.
    mixer.setCrossfader(0.0f);
    float output3[2] = {};
    mixer.process(a2, b2, output3, 1);
    requireNear(output3[0], 0.7f, "Hard-left crossfader left");
    requireNear(output3[1], 0.7f, "Hard-left crossfader right");

    // Master gain is applied after deck selection.
    mixer.setMasterGain(0.5f);
    float output4[2] = {};
    mixer.process(a2, b2, output4, 1);
    requireNear(output4[0], 0.35f, "Master gain left");
    requireNear(output4[1], 0.35f, "Master gain right");

    // A disabled deck contributes silence even when its input contains audio.
    AudioMixerCore::DeckControls controls;
    controls.enabled = false;
    mixer.setDeckControls(0, controls);
    mixer.setCrossfader(0.0f);
    float output5[2] = {1.0f, 1.0f};
    mixer.process(a2, b2, output5, 1);
    requireNear(output5[0], 0.0f, "Disabled deck left");
    requireNear(output5[1], 0.0f, "Disabled deck right");

    std::cout << "AudioMixerCore tests passed\n";
    return EXIT_SUCCESS;
}
