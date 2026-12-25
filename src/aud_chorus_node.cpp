// @license
// Copyright (c) Audanika. All Rights Reserved.
//
// Use of this source code is governed by terms that can be
// found in the LICENSE file in the root of this package.

#include "aud_chorus_node.hpp"

#include <algorithm>
#include <cmath>

namespace aud_effects {

// ############################################################################
// AudChorusNode

AudChorusNode::AudChorusNode(const AudNodeDescriptor*, const AudHostApi*)
    : AudEffectNode(kChorusParams, AUD_CHORUS_NUM_PARAMS) {}

int32_t AudChorusNode::allocate(const AudPrepareInfo& info, uint32_t,
                                uint32_t) {
  auto fresh = std::make_unique<ModulatedDelay>(kChorus);
  fresh->init(2, info.sample_rate);
  delay_.swap(fresh);
  depth_.setTime(kDepthGlideSeconds, info.sample_rate);
  return AUD_OK;
}

void AudChorusNode::clear() {
  if (delay_) delay_->clear();
  snap_ = true;
}

void AudChorusNode::renderFrames(const AudProcessContext&,
                                 const AudAudioBus& in, const AudAudioBus& out,
                                 uint32_t offset, uint32_t frames) {
  if (out.num_channels < 2 || !delay_) return;
  const float* inLeft = nullptr;
  const float* inRight = nullptr;
  inputPair(in, offset, inLeft, inRight);
  float* outLeft = out.channels[0] + offset;
  float* outRight = out.channels[1] + offset;
  if (snap_) {
    depth_.reset(paramAt(AUD_CHORUS_PARAM_DEPTH, 0));
    snap_ = false;
  }
  for (uint32_t i = 0; i < frames; ++i) {
    // Both inputs are read before the outputs, which may alias them; the
    // feedback would keep what is no number.
    const float dryLeft = std::isfinite(inLeft[i]) ? inLeft[i] : 0.0f;
    const float dryRight = std::isfinite(inRight[i]) ? inRight[i] : 0.0f;
    const float feedback = paramAt(AUD_CHORUS_PARAM_FEEDBACK, i);
    delay_->setModFrequencyHz(paramAt(AUD_CHORUS_PARAM_RATE, i));
    delay_->setModDepthFraction(static_cast<float>(
        depth_.next(paramAt(AUD_CHORUS_PARAM_DEPTH, i))));
    delay_->setLeftFeedback(feedback);
    delay_->setRightFeedback(feedback);
    delay_->setDryWetMix(paramAt(AUD_CHORUS_PARAM_MIX, i));
    float left = 0.0f;
    float right = 0.0f;
    delay_->renderFrame(dryLeft, dryRight, left, right);
    outLeft[i] = flush(left);
    outRight[i] = flush(right);
  }
}

// Until the echoes have decayed by 60 dB, each as late as the longest delay
// of the swing.
uint32_t AudChorusNode::computeTail() const {
  constexpr double kMiddle = 0.0005 * (kChorusMinDelayMs + kChorusMaxDelayMs);
  constexpr double kSwing = 0.0005 * (kChorusMaxDelayMs - kChorusMinDelayMs);
  const double depth =
      std::max<double>(targetOf(AUD_CHORUS_PARAM_DEPTH), depth_.value());
  const double feedback = targetOf(AUD_CHORUS_PARAM_FEEDBACK);
  const double repeats =
      feedback > 0 ? std::ceil(std::log(0.001) / std::log(feedback)) : 0.0;
  const double longest = (kMiddle + kSwing * depth) * sampleRate() + 1.0;
  return tailFrames(longest * (1.0 + repeats), sampleRate());
}

// ############################################################################
// The node type

namespace {

const AudNodeVTable kVTable = effectVTable<AudChorusNode>();

const AudNodeDescriptor kDescriptor = effectDescriptor(
    AUD_DSP_EFFECTS_CHORUS_TYPE_ID, "Chorus", kCapabilities, kStereoInputs,
    kStereoOutputs, AUD_CHORUS_NUM_PARAMS, kChorusParams, &kVTable);

}  // namespace

const AudNodeDescriptor& chorusDescriptor() { return kDescriptor; }

}  // namespace aud_effects
