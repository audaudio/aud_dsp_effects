// @license
// Copyright (c) Audanika. All Rights Reserved.
//
// Use of this source code is governed by terms that can be
// found in the LICENSE file in the root of this package.

// The native tests of the filter stage against the published formulas, and
// of the utility: its defaults change nothing, polarity and width do what
// they say, the cuts have their curves, and no switch clicks.

#include <cmath>
#include <cstdint>
#include <vector>

#include "aud_effects_filter.hpp"
#include "aud_effects_response.hpp"

using namespace aud_effects_test;

namespace {

const double kRates[] = {44100.0, 48000.0, 96000.0};

// Noise of its own on each side.
Channels stereoNoise(size_t frames, float level = 0.5f) {
  Noise noise;
  Channels in(2, std::vector<float>(frames));
  for (size_t i = 0; i < frames; ++i) {
    in[0][i] = level * noise.next();
    in[1][i] = level * noise.next();
  }
  return in;
}

}  // namespace

// ############################################################################
// The filter stage

AUD_TEST(filter_matches_the_cookbook_for_every_kind) {
  double worst = 0;
  for (double rate : kRates) {
    for (int kind = 0; kind < aud_effects::kFilterNumKinds; ++kind) {
      for (double frequency : {20.0, 100.0, 1000.0, 9000.0, 20000.0}) {
        for (double gain : {-18.0, 6.0}) {
          for (double quality : {0.1, 0.7071, 10.0}) {
            const aud_effects::AudFilterFactors f =
                aud_effects::filterFactors(kind, frequency, gain, quality, rate);
            for (double hz : frequencies(40)) {
              const double expected =
                  cookbook(kind, frequency, gain, quality, rate, hz);
              // Next to the middle of a notch there is nothing to compare.
              if (expected < -80.0) continue;
              worst = std::max(
                  worst, std::fabs(toDecibels(aud_effects::filterMagnitude(
                                       f, hz, rate)) -
                                   expected));
            }
          }
        }
      }
    }
  }
  if (worst > 1e-5) std::printf("  %g dB off\n", worst);
  AUD_CHECK(worst <= 1e-5);
}

AUD_TEST(filter_answers_at_the_ends_of_the_axis) {
  using namespace aud_effects;
  const AudFilterFactors low = filterFactors(kFilterLowCut, 80, 0, 0.7071, kRate);
  AUD_CHECK(filterMagnitude(low, 0.0, kRate) == 0.0);
  AUD_CHECK(filterMagnitude(low, kRate, kRate) == 1.0);
  const AudFilterFactors high = filterFactors(kFilterHighCut, 80, 0, 0.7071, kRate);
  AUD_CHECK(filterMagnitude(high, 0.0, kRate) == 1.0);
  AUD_CHECK(filterMagnitude(high, 0.5 * kRate, kRate) == 0.0);
  // Above the largest share of the rate the frequency stays there.
  AUD_CHECK(filterFactors(kFilterPeak, 20000, 0, 1, 22050).g ==
            filterFactors(kFilterPeak, 0.49 * 22050, 0, 1, 22050).g);
}

// ############################################################################
// Utility

AUD_TEST(utility_changes_nothing_with_its_defaults) {
  const Channels in = stereoNoise(9600);
  Instance node(AUD_DSP_EFFECTS_UTILITY_TYPE_ID);
  AUD_CHECK(largestDifference(node.render(in, {1, 33, 256}), in) == 0.0);
  AUD_CHECK(node.tail() == 0 && node.latency() == 0);
}

AUD_TEST(utility_raises_and_turns_each_side) {
  const Channels in = stereoNoise(9600, 0.2f);
  Instance node(AUD_DSP_EFFECTS_UTILITY_TYPE_ID);
  node.set("gain", 6.0f);
  node.set("invert_right", 1.0f);
  const Channels out = node.render(in);
  const double gain = std::pow(10.0, 6.0 / 20.0);
  for (size_t i = 0; i < in[0].size(); ++i) {
    AUD_CHECK_NEAR(out[0][i], gain * in[0][i], 1e-7);
    AUD_CHECK_NEAR(out[1][i], -gain * in[1][i], 1e-7);
  }
}

AUD_TEST(utility_sets_the_width) {
  const Channels in = stereoNoise(9600);
  Instance mono(AUD_DSP_EFFECTS_UTILITY_TYPE_ID);
  mono.set("width", 0.0f);
  const Channels narrow = mono.render(in);
  AUD_CHECK(largestDifference({narrow[0]}, {narrow[1]}) == 0.0);
  Instance wide(AUD_DSP_EFFECTS_UTILITY_TYPE_ID);
  wide.set("width", 2.0f);
  const Channels doubled = wide.render(in);
  for (size_t i = 0; i < in[0].size(); ++i) {
    AUD_CHECK_NEAR(narrow[0][i], 0.5 * (in[0][i] + in[1][i]), 1e-7);
    AUD_CHECK_NEAR(doubled[0][i] - doubled[1][i],
                   2.0 * (static_cast<double>(in[0][i]) - in[1][i]), 2e-7);
    AUD_CHECK_NEAR(doubled[0][i] + doubled[1][i],
                   static_cast<double>(in[0][i]) + in[1][i], 2e-7);
  }
}

