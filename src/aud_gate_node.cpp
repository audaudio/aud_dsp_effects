// @license
// Copyright (c) Audanika. All Rights Reserved.
//
// Use of this source code is governed by terms that can be
// found in the LICENSE file in the root of this package.

#include "aud_gate_node.hpp"

#include <algorithm>
#include <cmath>

namespace aud_effects {

// ############################################################################
// AudGateNode

AudGateNode::AudGateNode(const AudNodeDescriptor*, const AudHostApi* host)
    : AudEffectNode(kGateParams, AUD_GATE_NUM_PARAMS), reporter_(host) {}

int32_t AudGateNode::allocate(const AudPrepareInfo&, uint32_t, uint32_t) {
  return AUD_OK;
}

void AudGateNode::clear() {
  open_ = false;
  quiet_ = 0;
  closed_ = 1.0;
}

void AudGateNode::renderFrames(const AudProcessContext&, const AudAudioBus& in,
                               const AudAudioBus& out, uint32_t offset,
                               uint32_t frames) {
  if (out.num_channels < 2) return;
  const float* inLeft = nullptr;
  const float* inRight = nullptr;
  inputPair(in, offset, inLeft, inRight);
  float* outLeft = out.channels[0] + offset;
  float* outRight = out.channels[1] + offset;
  for (uint32_t start = 0; start < frames; start += kControlFrames) {
    const uint32_t end = std::min(frames, start + kControlFrames);
    const uint32_t count = end - start;
    const double threshold = paramAt(AUD_GATE_PARAM_THRESHOLD, start);
    const double opens = decibelsToGain(threshold);
    const double closes = decibelsToGain(threshold - kGateHysteresis);
    const double range0 = paramAt(AUD_GATE_PARAM_RANGE, start);
    const double range1 = paramAt(AUD_GATE_PARAM_RANGE, end);
    const double opening =
        1.0 / (paramAt(AUD_GATE_PARAM_ATTACK, start) * sampleRate());
    const double closing =
        1.0 / (paramAt(AUD_GATE_PARAM_RELEASE, start) * sampleRate());
    const uint32_t hold = static_cast<uint32_t>(
        std::lround(paramAt(AUD_GATE_PARAM_HOLD, start) * sampleRate()));
    for (uint32_t i = 0; i < count; ++i) {
      // Both inputs are read before the outputs, which may alias them.
      const float left = inLeft[start + i];
      const float right = inRight[start + i];
      const double level = linkedLevel(left, right);
      if (level >= opens) {
        open_ = true;
        quiet_ = 0;
      } else if (open_) {
        quiet_ = level >= closes ? 0 : quiet_ + 1;
        if (quiet_ > hold) {
          open_ = false;
          quiet_ = 0;
        }
      }
      closed_ = open_ ? std::max(0.0, closed_ - opening)
                      : std::min(1.0, closed_ + closing);
      const double reduction =
          closed_ * (range0 + (range1 - range0) * i / count);
      if (reduction != reduction_) {
        reduction_ = reduction;
        gain_ = decibelsToGain(-reduction);
      }
      reporter_.note(reduction);
      outLeft[start + i] = flush(static_cast<float>(left * gain_));
      outRight[start + i] = flush(static_cast<float>(right * gain_));
    }
  }
}

void AudGateNode::endBlock(uint32_t frames) {
  reporter_.endBlock(this, targetOf(AUD_GATE_PARAM_INTERVAL), frames,
                     sampleRate());
}

// ############################################################################
// The node type

namespace {

const AudNodeVTable kVTable = effectVTable<AudGateNode>();

const AudNodeDescriptor kDescriptor = effectDescriptor(
    AUD_DSP_EFFECTS_GATE_TYPE_ID, "Gate", kCapabilities, kStereoInputs,
    kStereoOutputs, AUD_GATE_NUM_PARAMS, kGateParams, &kVTable);

}  // namespace

const AudNodeDescriptor& gateDescriptor() { return kDescriptor; }

}  // namespace aud_effects
