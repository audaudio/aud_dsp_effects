// @license
// Copyright (c) Audanika. All Rights Reserved.
//
// Use of this source code is governed by terms that can be
// found in the LICENSE file in the root of this package.

// The native tests of the width of the ping-pong, for the stereo and the
// tempo delay: full width renders the original delay to the bit, no width
// keeps the echoes in the middle, the dry signal and the feedback stay as
// they are, nothing changes without ping-pong, and a jump does not click.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "AdjustableDelayLine.h"
#include "aud_effects_fixture.hpp"
#include "aud_effects_response.hpp"

using namespace aud_effects_test;

namespace {

const std::vector<std::string> kDelays = {AUD_DSP_EFFECTS_STEREO_DELAY_TYPE_ID,
                                          AUD_DSP_EFFECTS_TEMPO_DELAY_TYPE_ID};

// The delay of every test: 0.125 s, for the tempo delay a sixteenth at 120 BPM.
constexpr size_t kEcho = 6000;

// Two sides that have nothing in common, so that a mix of them shows.
Channels twoSides(size_t frames) {
  return {chord(frames, 0.5f), sine(523.25, frames, 0.3f)};
}

// Sets `node` to echoes of kEcho frames with `mix` and `width`, in ping-pong
// unless told otherwise.
void setUp(Instance& node, float mix, float width, bool pingPong = true) {
  if (node.index("time") >= 0) {
    node.set("time", 0.125f);
  } else {
    node.set("division", AUD_TEMPO_DELAY_DIVISION_16);
  }
  node.set("feedback", 0.5f);
  node.set("mix", mix);
  node.set("ping_pong", pingPong ? 1.0f : 0.0f);
  node.set("width", width);
}

// `in` through the delay `id`, set up as above.
Channels rendered(const std::string& id, const Channels& in, float mix,
                  float width, bool pingPong = true) {
  Instance node(id);
  setUp(node, mix, width, pingPong);
  return node.render(in);
}

// The ping-pong of DunneAudioKit without a width, frame by frame.
Channels original(const Channels& in, float mix, float feedback) {
  DunneCore::AdjustableDelayLine first;
  DunneCore::AdjustableDelayLine second;
  for (auto* line : {&first, &second}) {
    line->init(kRate, 1000.0);
    line->setDelaySamples(static_cast<double>(kEcho));
    line->setFeedback(0.0f);
  }
  Channels out = in;
  for (size_t i = 0; i < in[0].size(); ++i) {
    const float input = 0.5f * (in[0][i] + in[1][i]);
    const float left = first.push(input + feedback * second.getOutput());
    const float right = second.push(left);
    out[0][i] = (1.0f - mix) * in[0][i] + mix * left;
    out[1][i] = (1.0f - mix) * in[1][i] + mix * right;
  }
  return out;
}

}  // namespace

// ############################################################################
// The width

AUD_TEST(full_width_is_the_original_to_the_bit) {
  const Channels in = twoSides(48000);
  const Channels expected = original(in, 0.4f, 0.5f);
  AUD_CHECK(peak(expected[1], 2 * kEcho) > 0.1f);
  for (const std::string& id : kDelays) {
    AUD_CHECK(largestDifference(rendered(id, in, 0.4f, 1.0f), expected) == 0.0);
    // Full width is what a node has that nobody told a width.
    Instance node(id);
    AUD_CHECK(node.type->params[node.index("width")].default_value == 1.0f);
  }
}

AUD_TEST(no_width_keeps_every_echo_in_the_middle) {
  for (const std::string& id : kDelays) {
    const Channels in = {impulse(30000), impulse(30000)};
    const Channels out = rendered(id, in, 1.0f, 0.0f);
    AUD_CHECK(largestDifference({out[0]}, {out[1]}) == 0.0);
    AUD_CHECK_NEAR(out[0][kEcho], 0.5, 1e-6);
    AUD_CHECK_NEAR(out[0][2 * kEcho], 0.5, 1e-6);
    // Also for sides that have nothing in common.
    const Channels sides = rendered(id, twoSides(48000), 1.0f, 0.0f);
    AUD_CHECK(peak(sides[0]) > 0.1f);
    AUD_CHECK(largestDifference({sides[0]}, {sides[1]}) == 0.0);
  }
}