AUD_TEST(utility_cuts_follow_the_formula) {
  double worst = 0;
  for (double rate : kRates) {
    for (bool low : {true, false}) {
      for (bool steep : {false, true}) {
        for (float frequency : {60.0f, 1000.0f, 12000.0f}) {
          Instance node(AUD_DSP_EFFECTS_UTILITY_TYPE_ID, rate, 512);
          node.set(low ? "low_cut_on" : "high_cut_on", 1.0f);
          node.set(low ? "low_cut" : "high_cut", frequency);
          node.set(low ? "low_cut_slope" : "high_cut_slope", steep ? 1.0f : 0.0f);
          const Channels out = node.renderSignal(impulse(65536, 0, 0.5f));
          const int kind = low ? kLowCut : kHighCut;
          for (double hz : frequencies()) {
            const double expected =
                steep ? cookbook(kind, frequency, 0, 0.5411961, rate, hz) +
                            cookbook(kind, frequency, 0, 1.306563, rate, hz)
                      : cookbook(kind, frequency, 0, std::sqrt(0.5), rate, hz);
            // What a float still resolves next to the impulse.
            if (expected < -80.0) continue;
            const double difference = measured(out[0], 0.5, hz, rate) - expected;
            if (std::fabs(difference) > 0.1) {
              std::printf("  %s %g Hz at %g: %g dB off at %g Hz\n",
                          low ? "low cut" : "high cut", frequency, rate,
                          difference, hz);
            }
            worst = std::max(worst, std::fabs(difference));
          }
        }
      }
    }
  }
  AUD_CHECK(worst <= 0.1);
}

AUD_TEST(utility_rings_as_long_as_its_cuts) {
  Instance node(AUD_DSP_EFFECTS_UTILITY_TYPE_ID);
  node.set("low_cut_on", 1.0f);
  // A Butterworth of 80 Hz falls by 60 dB in ln(1000) / (sqrt(0.5) * w).
  const double frames = std::log(1000.0) / (std::sqrt(0.5) * 2 * kPi * 80) * kRate;
  AUD_CHECK_NEAR(node.tail(), frames, 0.01 * frames);
  node.set("low_cut_slope", 1.0f);
  AUD_CHECK(node.tail() > 1.5 * frames);
  const uint32_t tail = node.tail();
  const Channels out = node.renderSignal(impulse(tail + 24000, 0, 0.5f));
  AUD_CHECK(peak(out[0], tail) <= 1e-3f * peak(out[0]));
}

AUD_TEST(utility_switches_without_a_click) {
  // Every switch at an odd frame, on and off again, under a sine.
  const Channels in(2, sine(110.0, 36000, 0.5f));
  struct Case {
    const char* id;
    std::vector<std::pair<const char*, float>> before;
  };
  const std::vector<Case> cases = {
      {"invert_left", {}},
      {"invert_right", {{"width", 1.7f}}},
      {"low_cut_on", {{"low_cut", 200.0f}}},
      {"low_cut_on", {{"low_cut", 200.0f}, {"low_cut_slope", 1.0f}}},
      {"low_cut_slope", {{"low_cut", 200.0f}, {"low_cut_on", 1.0f}}},
      {"high_cut_on", {{"high_cut", 100.0f}}},
      {"high_cut_slope", {{"high_cut", 100.0f}, {"high_cut_on", 1.0f}}},
  };
  const double bend = largestBend(in[0]);
  for (const Case& test : cases) {
    Instance node(AUD_DSP_EFFECTS_UTILITY_TYPE_ID);
    for (const auto& [id, value] : test.before) node.set(id, value);
    const Channels out =
        node.render(in, {}, false,
                    {paramEvent(node.type, test.id, 1.0f, 0, 12001),
                     paramEvent(node.type, test.id, 0.0f, 0, 24001)});
    for (const auto& channel : out) {
      // A turned polarity blends two signals that are twice the sine apart.
      const double largest = largestBend(channel, 11000);
      if (largest > 2 * bend + 1e-4) {
        std::printf("  %s bends by %g, the sine by %g\n", test.id, largest, bend);
      }
      AUD_CHECK(largest <= 2 * bend + 1e-4);
    }
  }
}

AUD_TEST(utility_glides_when_a_frequency_moves) {
  Instance node(AUD_DSP_EFFECTS_UTILITY_TYPE_ID);
  node.set("low_cut_on", 1.0f);
  node.set("low_cut_slope", 1.0f);
  const Channels in(2, sine(220.0, 48000, 0.5f));
  const Channels out =
      node.render(in, {}, false,
                  {paramEvent(node.type, "low_cut", 5000.0f, 2400, 12001),
                   paramEvent(node.type, "low_cut", 20.0f, 2400, 24001)});
  AUD_CHECK(allFinite(out));
  AUD_CHECK(peak(out[0], 16000, 24000) < 1e-3f);
  // Back at 20 Hz the sine returns; the filter settles, but does not ring up.
  AUD_CHECK(peak(out[0], 40000) > 0.49f && peak(out[0]) < 1.0f);
  AUD_CHECK(largestBend(out[0], 11000) < largestBend(in[0]) + 1e-3);
}
