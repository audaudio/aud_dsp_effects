// @license
// Copyright (c) Audanika. All Rights Reserved.
//
// Use of this source code is governed by terms that can be
// found in the LICENSE file in the root of this package.

// The native tests of the chorus: its delay and the ends of its swing by
// impulses, the rate over a long time, the glide of the depth and the
// feedback.

#include <cmath>
#include <cstdint>
#include <vector>

#include "aud_effects_fixture.hpp"

using namespace aud_effects_test;

namespace {

// The place an impulse in `samples` lies at, between frames.
double placeOf(const std::vector<float>& samples) {
  double sum = 0;
  double moment = 0;
  for (size_t i = 0; i < samples.size(); ++i) {
    sum += samples[i];
    moment += static_cast<double>(samples[i]) * static_cast<double>(i);
  }
  return moment / sum;
}

// What `node` delays an impulse by that comes out of `channel` close to
// frame `at`, where the delay is `expected` frames.
double delayAt(Instance& node, uint32_t channel, size_t at, size_t expected) {
  node.reset();
  const size_t from = at - expected;
  const Channels out =
      node.renderSignal(impulse(at + node.maxFrames, from), {}, false);
  return placeOf(out[channel]) - static_cast<double>(from);
}

}  // namespace

AUD_TEST(chorus_without_depth_is_a_fixed_delay) {
  for (const double rate : {44100.0, 48000.0, 96000.0}) {
    Instance node(AUD_DSP_EFFECTS_CHORUS_TYPE_ID, rate);
    node.set("depth", 0.0f);
    node.set("mix", 1.0f);
    const Channels out = node.renderSignal(impulse(4096, 100));
    for (const auto& channel : out) {
      AUD_CHECK_NEAR(placeOf(channel) - 100.0, 0.014 * rate, 0.01);
    }
  }
}

AUD_TEST(chorus_swings_between_4_and_24_ms) {
  Instance node(AUD_DSP_EFFECTS_CHORUS_TYPE_ID);
  node.set("rate", 1.0f);
  node.set("depth", 1.0f);
  node.set("mix", 1.0f);
  // The left side is a sine, so it turns after one and three quarters of a
  // period; the right side is a quarter ahead.
  AUD_CHECK_NEAR(delayAt(node, 0, 12000, 1152), 1152.0, 0.5);
  AUD_CHECK_NEAR(delayAt(node, 0, 36000, 192), 192.0, 0.5);
  AUD_CHECK_NEAR(delayAt(node, 1, 24000, 192), 192.0, 0.5);
  AUD_CHECK_NEAR(delayAt(node, 1, 48000, 1152), 1152.0, 0.5);
  node.set("depth", 0.5f);
  AUD_CHECK_NEAR(delayAt(node, 0, 12000, 912), 912.0, 0.5);
}

AUD_TEST(chorus_keeps_a_slow_rate_at_a_high_sample_rate) {
  Instance node(AUD_DSP_EFFECTS_CHORUS_TYPE_ID, 192000.0, 512);
  node.set("rate", 0.1f);
  node.set("depth", 1.0f);
  node.set("mix", 1.0f);
  // After half a period of ten seconds the delay crosses its middle; a rate
  // off by a hundredth would move it by more than a hundred frames.
  AUD_CHECK_NEAR(delayAt(node, 0, 960000, 2688), 2688.0, 3.0);
}

AUD_TEST(chorus_hands_the_input_through_at_mix_0) {
  Instance node(AUD_DSP_EFFECTS_CHORUS_TYPE_ID);
  node.set("mix", 0.0f);
  node.set("feedback", 0.9f);
  const std::vector<float> signal = chord(9600);
  AUD_CHECK(largestDifference(node.renderSignal(signal), {signal, signal}) ==
            0.0);
}

AUD_TEST(chorus_makes_a_mono_input_wide) {
  Instance node(AUD_DSP_EFFECTS_CHORUS_TYPE_ID, kRate, 256, 1);
  node.set("mix", 0.5f);
  const Channels out = node.renderSignal(chord(48000));
  AUD_CHECK(out.size() == 2);
  AUD_CHECK(largestDifference({out[0]}, {out[1]}) > 0.1);
}

AUD_TEST(chorus_glides_to_a_new_depth) {
  Instance node(AUD_DSP_EFFECTS_CHORUS_TYPE_ID);
  node.set("depth", 0.0f);
  node.set("mix", 1.0f);
  const std::vector<float> signal = sine(440.0, 48000);
  // At a quarter of a period the jump moves the delay by 10 ms.
  const Channels out = node.renderSignal(
      signal, {}, false, {paramEvent(node.type, "depth", 1.0f, 0, 12000)});
  AUD_CHECK(largestStep(out[0], 2000) < 1.3f * largestStep(signal));
}

AUD_TEST(chorus_feedback_repeats_and_ends_within_its_tail) {
  Instance node(AUD_DSP_EFFECTS_CHORUS_TYPE_ID);
  node.set("depth", 0.0f);
  node.set("mix", 1.0f);
  node.set("feedback", 0.5f);
  const std::vector<float> signal = impulse(48000);
  const Channels out = node.renderSignal(signal);
  for (uint32_t n = 1; n <= 5; ++n) {
    AUD_CHECK_NEAR(out[0][672 * n], std::pow(0.5, n - 1.0), 1e-6);
  }
  AUD_CHECK(node.tail() > 672 * 10 && node.tail() < 672 * 12);
  AUD_CHECK(peak(out[0], node.tail()) <= 0.001f);
}

AUD_TEST(chorus_forgets_a_sample_that_is_no_number) {
  Instance node(AUD_DSP_EFFECTS_CHORUS_TYPE_ID);
  node.set("feedback", 0.95f);
  std::vector<float> broken = chord(9600, 0.25f);
  broken[1000] = std::nanf("");
  broken[2000] = INFINITY;
  AUD_CHECK(allFinite(node.renderSignal(broken)));
}
