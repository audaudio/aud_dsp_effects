// @license
// Copyright (c) Audanika. All Rights Reserved.
//
// Use of this source code is governed by terms that can be
// found in the LICENSE file in the root of this package.

#include "aud_compressor_node.hpp"

#include <algorithm>
#include <cmath>

namespace aud_effects {

// ############################################################################
// AudCompressorNode

AudCompressorNode::AudCompressorNode(const AudNodeDescriptor*,
                                     const AudHostApi* host)
    : AudEffectNode(kCompressorParams, AUD_COMPRESSOR_NUM_PARAMS),
      reporter_(host) {}

double AudCompressorNode::Follower::of(float value, double sampleRate) {
  if (value != seconds) {
    seconds = value;
    factor = followerFactor(value, sampleRate);
  }
  return factor;
}

int32_t AudCompressorNode::allocate(const AudPrepareInfo&, uint32_t,
                                    uint32_t) {
  // The factors belong to the old rate.
  attack_ = Follower{};
  release_ = Follower{};
  return AUD_OK;
}

void AudCompressorNode::clear() {
  held_ = 0;
  reduction_ = 0;
}

void AudCompressorNode::renderFrames(const AudProcessContext&,
                                     const AudAudioBus& in,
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
    AudCompressorCurve curve;
    curve.threshold = paramAt(AUD_COMPRESSOR_PARAM_THRESHOLD, start);
    curve.slope = 1.0 - 1.0 / paramAt(AUD_COMPRESSOR_PARAM_RATIO, start);
    curve.knee = paramAt(AUD_COMPRESSOR_PARAM_KNEE, start);
    // Below this magnitude the curve asks for nothing: no logarithm.
    const double quiet = decibelsToGain(curve.threshold - 0.5 * curve.knee);
    const double attack = attack_.of(
        paramAt(AUD_COMPRESSOR_PARAM_ATTACK, start), sampleRate());
    const double release = release_.of(
        paramAt(AUD_COMPRESSOR_PARAM_RELEASE, start), sampleRate());
    const double makeup0 =
        makeup_.of(paramAt(AUD_COMPRESSOR_PARAM_MAKEUP, start));
    const double makeup1 =
        makeupEnd_.of(paramAt(AUD_COMPRESSOR_PARAM_MAKEUP, end));
    for (uint32_t i = 0; i < count; ++i) {
      // Both inputs are read before the outputs, which may alias them.
      const float left = inLeft[start + i];
      const float right = inRight[start + i];
      const double level = linkedLevel(left, right);
      const double wanted =
          level > quiet ? curve.reduction(levelToDecibels(level)) : 0.0;
      held_ = std::max(wanted, release * held_ + (1.0 - release) * wanted);
      reduction_ = attack * reduction_ + (1.0 - attack) * held_;
      // Far below what is heard: nothing is left to calculate.
      if (held_ < 1e-9) held_ = 0;
      if (reduction_ < 1e-9) reduction_ = 0;
      reporter_.note(reduction_);
      const double makeup = makeup0 + (makeup1 - makeup0) * i / count;
      const double wet =
          reduction_ > 0 ? makeup * decibelsToGain(-reduction_) : makeup;
      const double mix = paramAt(AUD_COMPRESSOR_PARAM_MIX, start + i);
      const double gain = 1.0 + mix * (wet - 1.0);
      outLeft[start + i] = flush(static_cast<float>(left * gain));
      outRight[start + i] = flush(static_cast<float>(right * gain));
    }
  }
}

void AudCompressorNode::endBlock(uint32_t frames) {
  reporter_.endBlock(this, targetOf(AUD_COMPRESSOR_PARAM_INTERVAL), frames,
                     sampleRate());
}

// ############################################################################
// The node type

namespace {

const AudNodeVTable kVTable = effectVTable<AudCompressorNode>();

const AudNodeDescriptor kDescriptor = effectDescriptor(
    AUD_DSP_EFFECTS_COMPRESSOR_TYPE_ID, "Compressor", kCapabilities,
    kStereoInputs, kStereoOutputs, AUD_COMPRESSOR_NUM_PARAMS,
    kCompressorParams, &kVTable);

}  // namespace

const AudNodeDescriptor& compressorDescriptor() { return kDescriptor; }

}  // namespace aud_effects
