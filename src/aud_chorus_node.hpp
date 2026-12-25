// @license
// Copyright (c) Audanika. All Rights Reserved.
//
// Use of this source code is governed by terms that can be
// found in the LICENSE file in the root of this package.

// aud.effects.chorus: DunneAudioKit's ModulatedDelay as a chorus (MIT,
// Copyright (c) 2021 AudioKit) from src/third_party/dunne_audio_kit, with its
// ranges and defaults. A delay per side swings around 14 ms by up to 10 ms;
// the sides are a quarter of a period apart, which makes a mono input wide.
//
// The depth glides with a time constant of 50 ms, so that a jump of it moves
// the read position like a tape instead of clicking; the rate changes the
// speed of the swing, never its place; the feedback and the mix follow their
// ramps per frame.

#ifndef AUD_CHORUS_NODE_HPP
#define AUD_CHORUS_NODE_HPP

#include <cstdint>
#include <memory>

#include "ModulatedDelay.h"
#include "ModulatedDelay_Defines.h"
#include "aud_dsp_effects.h"
#include "aud_effects_node.hpp"

namespace aud_effects {

// The parameters of the node by index (AUD_CHORUS_PARAM_*): their ranges and
// defaults are those of the vendored chorus.
constexpr AudParamDescriptor kChorusParams[AUD_CHORUS_NUM_PARAMS] = {
    {sizeof(AudParamDescriptor), "rate", "Rate", "Hz", kChorusMinModFreqHz,
     kChorusMaxModFreqHz, kChorusDefaultModFreqHz, kRamped, 0, 0},
    {sizeof(AudParamDescriptor), "depth", "Depth", "", kChorusMinDepth,
     kChorusMaxDepth, kChorusDefaultDepth, kRamped, 0, 0},
    {sizeof(AudParamDescriptor), "feedback", "Feedback", "",
     kChorusMinFeedback, kChorusMaxFeedback, kChorusDefaultFeedback, kRamped,
     0, 0},
    {sizeof(AudParamDescriptor), "mix", "Mix", "", kChorusMinDryWetMix,
     kChorusMaxDryWetMix, kChorusDefaultMix, kRamped, 0, 0},
    kBypassParam,
};

// The time constant of the glide of the depth in seconds.
constexpr double kDepthGlideSeconds = 0.05;

// One instance of aud.effects.chorus.
class AudChorusNode : public AudEffectNode {
 public:
  // Creates a node with the parameters at their defaults.
  AudChorusNode(const AudNodeDescriptor* descriptor, const AudHostApi* host);

 protected:
  int32_t allocate(const AudPrepareInfo& info, uint32_t inputs,
                   uint32_t outputs) override;
  void clear() override;
  void renderFrames(const AudProcessContext& context, const AudAudioBus& in,
                    const AudAudioBus& out, uint32_t offset,
                    uint32_t frames) override;
  uint32_t computeTail() const override;

 private:
  std::unique_ptr<ModulatedDelay> delay_;
  AudSmoother depth_;
  bool snap_ = true;  // the next frame takes its depth without a glide
};

}  // namespace aud_effects

#endif  // AUD_CHORUS_NODE_HPP
