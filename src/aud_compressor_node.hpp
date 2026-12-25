// @license
// Copyright (c) Audanika. All Rights Reserved.
//
// Use of this source code is governed by terms that can be
// found in the LICENSE file in the root of this package.

// aud.effects.compressor: a compressor of Audanika's own after D.
// Giannoulis, M. Massberg and J. D. Reiss, "Digital Dynamic Range Compressor
// Design - A Tutorial and Analysis", JAES 60(6), 2012: a feed-forward gain
// computer with a soft knee in front of a smooth decoupled peak detector,
// both in dB:
//
// 1. x = the louder side in dBFS, r = the reduction the curve asks for;
// 2. held[n] = max(r, release * held[n-1] + (1 - release) * r);
// 3. reduction[n] = attack * reduction[n-1] + (1 - attack) * held[n];
// 4. output = input * (1 - mix + mix * (makeup - reduction)).
//
// Both sides get the same gain, so the image does not move. There is no
// look-ahead and therefore no latency.

#ifndef AUD_COMPRESSOR_NODE_HPP
#define AUD_COMPRESSOR_NODE_HPP

#include <cstdint>

#include "aud_dsp_effects.h"
#include "aud_dynamics.hpp"
#include "aud_effects_node.hpp"

namespace aud_effects {

// The parameters of the node by index (AUD_COMPRESSOR_PARAM_*): their ranges
// and defaults hold here and nowhere else.
constexpr AudParamDescriptor kCompressorParams[AUD_COMPRESSOR_NUM_PARAMS] = {
    {sizeof(AudParamDescriptor), "threshold", "Threshold", "dB", -60.0f, 0.0f,
     -18.0f, kRamped, 0, 0},
    {sizeof(AudParamDescriptor), "ratio", "Ratio", "", 1.0f, 20.0f, 4.0f,
     kRamped, 0, 0},
    {sizeof(AudParamDescriptor), "attack", "Attack", "s", 0.0001f, 0.2f, 0.01f,
     kRamped, 0, 0},
    {sizeof(AudParamDescriptor), "release", "Release", "s", 0.005f, 2.0f, 0.1f,
     kRamped, 0, 0},
    {sizeof(AudParamDescriptor), "knee", "Knee", "dB", 0.0f, 24.0f, 6.0f,
     kRamped, 0, 0},
    {sizeof(AudParamDescriptor), "makeup", "Make-up", "dB", 0.0f, 24.0f, 0.0f,
     kRamped, 0, 0},
    {sizeof(AudParamDescriptor), "mix", "Mix", "", 0.0f, 1.0f, 1.0f, kRamped, 0,
     0},
    kIntervalParam,
    kBypassParam,
};

// The static curve of a compressor.
struct AudCompressorCurve {
  double threshold = 0;  // dBFS
  double slope = 0;      // 1 - 1 / ratio
  double knee = 0;       // dB

  // The reduction in dB, from 0 up, of a level of `x` dBFS.
  double reduction(double x) const {
    const double over = x - threshold;
    if (2.0 * over <= -knee) return 0.0;
    if (2.0 * over >= knee) return slope * over;
    const double into = over + 0.5 * knee;
    return slope * into * into / (2.0 * knee);
  }
};

// One instance of aud.effects.compressor.
class AudCompressorNode : public AudEffectNode {
 public:
  // Creates a node with the parameters at their defaults.
  AudCompressorNode(const AudNodeDescriptor* descriptor,
                    const AudHostApi* host);

 protected:
  int32_t allocate(const AudPrepareInfo& info, uint32_t inputs,
                   uint32_t outputs) override;
  void clear() override;
  void renderFrames(const AudProcessContext& context, const AudAudioBus& in,
                    const AudAudioBus& out, uint32_t offset,
                    uint32_t frames) override;
  void endBlock(uint32_t frames) override;

 private:
  // A factor of a follower, calculated again only when its time changes.
  struct Follower {
    float seconds = -1.0f;
    double factor = 0;
    double of(float value, double sampleRate);
  };

  double held_ = 0;       // the reduction with the release, in dB
  double reduction_ = 0;  // and with the attack behind it
  Follower attack_;
  Follower release_;
  AudDecibels makeup_;
  AudDecibels makeupEnd_;
  AudReductionReporter reporter_;
};

}  // namespace aud_effects

#endif  // AUD_COMPRESSOR_NODE_HPP
