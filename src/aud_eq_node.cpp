// @license
// Copyright (c) Audanika. All Rights Reserved.
//
// Use of this source code is governed by terms that can be
// found in the LICENSE file in the root of this package.

#include "aud_eq_node.hpp"

#include <algorithm>
#include <cmath>

namespace aud_effects {

// ############################################################################
// AudEqNode

AudEqNode::AudEqNode(const AudNodeDescriptor*, const AudHostApi*)
    : AudEffectNode(kEqParams, AUD_EQ_NUM_PARAMS) {}

int32_t AudEqNode::allocate(const AudPrepareInfo&, uint32_t, uint32_t) {
  return AUD_OK;
}

void AudEqNode::clear() {
  for (AudFilterStage& stage : stages_) stage.clear();
}

AudFilterSetting AudEqNode::settingAt(uint32_t band, uint32_t i) const {
  return eqSetting([&](uint32_t p) {
    return paramAt(band * AUD_EQ_PARAMS_PER_BAND + p, i);
  });
}

void AudEqNode::renderFrames(const AudProcessContext&, const AudAudioBus& in,
                             const AudAudioBus& out, uint32_t offset,
                             uint32_t frames) {
  if (out.num_channels < 2) return;
  const float* inLeft = nullptr;
  const float* inRight = nullptr;
  inputPair(in, offset, inLeft, inRight);
  float* outLeft = out.channels[0] + offset;
  float* outRight = out.channels[1] + offset;
  double left[kControlFrames];
  double right[kControlFrames];
  for (uint32_t start = 0; start < frames; start += kControlFrames) {
    const uint32_t end = std::min(frames, start + kControlFrames);
    const uint32_t count = end - start;
    // Both inputs are read before the outputs, which may alias them.
    std::copy(inLeft + start, inLeft + end, left);
    std::copy(inRight + start, inRight + end, right);
    for (uint32_t band = 0; band < AUD_EQ_NUM_BANDS; ++band) {
      stages_[band].process(settingAt(band, end), sampleRate(), shares(),
                            fadeFrames(), left, right, count);
    }
    for (uint32_t i = 0; i < count; ++i) {
      outLeft[start + i] = flush(static_cast<float>(left[i]));
      outRight[start + i] = flush(static_cast<float>(right[i]));
    }
  }
}

// Until every band that is on has rung out.
uint32_t AudEqNode::computeTail() const {
  double frames = 0;
  for (uint32_t band = 0; band < AUD_EQ_NUM_BANDS; ++band) {
    frames += stages_[band].tail(settingAt(band, 0xffffffffu), sampleRate());
  }
  return tailFrames(frames, sampleRate());
}

// ############################################################################
// The node type

namespace {

const AudNodeVTable kVTable = effectVTable<AudEqNode>();

const AudNodeDescriptor kDescriptor = effectDescriptor(
    AUD_DSP_EFFECTS_EQ_TYPE_ID, "Equalizer", kCapabilities, kStereoInputs,
    kStereoOutputs, AUD_EQ_NUM_PARAMS, kEqParams, &kVTable);

// The gain below which the curve ends: -200 dB.
constexpr double kLowestGain = 1e-10;

}  // namespace

const AudNodeDescriptor& eqDescriptor() { return kDescriptor; }

}  // namespace aud_effects

// ############################################################################
// The curve

AUD_EXPORT int32_t aud_dsp_effects_eq_response(
    const float* values, uint32_t num_values, double sample_rate,
    const float* frequencies, uint32_t count, float* decibels) {
  using namespace aud_effects;
  if (values == nullptr || frequencies == nullptr || decibels == nullptr ||
      num_values % AUD_EQ_PARAMS_PER_BAND != 0 ||
      num_values > AUD_EQ_NUM_BANDS * AUD_EQ_PARAMS_PER_BAND ||
      !(sample_rate > 0) || !std::isfinite(sample_rate)) {
    return AUD_ERROR_INVALID_ARGUMENT;
  }
  const uint32_t bands = num_values / AUD_EQ_PARAMS_PER_BAND;
  AudFilterSetting settings[AUD_EQ_NUM_BANDS];
  AudFilterFactors factors[AUD_EQ_NUM_BANDS];
  for (uint32_t band = 0; band < bands; ++band) {
    const uint32_t first = band * AUD_EQ_PARAMS_PER_BAND;
    settings[band] = eqSetting([&](uint32_t p) {
      return clampedTo(kEqParams[first + p], values[first + p]);
    });
    factors[band] = settings[band].factors(0, sample_rate);
  }
  for (uint32_t i = 0; i < count; ++i) {
    double gain = 1.0;
    for (uint32_t band = 0; band < bands; ++band) {
      if (!settings[band].on) continue;
      gain *= filterMagnitude(factors[band], frequencies[i], sample_rate);
    }
    decibels[i] =
        static_cast<float>(20.0 * std::log10(std::max(gain, kLowestGain)));
  }
  return AUD_OK;
}
