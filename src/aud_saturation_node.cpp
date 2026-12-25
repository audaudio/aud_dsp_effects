// @license
// Copyright (c) Audanika. All Rights Reserved.
//
// Use of this source code is governed by terms that can be
// found in the LICENSE file in the root of this package.

#include "aud_saturation_node.hpp"

#include <algorithm>
#include <cmath>

namespace aud_effects {

// ############################################################################
// AudSaturationNode

AudSaturationNode::AudSaturationNode(const AudNodeDescriptor*,
                                     const AudHostApi*)
    : AudEffectNode(kSaturationParams, AUD_SATURATION_NUM_PARAMS) {}

int32_t AudSaturationNode::allocate(const AudPrepareInfo&, uint32_t,
                                    uint32_t) {
  return AUD_OK;
}

uint32_t AudSaturationNode::latencyAt(double) const {
  return kOversamplerLatency;
}

void AudSaturationNode::clear() {
  for (AudOversampler& side : sides_) side.clear();
}

void AudSaturationNode::renderFrames(const AudProcessContext&,
                                     const AudAudioBus& in,
                                     const AudAudioBus& out, uint32_t offset,
                                     uint32_t frames) {
  if (out.num_channels < 2) return;
  const float* inputs[2] = {nullptr, nullptr};
  inputPair(in, offset, inputs[0], inputs[1]);
  for (uint32_t start = 0; start < frames; start += kControlFrames) {
    const uint32_t end = std::min(frames, start + kControlFrames);
    const uint32_t count = end - start;
    const float span = static_cast<float>(count);
    const float drive0 = drive_.of(paramAt(AUD_SATURATION_PARAM_DRIVE, start));
    const float drive1 = driveEnd_.of(paramAt(AUD_SATURATION_PARAM_DRIVE, end));
    const float output0 =
        output_.of(paramAt(AUD_SATURATION_PARAM_OUTPUT, start));
    const float output1 =
        outputEnd_.of(paramAt(AUD_SATURATION_PARAM_OUTPUT, end));
    // Both inputs are read before the outputs, which may alias them.
    float wet[2][kControlFrames];
    float dry[2][kControlFrames];
    for (uint32_t side = 0; side < 2; ++side) {
      const float* source = inputs[side] + start;
      for (uint32_t i = 0; i < count; ++i) {
        // A filter would keep what is no number.
        dry[side][i] = std::isfinite(source[i]) ? source[i] : 0.0f;
      }
    }
    for (uint32_t side = 0; side < 2; ++side) {
      sides_[side].process(
          taps_, dry[side], dry[side], wet[side], count,
          [&](float x, uint32_t i) {
            const float t = static_cast<float>(i) / span;
            return std::tanh(x * (drive0 + (drive1 - drive0) * t));
          });
      float* target = out.channels[side] + offset + start;
      for (uint32_t i = 0; i < count; ++i) {
        const float t = static_cast<float>(i) / span;
        const float mix = paramAt(AUD_SATURATION_PARAM_MIX, start + i);
        const float output = output0 + (output1 - output0) * t;
        target[i] =
            flush((1.0f - mix) * dry[side][i] + mix * output * wet[side][i]);
      }
    }
  }
}

uint32_t AudSaturationNode::computeTail() const { return kOversamplerTail; }

// ############################################################################
// The node type

namespace {

const AudNodeVTable kVTable = effectVTable<AudSaturationNode>();

const AudNodeDescriptor kDescriptor = effectDescriptor(
    AUD_DSP_EFFECTS_SATURATION_TYPE_ID, "Saturation",
    kCapabilities | AUD_NODE_CAP_LATENCY, kStereoInputs, kStereoOutputs,
    AUD_SATURATION_NUM_PARAMS, kSaturationParams, &kVTable);

}  // namespace

const AudNodeDescriptor& saturationDescriptor() { return kDescriptor; }

}  // namespace aud_effects
