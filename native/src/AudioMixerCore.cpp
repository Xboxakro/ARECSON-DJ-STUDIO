#include "AudioMixerCore.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace {
constexpr double pi = 3.14159265358979323846;
}

AudioMixerCore::AudioMixerCore(double sampleRate)
    : sampleRate_(sampleRate > 1000.0 ? sampleRate : 48000.0),
      dsp_(std::make_unique<DeckDsp[]>(2)) {}

void AudioMixerCore::setSampleRate(double sampleRate)
{
    if (sampleRate > 1000.0 && std::isfinite(sampleRate))
        sampleRate_ = sampleRate;
}

float AudioMixerCore::clamp(float value, float low, float high) noexcept
{
    return std::max(low, std::min(value, high));
}

void AudioMixerCore::setDeckControls(int deck, const DeckControls &c)
{
    if (deck < 0 || deck > 1) return;
    auto &a = controls_[deck];
    a.gain.store(clamp(c.gain, 0.0f, 2.0f), std::memory_order_relaxed);
    a.lowDb.store(clamp(c.lowDb, -24.0f, 12.0f), std::memory_order_relaxed);
    a.midDb.store(clamp(c.midDb, -24.0f, 12.0f), std::memory_order_relaxed);
    a.highDb.store(clamp(c.highDb, -24.0f, 12.0f), std::memory_order_relaxed);
    a.filter.store(clamp(c.filter, -1.0f, 1.0f), std::memory_order_relaxed);
    a.echo.store(clamp(c.echo, 0.0f, 1.0f), std::memory_order_relaxed);
    a.fxType.store(std::clamp(c.fxType, 0, 5), std::memory_order_relaxed);
    a.fxWet.store(clamp(c.fxWet, 0.0f, 1.0f), std::memory_order_relaxed);
    a.fxParameter.store(clamp(c.fxParameter, 0.0f, 1.0f), std::memory_order_relaxed);
    a.rollQuarterBeatFrames.store(clamp(c.rollQuarterBeatFrames, 1.0f, static_cast<float>(DeckDsp::EchoDelayFrames - 2)), std::memory_order_relaxed);
    a.enabled.store(c.enabled, std::memory_order_relaxed);
}

void AudioMixerCore::setDeckRollQuarterBeatFrames(int deck, float frames) noexcept
{
    if (deck < 0 || deck > 1 || !std::isfinite(frames)) return;
    controls_[deck].rollQuarterBeatFrames.store(clamp(frames, 1.0f, static_cast<float>(DeckDsp::EchoDelayFrames - 2)), std::memory_order_relaxed);
}

void AudioMixerCore::setMasterGain(float gain)
{
    masterGain_.store(clamp(gain, 0.0f, 1.5f), std::memory_order_relaxed);
}

void AudioMixerCore::setCrossfader(float position)
{
    crossfader_.store(clamp(position, 0.0f, 1.0f), std::memory_order_relaxed);
}

void AudioMixerCore::setCueMix(float position)
{
    cueMix_.store(clamp(position, 0.0f, 1.0f), std::memory_order_relaxed);
}

void AudioMixerCore::setCueGain(float gain)
{
    cueGain_.store(clamp(gain, 0.0f, 1.5f), std::memory_order_relaxed);
}

float AudioMixerCore::Biquad::run(float x) noexcept
{
    const double y = b0 * x + z1;
    z1 = b1 * x - a1 * y + z2;
    z2 = b2 * x - a2 * y;
    return static_cast<float>(y);
}

