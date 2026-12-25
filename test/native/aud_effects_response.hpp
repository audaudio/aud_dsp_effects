// @license
// Copyright (c) Audanika. All Rights Reserved.
//
// Use of this source code is governed by terms that can be
// found in the LICENSE file in the root of this package.

// What the native tests measure filters with: the published formulas of R.
// Bristow-Johnson's cookbook, written a second time from the paper as
// biquads, and the response of a node, taken from its impulse.

#ifndef AUD_EFFECTS_RESPONSE_HPP
#define AUD_EFFECTS_RESPONSE_HPP

#include <cmath>
#include <complex>
#include <vector>

#include "aud_effects_fixture.hpp"

namespace aud_effects_test {

// The kinds of a band, as the parameters number them.
enum { kLowCut, kLowShelf, kPeak, kNotch, kHighShelf, kHighCut };

inline double toDecibels(double gain) { return 20.0 * std::log10(gain); }

// The gain in dB of the cookbook's biquad of `kind` at `hz`.
inline double cookbook(int kind, double frequency, double gain, double quality,
                       double rate, double hz) {
  const double a = std::pow(10.0, gain / 40.0);
  const double w0 = 2 * kPi * frequency / rate;
  const double c = std::cos(w0);
  const double alpha = std::sin(w0) / (2 * quality);
  const double beta = 2 * std::sqrt(a) * alpha;
  double b0 = 0, b1 = 0, b2 = 0, a0 = 0, a1 = 0, a2 = 0;
  switch (kind) {
    case kLowCut:
      b0 = (1 + c) / 2, b1 = -(1 + c), b2 = (1 + c) / 2;
      a0 = 1 + alpha, a1 = -2 * c, a2 = 1 - alpha;
      break;
    case kLowShelf:
      b0 = a * ((a + 1) - (a - 1) * c + beta);
      b1 = 2 * a * ((a - 1) - (a + 1) * c);
      b2 = a * ((a + 1) - (a - 1) * c - beta);
      a0 = (a + 1) + (a - 1) * c + beta;
      a1 = -2 * ((a - 1) + (a + 1) * c);
      a2 = (a + 1) + (a - 1) * c - beta;
      break;
    case kPeak:
      b0 = 1 + alpha * a, b1 = -2 * c, b2 = 1 - alpha * a;
      a0 = 1 + alpha / a, a1 = -2 * c, a2 = 1 - alpha / a;
      break;
    case kNotch:
      b0 = 1, b1 = -2 * c, b2 = 1;
      a0 = 1 + alpha, a1 = -2 * c, a2 = 1 - alpha;
      break;
    case kHighShelf:
      b0 = a * ((a + 1) + (a - 1) * c + beta);
      b1 = -2 * a * ((a - 1) + (a + 1) * c);
      b2 = a * ((a + 1) + (a - 1) * c - beta);
      a0 = (a + 1) - (a - 1) * c + beta;
      a1 = 2 * ((a - 1) - (a + 1) * c);
      a2 = (a + 1) - (a - 1) * c - beta;
      break;
    default:
      b0 = (1 - c) / 2, b1 = 1 - c, b2 = (1 - c) / 2;
      a0 = 1 + alpha, a1 = -2 * c, a2 = 1 - alpha;
      break;
  }
  const std::complex<double> z = std::polar(1.0, -2 * kPi * hz / rate);
  return toDecibels(std::abs((b0 + b1 * z + b2 * z * z) /
                             (a0 + a1 * z + a2 * z * z)));
}

// `count` frequencies from 20 Hz to 20 kHz, evenly spaced to the ear.
inline std::vector<double> frequencies(size_t count = 60) {
  std::vector<double> result(count);
  for (size_t i = 0; i < count; ++i) {
    result[i] = 20.0 * std::pow(1000.0, static_cast<double>(i) /
                                            static_cast<double>(count - 1));
  }
  return result;
}

// The gain in dB at `hz` of what answered an impulse of `amplitude`.
inline double measured(const std::vector<float>& answer, double amplitude,
                       double hz, double rate) {
  const std::complex<double> turn = std::polar(1.0, -2 * kPi * hz / rate);
  std::complex<double> z = 1.0;
  std::complex<double> sum = 0.0;
  for (size_t i = 0; i < answer.size(); ++i) {
    // The rotation starts again now and then, so that no rounding adds up.
    if (i % 1024 == 0) {
      z = std::polar(1.0, -2 * kPi * hz * static_cast<double>(i) / rate);
    }
    sum += z * static_cast<double>(answer[i]);
    z *= turn;
  }
  return toDecibels(std::abs(sum) / amplitude);
}

// The largest change of the slope between neighbouring frames, from `first`
// on: what a click adds.
inline double largestBend(const std::vector<float>& x, size_t first = 0,
                          size_t last = SIZE_MAX) {
  double result = 0;
  for (size_t i = first + 2; i < last && i < x.size(); ++i) {
    result = std::max(result, std::fabs(static_cast<double>(x[i]) -
                                        2.0 * x[i - 1] + x[i - 2]));
  }
  return result;
}

}  // namespace aud_effects_test

#endif  // AUD_EFFECTS_RESPONSE_HPP
