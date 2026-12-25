// Copyright AudioKit. All Rights Reserved.
//
// Modified by Audanika for aud_dsp_effects: renderFrame() renders one frame
// from two input samples, so that a caller moves the depth, the feedback and
// the mix frame by frame and the outputs may lie in the inputs; Render() runs
// on it. clear() forgets the signal and starts the modulation again.
// setModFrequencyHz() keeps the frequency, which getModFrequencyHz() and
// init() read, where the original left it at 1 Hz; init() makes the delay
// lines longer than the longest delay, which the original cut short by a
// frame; the mix starts at a value. <memory> is included, not imported.

#ifdef __cplusplus
#pragma once

#include "ModulatedDelay_Typedefs.h"

#include <memory>

class ModulatedDelay
{
public:
    ModulatedDelay(ModulatedDelayType type);
    ~ModulatedDelay();
    
    void init(int channelCount, double sampleRate);
    void deinit();

    void clear();
    
    void setModFrequencyHz(float freq);
    float getModFrequencyHz() { return modFreqHz; }
    
    void setModDepthFraction(float fraction) { modDepthFraction = fraction; }
    float getModDepthFraction() { return modDepthFraction; }
    
    void setLeftFeedback(float feedback);
    void setRightFeedback(float feedback);
    
    void setDryWetMix(float mix) { dryWetMix = mix; }
        
    void renderFrame(float inLeft, float inRight, float &outLeft, float &outRight);
    void Render(unsigned channelCount, unsigned sampleCount, float *inBuffers[], float *outBuffers[]);
    
protected:
    float minDelayMs, maxDelayMs, midDelayMs, delayRangeMs;
    float modFreqHz, modDepthFraction, dryWetMix;
    ModulatedDelayType effectType;

    struct InternalData;
    std::unique_ptr<InternalData> data;
};

#endif