void AudioMixerCore::makePeaking(Biquad &f, double sr, double hz, double db, double q) noexcept
{
    const double A = std::pow(10.0, db / 40.0);
    const double w = 2.0 * pi * hz / sr, alpha = std::sin(w) / (2.0 * q), c = std::cos(w);
    const double a0 = 1.0 + alpha / A;
    f.b0=(1.0+alpha*A)/a0; f.b1=(-2.0*c)/a0; f.b2=(1.0-alpha*A)/a0;
    f.a1=(-2.0*c)/a0; f.a2=(1.0-alpha/A)/a0;
}
void AudioMixerCore::makeLowShelf(Biquad &f, double sr, double hz, double db) noexcept
{
    const double A=std::pow(10.0,db/40.0), w=2*pi*hz/sr, c=std::cos(w), s=std::sin(w);
    const double alpha=s/std::sqrt(2.0), beta=2.0*std::sqrt(A)*alpha, a0=(A+1)+(A-1)*c+beta;
    f.b0=A*((A+1)-(A-1)*c+beta)/a0; f.b1=2*A*((A-1)-(A+1)*c)/a0;
    f.b2=A*((A+1)-(A-1)*c-beta)/a0; f.a1=-2*((A-1)+(A+1)*c)/a0;
    f.a2=((A+1)+(A-1)*c-beta)/a0;
}
void AudioMixerCore::makeHighShelf(Biquad &f, double sr, double hz, double db) noexcept
{
    const double A=std::pow(10.0,db/40.0), w=2*pi*hz/sr, c=std::cos(w), s=std::sin(w);
    const double alpha=s/std::sqrt(2.0), beta=2.0*std::sqrt(A)*alpha, a0=(A+1)-(A-1)*c+beta;
    f.b0=A*((A+1)+(A-1)*c+beta)/a0; f.b1=-2*A*((A-1)+(A+1)*c)/a0;
    f.b2=A*((A+1)+(A-1)*c-beta)/a0; f.a1=2*((A-1)-(A+1)*c)/a0;
    f.a2=((A+1)-(A-1)*c-beta)/a0;
}
void AudioMixerCore::makeLowPass(Biquad &f, double sr, double hz, double q) noexcept
{
    const double w=2*pi*hz/sr, c=std::cos(w), alpha=std::sin(w)/(2*q), a0=1+alpha;
    f.b0=(1-c)/(2*a0); f.b1=(1-c)/a0; f.b2=f.b0;
    f.a1=(-2*c)/a0; f.a2=(1-alpha)/a0;
}
void AudioMixerCore::makeHighPass(Biquad &f, double sr, double hz, double q) noexcept
{
    const double w=2*pi*hz/sr, c=std::cos(w), alpha=std::sin(w)/(2*q), a0=1+alpha;
    f.b0=(1+c)/(2*a0); f.b1=-(1+c)/a0; f.b2=f.b0;
    f.a1=(-2*c)/a0; f.a2=(1-alpha)/a0;
}

AudioMixerCore::DeckControls AudioMixerCore::readControls(const AtomicControls &a) const noexcept
{
    DeckControls c;
    c.gain=a.gain.load(std::memory_order_relaxed);
    c.lowDb=a.lowDb.load(std::memory_order_relaxed);
    c.midDb=a.midDb.load(std::memory_order_relaxed);
    c.highDb=a.highDb.load(std::memory_order_relaxed);
    c.filter=a.filter.load(std::memory_order_relaxed);
    c.echo=a.echo.load(std::memory_order_relaxed);
    c.fxType=a.fxType.load(std::memory_order_relaxed);
    c.fxWet=a.fxWet.load(std::memory_order_relaxed);
    c.fxParameter=a.fxParameter.load(std::memory_order_relaxed);
    c.rollQuarterBeatFrames=a.rollQuarterBeatFrames.load(std::memory_order_relaxed);
    c.enabled=a.enabled.load(std::memory_order_relaxed);
    return c;
}

