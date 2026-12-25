// @license
// Copyright (c) Audanika. All Rights Reserved.
//
// Use of this source code is governed by terms that can be
// found in the LICENSE file in the root of this package.

// aud.effects.gate: a gate of Audanika's own. It opens as soon as the louder
// side reaches the threshold and closes once both sides stayed 4 dB below it
// for the hold time; the gain moves in a straight line in dB between 0 and
// -range. Both sides get the same gain.

#ifndef AUD_GATE_NODE_HPP
#define AUD_GATE_NODE_HPP

#include <cstdint>

#include "aud_dsp_effects.h"
#include "aud_dynamics.hpp"
#include "aud_effects_node.hpp"

namespace aud_effects {

// How far below the threshold the gate closes, in dB, so that a level around
// the threshold does not make it chatter.
constexpr double kGateHysteresis = 4.0;

// The parameters of the node by index (AUD_GATE_PARAM_*): their ranges and
// defaults hold here and nowhere else.
constexpr AudParamDescriptor kGateParams[AUD_GATE_NUM_PARAMS] = {
    {sizeof(AudParamDescriptor), "threshold", "Threshold", "dB", -80.0f, 0.0f,
     -40.0f, kRamped, 0, 0},
    {sizeof(AudParamDescriptor), "range", "Range", "dB", 0.0f, 80.0f, 80.0f,
     kRamped, 0, 0},
    {sizeof(AudParamDescriptor), "attack", "Attack", "s", 0.0001f, 0.1f, 0.001f,
     kRamped, 0, 0},
    {sizeof(AudParamDescriptor), "hold", "Hold", "s", 0.0f, 2.0f, 0.05f,
     kRamped, 0, 0},
    {sizeof(AudParamDescriptor), "release", "Release", "s", 0.005f, 2.0f, 0.1f,
     kRamped, 0, 0},
    kIntervalParam,
    kBypassParam,
};

// One instance of aud.effects.gate.
class AudGateNode : public AudEffectNode {
 public:
  // Creates a node with the parameters at their defaults.
  AudGateNode(const AudNodeDescriptor* descriptor, const AudHostApi* host);

 protected:
  int32_t allocate(const AudPrepareInfo& info, uint32_t inputs,
                   uint32_t outputs) override;
  void clear() override;
  void renderFrames(const AudProcessContext& context, const AudAudioBus& in,
                    const AudAudioBus& out, uint32_t offset,
                    uint32_t frames) override;
  void endBlock(uint32_t frames) override;

 private:
  bool open_ = false;
  uint32_t quiet_ = 0;    // frames below the closing level while it is open
  double closed_ = 1.0;   // the share of the range that is taken away
  double reduction_ = 0;  // in dB, what gain_ belongs to
  double gain_ = 1.0;
  AudReductionReporter reporter_;
};

}  // namespace aud_effects

#endif  // AUD_GATE_NODE_HPP