AUD_TEST(half_width_moves_every_echo_half_way) {
  for (const std::string& id : kDelays) {
    const Channels in = {impulse(30000), impulse(30000)};
    const Channels out = rendered(id, in, 1.0f, 0.5f);
    AUD_CHECK_NEAR(out[0][kEcho], 0.75, 1e-6);
    AUD_CHECK_NEAR(out[1][kEcho], 0.25, 1e-6);
    AUD_CHECK_NEAR(out[0][2 * kEcho], 0.25, 1e-6);
    AUD_CHECK_NEAR(out[1][2 * kEcho], 0.75, 1e-6);
  }
}

AUD_TEST(width_leaves_the_sum_of_the_sides) {
  // So the echoes come at the same time and with the same feedback, and a
  // listener with one loudspeaker hears no difference.
  const Channels in = twoSides(48000);
  for (const std::string& id : kDelays) {
    const Channels wide = rendered(id, in, 0.6f, 1.0f);
    for (float width : {0.0f, 0.3f, 0.7f}) {
      const Channels out = rendered(id, in, 0.6f, width);
      double largest = 0;
      for (size_t i = 0; i < out[0].size(); ++i) {
        const double sum = static_cast<double>(out[0][i]) + out[1][i];
        const double expected = static_cast<double>(wide[0][i]) + wide[1][i];
        largest = std::max(largest, std::fabs(sum - expected));
      }
      AUD_CHECK(largest < 1e-6);
    }
  }
}

AUD_TEST(width_leaves_the_dry_signal) {
  const Channels in = twoSides(24000);
  for (const std::string& id : kDelays) {
    // Without echoes in the mix the output is the input.
    AUD_CHECK(largestDifference(rendered(id, in, 0.0f, 0.0f), in) == 0.0);
    // Before the first echo only the dry signal sounds, each side its own.
    const Channels out = rendered(id, in, 0.4f, 0.0f);
    for (size_t c = 0; c < 2; ++c) {
      bool same = true;
      for (size_t i = 0; i < kEcho; ++i) {
        same = same && out[c][i] == (1.0f - 0.4f) * in[c][i];
      }
      AUD_CHECK(same);
    }
  }
}

AUD_TEST(width_does_nothing_without_ping_pong) {
  const Channels in = twoSides(48000);
  for (const std::string& id : kDelays) {
    const Channels wide = rendered(id, in, 0.6f, 1.0f, false);
    for (float width : {0.0f, 0.5f}) {
      const Channels out = rendered(id, in, 0.6f, width, false);
      AUD_CHECK(largestDifference(out, wide) == 0.0);
    }
    // Neither does a change while it sounds.
    Instance node(id);
    setUp(node, 0.6f, 1.0f, false);
    const Channels moved =
        node.render(in, {}, false, {paramEvent(node.type, "width", 0.0f, 0, 9001)});
    AUD_CHECK(largestDifference(moved, wide) == 0.0);
  }
}

// ############################################################################
// A change while it sounds

