// @license
// Copyright (c) Audanika. All Rights Reserved.
//
// Use of this source code is governed by terms that can be
// found in the LICENSE file in the root of this package.

#include "aud_utility_node.hpp"

#include <algorithm>

namespace aud_effects {

// ############################################################################
// AudUtilityNode

AudUtilityNode::AudUtilityNode(const AudNodeDescriptor*, const AudHostApi*)
    : AudEffectNode(kUtilityParams, AUD_UTILITY_NUM_PARAMS) {}

int32_t AudUtilityNode::allocate(const AudPrepareInfo&, uint32_t, uint32_t) {
  return AUD_OK;
}

void AudUtilityNode::clear() {
  lowCut_.clear();
  highCut_.clear();
  snap_ = true;
}

void AudUtilityNode::Polarity::apply(bool inverted, const float* shares,
                                     uint32_t fade, double* samples,
                                     uint32_t frames) {
  const uint32_t goal = inverted ? fade : 0;
  if (place == 0 && goal == 0) return;
  for (uint32_t i = 0; i < frames; ++i) {
    if (place < goal) ++place;
    if (place > goal) --place;
    samples[i] *= 1.0 - 2.0 * shares[place];
  }
}

AudFilterSetting AudUtilityNode::lowCut(uint32_t i) const {
  return cutSetting(targetOf(AUD_UTILITY_PARAM_LOW_CUT_ON) > 0.5f,
                    kFilterLowCut, paramAt(AUD_UTILITY_PARAM_LOW_CUT, i),
                    stepOf(AUD_UTILITY_PARAM_LOW_CUT_SLOPE) > 0);
}

AudFilterSetting AudUtilityNode::highCut(uint32_t i) const {
  return cutSetting(targetOf(AUD_UTILITY_PARAM_HIGH_CUT_ON) > 0.5f,
                    kFilterHighCut, paramAt(AUD_UTILITY_PARAM_HIGH_CUT, i),
                    stepOf(AUD_UTILITY_PARAM_HIGH_CUT_SLOPE) > 0);
}

void AudUtilityNode::renderFrames(const AudProcessContext&,
                                  const AudAudioBus& in, const AudAudioBus& out,
                                  uint32_t offset, uint32_t frames) {
  if (out.num_channels < 2) return;
  const float* inLeft = nullptr;
  const float* inRight = nullptr;
  inputPair(in, offset, inLeft, inRight);
  float* outLeft = out.channels[0] + offset;
  float* outRight = out.channels[1] + offset;
  const bool invertLeft = targetOf(AUD_UTILITY_PARAM_INVERT_LEFT) > 0.5f;
  const bool invertRight = targetOf(AUD_UTILITY_PARAM_INVERT_RIGHT) > 0.5f;
  if (snap_) {
    snap_ = false;
    left_.place = invertLeft ? fadeFrames() : 0;
    right_.place = invertRight ? fadeFrames() : 0;
  }
  double left[kControlFrames];
  double right[kControlFrames];
  for (uint32_t start = 0; start < frames; start += kControlFrames) {
    const uint32_t end = std::min(frames, start + kControlFrames);
    const uint32_t count = end - start;
    const double gain0 = gain_.of(paramAt(AUD_UTILITY_PARAM_GAIN, start));
    const double gain1 = gainEnd_.of(paramAt(AUD_UTILITY_PARAM_GAIN, end));
    // Both inputs are read before the outputs, which may alias them.
    for (uint32_t i = 0; i < count; ++i) {
      const double gain = gain0 + (gain1 - gain0) * i / count;
      left[i] = gain * inLeft[start + i];
      right[i] = gain * inRight[start + i];
    }
    left_.apply(invertLeft, shares(), fadeFrames(), left, count);
    right_.apply(invertRight, shares(), fadeFrames(), right, count);
    for (uint32_t i = 0; i < count; ++i) {
      const double width = paramAt(AUD_UTILITY_PARAM_WIDTH, start + i);
      if (width == 1.0) continue;
      const double middle = 0.5 * (left[i] + right[i]);
      const double side = 0.5 * (left[i] - right[i]) * width;
      left[i] = middle + side;
      right[i] = middle - side;
    }
    lowCut_.process(lowCut(end), sampleRate(), shares(), fadeFrames(), left,
                    right, count);
    highCut_.process(highCut(end), sampleRate(), shares(), fadeFrames(), left,
                     right, count);
    for (uint32_t i = 0; i < count; ++i) {
      outLeft[start + i] = flush(static_cast<float>(left[i]));
      outRight[start + i] = flush(static_cast<float>(right[i]));
    }
  }
}

// Until the cuts have rung out; without them nothing follows the input.
uint32_t AudUtilityNode::computeTail() const {
  constexpr uint32_t kTarget = 0xffffffffu;
  const double rate = sampleRate();
  return tailFrames(lowCut_.tail(lowCut(kTarget), rate) +
                        highCut_.tail(highCut(kTarget), rate),
                    rate);
}

// ############################################################################
// The node type

namespace {

const AudNodeVTable kVTable = effectVTable<AudUtilityNode>();

const AudNodeDescriptor kDescriptor = effectDescriptor(
    AUD_DSP_EFFECTS_UTILITY_TYPE_ID, "Utility", kCapabilities, kStereoInputs,
    kStereoOutputs, AUD_UTILITY_NUM_PARAMS, kUtilityParams, &kVTable);

}  // namespace

const AudNodeDescriptor& utilityDescriptor() { return kDescriptor; }

}  // namespace aud_effects
