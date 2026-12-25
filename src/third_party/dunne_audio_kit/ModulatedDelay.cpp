// Copyright AudioKit. All Rights Reserved.
//
// Modified by Audanika for aud_dsp_effects: see ModulatedDelay.h -
// renderFrame() renders one frame and Render() runs on it, clear() forgets
// the signal, the frequency is kept, and the delay lines hold the longest
// delay.

#include "ModulatedDelay.h"
#include "ModulatedDelay_Defines.h"

#include "AdjustableDelayLine.h"
#include "FunctionTable.h"

struct ModulatedDelay::InternalData
{
    DunneCore::AdjustableDelayLine leftDelayLine, rightDelayLine;
    DunneCore::FunctionTableOscillator modOscillator;
};

ModulatedDelay::ModulatedDelay(ModulatedDelayType type)
: modFreqHz(1.0f)
, modDepthFraction(0.0f)
, dryWetMix(kChorusDefaultMix)
, effectType(type), data(new InternalData)
{
}

ModulatedDelay::~ModulatedDelay()
{
    deinit();
}

void ModulatedDelay::init(int channelCount, double sampleRate)
{
    minDelayMs = kChorusMinDelayMs;
    maxDelayMs = kChorusMaxDelayMs;
    data->modOscillator.init(sampleRate, modFreqHz);
    switch (effectType) {
        case kFlanger:
            minDelayMs = kFlangerMinDelayMs;
            maxDelayMs = kFlangerMaxDelayMs;
            data->modOscillator.waveTable.triangle();
            break;
        case kChorus:
        default:
            data->modOscillator.waveTable.sinusoid();
            break;
    }
    delayRangeMs = 0.5f * (maxDelayMs - minDelayMs);
    midDelayMs = 0.5f * (minDelayMs + maxDelayMs);
    // Room for the longest delay and the frame the interpolation reads next
    // to it.
    const double lineMs = maxDelayMs + 4.5 * 1000.0 / sampleRate;
    data->leftDelayLine.init(sampleRate, lineMs);
    data->rightDelayLine.init(sampleRate, lineMs);
    data->leftDelayLine.setDelayMs(minDelayMs);
    data->rightDelayLine.setDelayMs(minDelayMs);
}

void ModulatedDelay::deinit()
{
    data->leftDelayLine.deinit();
    data->rightDelayLine.deinit();
    data->modOscillator.deinit();
}

void ModulatedDelay::clear()
{
    data->leftDelayLine.clear();
    data->rightDelayLine.clear();
    data->modOscillator.reset();
}

void ModulatedDelay::setModFrequencyHz(float freq)
{
    if (freq == modFreqHz) return;
    modFreqHz = freq;
    data->modOscillator.setFrequency(freq);
}

void ModulatedDelay::setLeftFeedback(float feedback)
{
    data->leftDelayLine.setFeedback(feedback);
}

void ModulatedDelay::setRightFeedback(float feedback)
{
    data->rightDelayLine.setFeedback(feedback);
}

void ModulatedDelay::renderFrame(float inLeft, float inRight, float &outLeft, float &outRight)
{
    float modLeft, modRight;
    data->modOscillator.getSamples(&modLeft, &modRight);

    float leftDelayMs = midDelayMs + delayRangeMs * modDepthFraction * modLeft;
    float rightDelayMs = midDelayMs + delayRangeMs * modDepthFraction * modRight;
    switch (effectType) {
        case kFlanger:
            leftDelayMs = minDelayMs + delayRangeMs * modDepthFraction * (1.0f + modLeft);
            rightDelayMs = minDelayMs + delayRangeMs * modDepthFraction * (1.0f + modRight);
            break;

        case kChorus:
        default:
            break;
    }
    data->leftDelayLine.setDelayMs(leftDelayMs);
    data->rightDelayLine.setDelayMs(rightDelayMs);

    float dryFraction = 1.0f - dryWetMix;
    outLeft = dryFraction * inLeft + dryWetMix * data->leftDelayLine.push(inLeft);
    outRight = dryFraction * inRight + dryWetMix * data->rightDelayLine.push(inRight);
}

void ModulatedDelay::Render(unsigned channelCount, unsigned sampleCount,
                              float *inBuffers[], float *outBuffers[])
{
    const bool stereo = channelCount > 1;
    for (unsigned i = 0; i < sampleCount; i++)
    {
        const float inLeft = inBuffers[0][i];
        const float inRight = stereo ? inBuffers[1][i] : inLeft;
        float outLeft, outRight;
        renderFrame(inLeft, inRight, outLeft, outRight);
        outBuffers[0][i] = outLeft;
        if (stereo) outBuffers[1][i] = outRight;
    }
}