AUD_TEST(a_jump_of_the_width_leaves_no_step) {
  // An echo of 0.125 s turns a sine of 100 Hz upside down from one side to
  // the other, so a jump has the most to move.
  const Channels in(2, sine(100.0, 48000, 0.5f));
  for (const std::string& id : kDelays) {
    double bend = 0;
    double steady = 0;
    for (float width : {0.0f, 1.0f}) {
      const Channels out = rendered(id, in, 1.0f, width);
      for (const auto& channel : out) {
        steady = std::max(steady, largestBend(channel, 30000));
      }
    }
    // At many places of the wave: a click hides where the sides are equal.
    for (size_t at = 36001; at < 36001 + 480; at += 40) {
      Instance node(id);
      setUp(node, 1.0f, 1.0f);
      const Channels out = node.render(
          in, {}, false,
          {paramEvent(node.type, "width", 0.0f, 0, at),
           paramEvent(node.type, "width", 1.0f, 0, at + 4001)});
      for (const auto& channel : out) {
        bend = std::max(bend, largestBend(channel, 30000));
      }
    }
    // -80 dBFS above the bends of the echoes themselves.
    if (bend > steady + 1e-4) {
      std::printf("  %s bends by %g, steady by %g\n", id.c_str(), bend, steady);
    }
    AUD_CHECK(bend <= steady + 1e-4);
  }
}

AUD_TEST(a_jump_of_the_width_arrives_and_comes_back_to_the_bit) {
  const Channels in = twoSides(96000);
  for (const std::string& id : kDelays) {
    const Channels wide = rendered(id, in, 0.6f, 1.0f);
    const Channels narrow = rendered(id, in, 0.6f, 0.0f);
    Instance node(id);
    setUp(node, 0.6f, 1.0f);
    const Channels out =
        node.render(in, {64, 256, 33}, false,
                    {paramEvent(node.type, "width", 0.0f, 0, 20000),
                     paramEvent(node.type, "width", 1.0f, 0, 50000)});
    // The largest difference of `a` and `b` in the frames [from, to).
    const auto difference = [](const Channels& a, const Channels& b,
                               size_t from, size_t to) {
      double largest = 0;
      for (size_t c = 0; c < 2; ++c) {
        for (size_t i = from; i < to; ++i) {
          largest = std::max(largest, std::fabs(static_cast<double>(a[c][i]) - b[c][i]));
        }
      }
      return largest;
    };
    AUD_CHECK(difference(out, wide, 0, 20000) == 0.0);
    // A tenth of a second later it is there.
    AUD_CHECK(difference(out, narrow, 20000, 24800) > 0.01);
    AUD_CHECK(difference(out, narrow, 24800, 50000) < 1e-3);
    // Within a second it is the original again, to the bit.
    AUD_CHECK(difference(out, wide, 54800, 96000) < 1e-3);
    AUD_CHECK(difference(out, wide, 95000, 96000) == 0.0);
  }
}

AUD_TEST(ping_pong_starts_at_its_width) {
  // The width moved while nobody heard it: the first echo is in its place.
  for (const std::string& id : kDelays) {
    Instance node(id);
    setUp(node, 1.0f, 1.0f, false);
    node.render({silence(4800), silence(4800)});
    node.set("width", 0.0f);
    node.set("ping_pong", 1.0f);
    const Channels out = node.render(twoSides(24000));
    AUD_CHECK(peak(out[0]) > 0.1f);
    AUD_CHECK(largestDifference({out[0]}, {out[1]}) == 0.0);
  }
}

AUD_TEST(width_follows_a_ramp) {
  // A ramp over the whole signal: the echoes end in the middle.
  for (const std::string& id : kDelays) {
    Instance node(id);
    setUp(node, 1.0f, 1.0f);
    const Channels out =
        node.render(twoSides(96000), {}, false,
                    {paramEvent(node.type, "width", 0.0f, 48000, 24000)});
    const auto apart = [&](size_t from, size_t to) {
      double largest = 0;
      for (size_t i = from; i < to; ++i) {
        largest = std::max(largest, std::fabs(static_cast<double>(out[0][i]) - out[1][i]));
      }
      return largest;
    };
    AUD_CHECK(apart(12000, 24000) > 0.1);
    AUD_CHECK(apart(45000, 51000) < 0.7 * apart(12000, 24000));
    AUD_CHECK(apart(45000, 51000) > 0.3 * apart(12000, 24000));
    AUD_CHECK(apart(77000, 96000) < 1e-3);
  }
}
