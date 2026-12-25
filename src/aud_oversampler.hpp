// @license
// Copyright (c) Audanika. All Rights Reserved.
//
// Use of this source code is governed by terms that can be
// found in the LICENSE file in the root of this package.

// Four times the sample rate and back, for a curve that adds harmonics: the
// ones above half the sample rate go before they fold down as false tones.
//
// Both ways take the same filter, a sinc of 121 taps at the higher rate
// under a window of Kaiser: flat up to 20 kHz at 48 kHz and 80 dB down from
// 28 kHz, what would fold below 20 kHz. Its phase is linear, so up and down
// together delay every frequency by exactly 30 frames.

#ifndef AUD_OVERSAMPLER_HPP
#define AUD_OVERSAMPLER_HPP

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "aud_effects_node.hpp"

namespace aud_effects {

constexpr uint32_t kOversampling = 4;
constexpr uint32_t kOversamplerTaps = 121;

// The delay of up and down together in frames.
constexpr uint32_t kOversamplerLatency =
    (kOversamplerTaps - 1) / kOversampling;

// The frames after which nothing of an input is left.
constexpr uint32_t kOversamplerTail = 2 * kOversamplerLatency;

// The taps of the filter, calculated once.
struct AudOversamplerTaps {
  // The filter of the way down; it is symmetric.
  float down[kOversamplerTaps] = {};
  // The filter of the way up for each of the four samples of a frame, for a
  // history with its oldest sample first.
  float up[kOversampling][kOversamplerLatency + 1] = {};

  AudOversamplerTaps() {
    constexpr double kBeta = 7.86;  // 80 dB
    const double middle = 0.5 * (kOversamplerTaps - 1);
    double taps[kOversamplerTaps];
    double sum = 0;
    for (uint32_t i = 0; i < kOversamplerTaps; ++i) {
      const double x = i - middle;
      const double phase = kPi * x / kOversampling;
      const double sinc = x == 0 ? 1.0 : std::sin(phase) / phase;
      const double place = x / middle;
      taps[i] = sinc * bessel(kBeta * std::sqrt(1.0 - place * place));
      sum += taps[i];
    }
    for (uint32_t i = 0; i < kOversamplerTaps; ++i) {
      down[i] = static_cast<float>(taps[i] / sum);
      up[i % kOversampling][kOversamplerLatency - i / kOversampling] =
          static_cast<float>(kOversampling * taps[i] / sum);
    }
  }

  // The modified Bessel function of the first kind of order 0.
  static double bessel(double x) {
    double term = 1.0;
    double sum = 1.0;
    for (int k = 1; k < 40; ++k) {
      const double factor = 0.5 * x / k;
      term *= factor * factor;
      sum += term;
    }
    return sum;
  }
};

// The sum of the products of `count` pairs, in eight lanes a compiler can
// put into its vectors.
inline float dotProduct(const float* a, const float* b, uint32_t count) {
  float lanes[8] = {};
  uint32_t i = 0;
  for (; i + 8 <= count; i += 8) {
    for (uint32_t lane = 0; lane < 8; ++lane) {
      lanes[lane] += a[i + lane] * b[i + lane];
    }
  }
  float sum = 0;
  for (; i < count; ++i) sum += a[i] * b[i];
  for (float lane : lanes) sum += lane;
  return sum;
}

// The way up and down of one channel.
class AudOversampler {
 public:
  // [realtime] Forgets the signal.
  void clear() {
    std::fill(std::begin(input_), std::end(input_), 0.0f);
    std::fill(std::begin(high_), std::end(high_), 0.0f);
  }

  // [realtime] Runs `frames` frames, up to kControlFrames, of `in` through
  // `curve(sample, frame)` at the higher rate into `wet`, and hands the input
  // later by the latency to `dry`. The arrays may alias.
  template <class Curve>
  void process(const AudOversamplerTaps& taps, const float* in, float* dry,
               float* wet, uint32_t frames, Curve curve) {
    std::copy(in, in + frames, input_ + kOversamplerLatency);
    for (uint32_t i = 0; i < frames; ++i) {
      float* high = high_ + kOversamplerTaps - 1 + i * kOversampling;
      for (uint32_t k = 0; k < kOversampling; ++k) {
        high[k] = curve(
            dotProduct(taps.up[k], input_ + i, kOversamplerLatency + 1), i);
      }
    }
    for (uint32_t i = 0; i < frames; ++i) {
      dry[i] = input_[i];
      wet[i] = dotProduct(taps.down, high_ + i * kOversampling,
                          kOversamplerTaps);
    }
    std::copy(input_ + frames, input_ + frames + kOversamplerLatency, input_);
    std::copy(high_ + frames * kOversampling,
              high_ + frames * kOversampling + kOversamplerTaps - 1, high_);
  }

 private:
  // What the filters look back on, then a chunk of frames.
  float input_[kOversamplerLatency + kControlFrames] = {};
  float high_[kOversamplerTaps - 1 + kControlFrames * kOversampling] = {};
};

}  // namespace aud_effects

#endif  // AUD_OVERSAMPLER_HPP
