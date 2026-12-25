// @license
// Copyright (c) Audanika. All Rights Reserved.
//
// Use of this source code is governed by terms that can be
// found in the LICENSE file in the root of this package.

// aud.effects.saturation: a saturation of Audanika's own, the hyperbolic
// tangent at four times the sample rate, which rounds off what is loud and
// adds odd harmonics.
//
// The filters around the curve delay by 30 frames; the node reports them and
// delays its dry signal alike, so that a mix does not comb.

#ifndef AUD_SATURATION_NODE_HPP
#define AUD_SATURATION_NODE_HPP

#include <cstdint>

#include "aud_dsp_effects.h"
#include "aud_effects_node.hpp"
#include "aud_oversampler.hpp"

namespace aud_effects {

// The parameters of the node by index (AUD_SATURATION_PARAM_*): their ranges
// and defaults hold here and nowhere else.
constexpr AudParamDescriptor kSaturationParams[AUD_SATURATION_NUM_PARAMS] = {
    {sizeof(AudParamDescriptor), "drive", "Drive", "dB", 0.0f, 24.0f, 6.0f,
     kRamped, 0, 0},
    {sizeof(AudParamDescriptor), "output", "Output", "dB", -24.0f, 24.0f, 0.0f,
     kRamped, 0, 0},
    {sizeof(AudParamDescriptor), "mix", "Mix", "", 0.0f, 1.0f, 1.0f, kRamped, 0,
     0},
    kBypassParam,
};

// One instance of aud.effects.saturation.
class AudSaturationNode : public AudEffectNode {
 public:
  // Creates a node with the parameters at their defaults.
  AudSaturationNode(const AudNodeDescriptor* descriptor,
                    const AudHostApi* host);

 protected:
  int32_t allocate(const AudPrepareInfo& info, uint32_t inputs,
                   uint32_t outputs) override;
  uint32_t latencyAt(double sampleRate) const override;
  void clear() override;
  void renderFrames(const AudProcessContext& context, const AudAudioBus& in,
                    const AudAudioBus& out, uint32_t offset,
                    uint32_t frames) override;
  uint32_t computeTail() const override;

 private:
  AudOversamplerTaps taps_;
  AudOversampler sides_[2];
  AudDecibels drive_;
  AudDecibels driveEnd_;
  AudDecibels output_;
  AudDecibels outputEnd_;
};

}  // namespace aud_effects

#endif  // AUD_SATURATION_NODE_HPP
