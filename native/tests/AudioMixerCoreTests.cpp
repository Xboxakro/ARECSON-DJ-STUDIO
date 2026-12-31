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

    std::cout << "AudioMixerCore tests passed\n";
    return EXIT_SUCCESS;
}
