// @license
// Copyright (c) Audanika. All Rights Reserved.
//
// Use of this source code is governed by terms that can be
// found in the LICENSE file in the root of this package.

// aud.effects.utility: what a channel needs before its effects - a gain, the
// polarity of each side, the stereo width, a low cut and a high cut, in this
// order. With its defaults the output is the input, bit for bit.

#ifndef AUD_UTILITY_NODE_HPP
#define AUD_UTILITY_NODE_HPP

#include <cstdint>

#include "aud_dsp_effects.h"
#include "aud_effects_filter.hpp"
#include "aud_effects_node.hpp"

namespace aud_effects {

// The parameters of the node by index (AUD_UTILITY_PARAM_*): their ranges
// and defaults hold here and nowhere else.
constexpr AudParamDescriptor kUtilityParams[AUD_UTILITY_NUM_PARAMS] = {
    {sizeof(AudParamDescriptor), "gain", "Gain", "dB", -24.0f, 24.0f, 0.0f,
     kRamped, 0, 0},
    {sizeof(AudParamDescriptor), "invert_left", "Invert left", "", 0.0f, 1.0f,
     0.0f, kBoolean, 0, 0},
    {sizeof(AudParamDescriptor), "invert_right", "Invert right", "", 0.0f, 1.0f,
     0.0f, kBoolean, 0, 0},
    {sizeof(AudParamDescriptor), "width", "Width", "", 0.0f, 2.0f, 1.0f,
     kRamped, 0, 0},
    {sizeof(AudParamDescriptor), "low_cut_on", "Low cut on", "", 0.0f, 1.0f,
     0.0f, kBoolean, 0, 0},
    {sizeof(AudParamDescriptor), "low_cut", "Low cut", "Hz", 20.0f, 20000.0f,
     80.0f, kRamped, 0, 0},
    {sizeof(AudParamDescriptor), "low_cut_slope", "Low cut slope", "", 0.0f,
     1.0f, 0.0f, kStepped, 2, 0},
    {sizeof(AudParamDescriptor), "high_cut_on", "High cut on", "", 0.0f, 1.0f,
     0.0f, kBoolean, 0, 0},
    {sizeof(AudParamDescriptor), "high_cut", "High cut", "Hz", 20.0f, 20000.0f,
     18000.0f, kRamped, 0, 0},
    {sizeof(AudParamDescriptor), "high_cut_slope", "High cut slope", "", 0.0f,
     1.0f, 0.0f, kStepped, 2, 0},
    kBypassParam,
};

// One instance of aud.effects.utility.
class AudUtilityNode : public AudEffectNode {
 public:
  // Creates a node with the parameters at their defaults.
  AudUtilityNode(const AudNodeDescriptor* descriptor, const AudHostApi* host);

 protected:
  int32_t allocate(const AudPrepareInfo& info, uint32_t inputs,
                   uint32_t outputs) override;
  void clear() override;
  void renderFrames(const AudProcessContext& context, const AudAudioBus& in,
                    const AudAudioBus& out, uint32_t offset,
                    uint32_t frames) override;
  uint32_t computeTail() const override;

 private:
  // Turns the polarity of a side towards `inverted` over the frames of a
  // fade.
  struct Polarity {
    uint32_t place = 0;
    void apply(bool inverted, const float* shares, uint32_t fade,
               double* samples, uint32_t frames);
  };

  AudFilterSetting lowCut(uint32_t i) const;
  AudFilterSetting highCut(uint32_t i) const;

  AudDecibels gain_;
  AudDecibels gainEnd_;
  Polarity left_;
  Polarity right_;
  bool snap_ = true;  // the next frame takes its polarity without a fade
  AudFilterStage lowCut_;
  AudFilterStage highCut_;
};

}  // namespace aud_effects

#endif  // AUD_UTILITY_NODE_HPP
