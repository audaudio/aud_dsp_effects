// @license
// Copyright (c) Audanika. All Rights Reserved.
//
// Use of this source code is governed by terms that can be
// found in the LICENSE file in the root of this package.

// The filter stage of the utility and the equalizer: a state-variable filter
// after A. Simper, "Linear Trapezoidal Integrated State Variable Filter With
// Low Noise Optimisation", Cytomic, 2013, whose factors give the curves of R.
// Bristow-Johnson's "Cookbook formulae for audio EQ biquad filter
// coefficients". Unlike a biquad in a direct form it stays stable while its
// frequency moves.

#ifndef AUD_EFFECTS_FILTER_HPP
#define AUD_EFFECTS_FILTER_HPP

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdint>

#include "aud_effects_node.hpp"

namespace aud_effects {

// The kinds of a filter, as the parameters number them.
enum AudFilterKind {
  kFilterLowCut = 0,
  kFilterLowShelf = 1,
  kFilterPeak = 2,
  kFilterNotch = 3,
  kFilterHighShelf = 4,
  kFilterHighCut = 5,
  kFilterNumKinds = 6,
};

// The quality of a cut of 12 dB per octave, and those of the two filters
// that make one of 24: a Butterworth response, 3 dB down at the frequency.
constexpr float kCutQuality = 0.70710678f;
constexpr float kSteepCutQualities[2] = {0.54119610f, 1.30656296f};

// The highest frequency of a filter as a share of the sample rate.
constexpr double kMaxFilterFrequency = 0.49;

// ############################################################################
// The factors of a filter

// What a frame needs: the output is m0 * input + m1 * band + m2 * low of a
// filter with the frequency factor g and the damping k.
struct AudFilterFactors {
  double g = 0;
  double k = 0;
  double m0 = 1;
  double m1 = 0;
  double m2 = 0;

  // The factors on the way to `to`, `t` from 0 to 1.
  AudFilterFactors towards(const AudFilterFactors& to, double t) const {
    return {g + (to.g - g) * t, k + (to.k - k) * t, m0 + (to.m0 - m0) * t,
            m1 + (to.m1 - m1) * t, m2 + (to.m2 - m2) * t};
  }
};

// The factors of a filter of `kind` at `frequency` in Hz with `gain` in dB,
// which the cuts and the notch ignore.
inline AudFilterFactors filterFactors(int kind, double frequency, double gain,
                                      double quality, double sampleRate) {
  const double most = kMaxFilterFrequency * sampleRate;
  const double g = std::tan(kPi * std::min(frequency, most) / sampleRate);
  const double k = 1.0 / quality;
  const double a = std::pow(10.0, gain / 40.0);
  switch (kind) {
    case kFilterLowCut:
      return {g, k, 1.0, -k, -1.0};
    case kFilterLowShelf:
      return {g / std::sqrt(a), k, 1.0, k * (a - 1.0), a * a - 1.0};
    case kFilterPeak:
      return {g, k / a, 1.0, k / a * (a * a - 1.0), 0.0};
    case kFilterNotch:
      return {g, k, 1.0, -k, 0.0};
    case kFilterHighShelf:
      return {g * std::sqrt(a), k, a * a, k * (1.0 - a) * a, 1.0 - a * a};
    default:
      return {g, k, 0.0, 0.0, 1.0};
  }
}

// The gain of a filter with the factors `f` at `hz`, linear.
inline double filterMagnitude(const AudFilterFactors& f, double hz,
                              double sampleRate) {
  const double at = std::min(std::max(hz, 0.0), 0.5 * sampleRate);
  // Half the rate is infinitely far away on the axis of the prototype.
  if (at >= 0.5 * sampleRate) return std::fabs(f.m0);
  const std::complex<double> s(0.0, std::tan(kPi * at / sampleRate) / f.g);
  return std::abs(f.m0 + (f.m1 * s + f.m2) / (s * s + f.k * s + 1.0));
}

// The frames until the state of a filter has decayed by 60 dB.
inline double filterTail(const AudFilterFactors& f) {
  double radius = 0;
  const double half = 0.5 * f.k;
  if (half < 1.0) {
    const double gg = 1.0 + f.g * f.g;
    radius = std::sqrt((gg - f.g * f.k) / (gg + f.g * f.k));
  } else {
    const double root = std::sqrt(half * half - 1.0);
    for (const double s : {root - half, -root - half}) {
      radius = std::max(radius, std::fabs((1.0 + f.g * s) / (1.0 - f.g * s)));
    }
  }
  return radius > 0 ? std::log(0.001) / std::log(radius) : 0.0;
}

// ############################################################################
// A stage

// What a stage shall do. A cut of 24 dB per octave has two `sections`, whose
// qualities are fixed; `quality` counts for one section.
struct AudFilterSetting {
  bool on = false;
  int kind = kFilterPeak;
  int sections = 1;
  float frequency = 1000.0f;
  float gain = 0.0f;
  float quality = kCutQuality;

  bool operator==(const AudFilterSetting& other) const {
    return on == other.on && kind == other.kind &&
           sections == other.sections && frequency == other.frequency &&
           gain == other.gain && quality == other.quality;
  }

  // The factors of section `s`.
  AudFilterFactors factors(int s, double sampleRate) const {
    return filterFactors(kind, frequency, gain,
                         sections == 2 ? kSteepCutQualities[s] : quality,
                         sampleRate);
  }