float AudioMixerCore::processDeckSample(float x, DeckDsp &d, std::size_t channel, const DeckControls &c) noexcept
{
    if (!c.enabled) return 0.0f;
    auto &low = d.low[channel];
    auto &mid = d.mid[channel];
    auto &high = d.high[channel];
    auto &lowPass = d.lowPass[channel];
    auto &highPass = d.highPass[channel];
    if (d.lastLowDb[channel] != c.lowDb) { makeLowShelf(low,sampleRate_,120.0,c.lowDb); d.lastLowDb[channel]=c.lowDb; }
    if (d.lastMidDb[channel] != c.midDb) { makePeaking(mid,sampleRate_,1000.0,c.midDb,0.8); d.lastMidDb[channel]=c.midDb; }
    if (d.lastHighDb[channel] != c.highDb) { makeHighShelf(high,sampleRate_,8000.0,c.highDb); d.lastHighDb[channel]=c.highDb; }
    if (d.lastFilter[channel] != c.filter) {
        if (c.filter < -0.001f) {
            const double cutoff = 200.0 * std::pow(90.0, static_cast<double>(c.filter) + 1.0);
            makeLowPass(lowPass, sampleRate_, std::min(cutoff, sampleRate_ * 0.45), 0.707);
        } else if (c.filter > 0.001f) {
            const double cutoff = 30.0 * std::pow(600.0, static_cast<double>(c.filter));
            makeHighPass(highPass, sampleRate_, std::min(cutoff, sampleRate_ * 0.45), 0.707);
        }
        d.lastFilter[channel]=c.filter;
    }
    x=low.run(x); x=mid.run(x); x=high.run(x);
    if (c.filter < -0.001f) x=lowPass.run(x);
    else if (c.filter > 0.001f) x=highPass.run(x);

    // Four real-time FX algorithms. All delay storage is preallocated;
    // this path performs no allocation or locking in the audio callback.
    const std::size_t write = d.echoIndex[channel];
    auto &line = d.echoDelay[channel];
    const int fx = c.fxType;
    const float wet = (c.fxType == 1) ? std::max(c.fxWet, 0.5f) : c.fxWet;
    const float parameter = c.fxParameter;
    if (fx == 1 || c.echo > 0.001f) { // Echo
        constexpr std::size_t echoTapFrames = 12000; // 250 ms at 48 kHz
        const std::size_t tap = (write + DeckDsp::EchoDelayFrames - echoTapFrames) % DeckDsp::EchoDelayFrames;
        const float delayed = line[tap];
        line[write] = x + delayed * (0.15f + parameter * 0.65f);
        x += delayed * std::max(wet, c.echo);
    } else if (fx == 2) { // Reverb: two incommensurate taps with a damped tail
        const std::size_t tapA = (write + DeckDsp::EchoDelayFrames - 3840) % DeckDsp::EchoDelayFrames;
        const std::size_t tapB = (write + DeckDsp::EchoDelayFrames - 5472) % DeckDsp::EchoDelayFrames;
        const float tail = (line[tapA] + line[tapB]) * 0.5f;
        line[write] = x + tail * (0.35f + parameter * 0.45f);
        x = x * (1.0f - wet * 0.55f) + tail * wet;
    } else if (fx == 3) { // Flanger: modulated short delay
        double &phase = d.fxPhase[channel];
        phase += (2.0 * 3.14159265358979323846) *
                 (0.08 + parameter * 0.65) / sampleRate_;
        if (phase >= 2.0 * 3.14159265358979323846)
            phase -= 2.0 * 3.14159265358979323846;
        const std::size_t delay = static_cast<std::size_t>(360.0 + 240.0 * (0.5 + 0.5 * std::sin(phase)));
        const float delayed = line[(write + DeckDsp::EchoDelayFrames - delay) % DeckDsp::EchoDelayFrames];
        line[write] = x + delayed * (0.08f + parameter * 0.25f);
        x += delayed * wet * 0.7f;
    } else if (fx == 4) { // Phaser: four cascaded all-pass stages
        const float coefficient = 0.25f + parameter * 0.65f;
        float phased = x;
        auto &states = d.phaserState[channel];
        for (std::size_t stage = 0; stage < states.size(); ++stage) {
            const float allPass = -coefficient * phased + states[stage];
            states[stage] = phased + coefficient * allPass;
            phased = allPass;
        }
        line[write] = x;
        x = x * (1.0f - wet) + phased * wet;
    } else if (fx == 5) { // Quarter-beat roll: per-deck BPM/pitch locked, smoothed to avoid clicks.
        float &delayFrames = d.smoothedRollDelay[channel];
        delayFrames += (c.rollQuarterBeatFrames - delayFrames) * 0.0025f;
        const float boundedDelay = clamp(delayFrames, 1.0f, static_cast<float>(DeckDsp::EchoDelayFrames - 2));
        const double readPosition = static_cast<double>(write) - static_cast<double>(boundedDelay);
        const auto tap0 = static_cast<std::size_t>(static_cast<std::int64_t>(std::floor(readPosition)) +
            static_cast<std::int64_t>(DeckDsp::EchoDelayFrames) * 2) % DeckDsp::EchoDelayFrames;
        const auto tap1 = (tap0 + 1) % DeckDsp::EchoDelayFrames;
        const float fraction = static_cast<float>(readPosition - std::floor(readPosition));
        const float repeated = line[tap0] + (line[tap1] - line[tap0]) * fraction;
        line[write] = x + repeated * (0.72f + parameter * 0.20f);
        x = x * (1.0f - wet) + repeated * wet;
    } else {
        line[write] = 0.0f;
    }
    d.echoIndex[channel] = (write + 1) % DeckDsp::EchoDelayFrames;
    return x*c.gain;
}

void AudioMixerCore::process(const float *a, const float *b, float *out, std::size_t frames,
                             float *cueOutput, bool cueDeckA, bool cueDeckB) noexcept
{
    if (!out) return;
    const auto ca=readControls(controls_[0]), cb=readControls(controls_[1]);
    const float x=crossfader_.load(std::memory_order_relaxed);
    const float master=masterGain_.load(std::memory_order_relaxed);
    const float cueMix=cueMix_.load(std::memory_order_relaxed);
    const float cueGain=cueGain_.load(std::memory_order_relaxed);
    // Constant-power crossfade: centre is approximately -3 dB per deck.
    const float gainA=std::cos(x*static_cast<float>(pi/2.0))*master;
    const float gainB=std::sin(x*static_cast<float>(pi/2.0))*master;
    for (std::size_t i=0; i<frames*2; ++i) {
        const float sa=a ? processDeckSample(a[i],dsp_[0],i & 1U,ca) : 0.0f;
        const float sb=b ? processDeckSample(b[i],dsp_[1],i & 1U,cb) : 0.0f;
        out[i]=clamp(sa*gainA+sb*gainB,-1.0f,1.0f);
        if (cueOutput) {
            const float cueOnly = (cueDeckA ? sa : 0.0f) + (cueDeckB ? sb : 0.0f);
            cueOutput[i] = clamp(((1.0f - cueMix) * cueOnly + cueMix * out[i]) * cueGain, -1.0f, 1.0f);
        }
    }
}