  // The gain at `hz`, linear; 1 when it is off.
  double magnitude(double hz, double sampleRate) const {
    double result = 1.0;
    for (int s = 0; on && s < sections; ++s) {
      result *= filterMagnitude(factors(s, sampleRate), hz, sampleRate);
    }
    return result;
  }
};

// A cut of the utility: 12 dB per octave, or 24 when `steep`.
inline AudFilterSetting cutSetting(bool on, int kind, float frequency,
                                   bool steep) {
  AudFilterSetting setting;
  setting.on = on;
  setting.kind = kind;
  setting.sections = steep ? 2 : 1;
  setting.frequency = frequency;
  return setting;
}

// One stereo filter that can be switched, moved and changed while it
// sounds. A frequency, a gain and a quality glide over the frames of a call;
// a switch fades over the frames of a bypass between the input and the
// filter, and a new kind or slope fades to the input first and comes back
// from there. A stage that is off costs nothing.
class AudFilterStage {
 public:
  // [realtime] Forgets the signal; the next call takes its setting without a
  // fade.
  void clear() { snap_ = true; }

  // [realtime] Filters `frames` frames, at most kControlFrames, in place
  // towards `setting`; `shares` holds the shares of a fade of `fade` frames.
  void process(const AudFilterSetting& setting, double sampleRate,
               const float* shares, uint32_t fade, double* left, double* right,
               uint32_t frames) {
    if (snap_) {
      snap_ = false;
      place_ = setting.on ? fade : 0;
      if (setting.on) adopt(setting, sampleRate);
    } else if (place_ == 0 && setting.on) {
      adopt(setting, sampleRate);
    }
    if (place_ == 0 && !setting.on) return;
    const bool same =
        setting.kind == held_.kind && setting.sections == held_.sections;
    AudFilterFactors to[2] = {from_[0], from_[1]};
    bool moves = false;
    if (same && !(setting == held_)) {
      for (int s = 0; s < setting.sections; ++s) {
        to[s] = setting.factors(s, sampleRate);
      }
      held_ = setting;
      moves = true;
    }
    double wetLeft[kControlFrames];
    double wetRight[kControlFrames];
    std::copy(left, left + frames, wetLeft);
    std::copy(right, right + frames, wetRight);
    for (int s = 0; s < held_.sections; ++s) {
      run(s, to[s], moves, wetLeft, wetRight, frames);
    }
    const uint32_t goal = setting.on && same ? fade : 0;
    if (place_ == goal && goal == fade) {
      std::copy(wetLeft, wetLeft + frames, left);
      std::copy(wetRight, wetRight + frames, right);
      return;
    }
    for (uint32_t i = 0; i < frames; ++i) {
      if (place_ < goal) ++place_;
      if (place_ > goal) --place_;
      const double share = shares[place_];
      left[i] += share * (wetLeft[i] - left[i]);
      right[i] += share * (wetRight[i] - right[i]);
    }
  }

  // The frames `setting` rings on; calculated again only when it changed.
  double tail(const AudFilterSetting& setting, double sampleRate) const {
    if (!setting.on) return 0.0;
    if (!(setting == tailSetting_) || sampleRate != tailRate_) {
      tailSetting_ = setting;
      tailRate_ = sampleRate;
      tail_ = 0.0;
      for (int s = 0; s < setting.sections; ++s) {
        tail_ += filterTail(setting.factors(s, sampleRate));
      }
    }
    return tail_;
  }

 private:
  // The two integrators of a section per channel.
  struct State {
    double band[2] = {0, 0};
    double low[2] = {0, 0};
  };

  // Takes over a setting without a glide, with nothing in the filters.
  void adopt(const AudFilterSetting& setting, double sampleRate) {
    held_ = setting;
    for (int s = 0; s < 2; ++s) {
      if (s < setting.sections) from_[s] = setting.factors(s, sampleRate);
      state_[s] = State{};
    }
  }

  // Runs section `s` over both channels, on the way to the factors `to` when
  // it `moves`.
  void run(int s, const AudFilterFactors& to, bool moves, double* left,
           double* right, uint32_t frames) {
    double* channels[2] = {left, right};
    for (int c = 0; c < 2; ++c) {
      double band = state_[s].band[c];
      double low = state_[s].low[c];
      double* x = channels[c];
      AudFilterFactors f = from_[s];
      double a1 = 1.0 / (1.0 + f.g * (f.g + f.k));
      for (uint32_t i = 0; i < frames; ++i) {
        if (moves) {
          f = from_[s].towards(to, static_cast<double>(i + 1) / frames);
          a1 = 1.0 / (1.0 + f.g * (f.g + f.k));
        }
        const double a2 = f.g * a1;
        const double rest = x[i] - low;
        const double v1 = a1 * band + a2 * rest;
        const double v2 = low + a2 * band + f.g * a2 * rest;
        band = 2.0 * v1 - band;
        low = 2.0 * v2 - low;
        x[i] = f.m0 * x[i] + f.m1 * v1 + f.m2 * v2;
      }
      state_[s].band[c] = settle(band);
      state_[s].low[c] = settle(low);
    }
    from_[s] = to;
  }

  // `x`, or 0 when it is far below what a sample holds or no number: a
  // broken sample must not stay in the filter.
  static double settle(double x) {
    return std::isfinite(x) && std::fabs(x) >= 1e-15 ? x : 0.0;
  }

  AudFilterSetting held_;
  AudFilterFactors from_[2];
  State state_[2];
  uint32_t place_ = 0;  // 0 the input, the frames of the fade the filter
  bool snap_ = true;
  // The tail of the last setting that was asked for.
  mutable AudFilterSetting tailSetting_;
  mutable double tailRate_ = 0;
  mutable double tail_ = 0;
};

}  // namespace aud_effects

#endif  // AUD_EFFECTS_FILTER_HPP
