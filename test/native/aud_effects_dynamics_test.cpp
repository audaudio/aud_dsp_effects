// @license
// Copyright (c) Audanika. All Rights Reserved.
//
// Use of this source code is governed by terms that can be
// found in the LICENSE file in the root of this package.

// The native tests of the compressor and the gate: the static curve, the
// times, both sides linked, the hold and the two thresholds of the gate,
// and the messages with the reduction.

#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include "aud_effects_response.hpp"

using namespace aud_effects_test;

namespace {

double gainOf(double db) { return std::pow(10.0, db / 20.0); }

// The output of the published curve for a level of `x` dBFS.
double staticCurve(double x, double threshold, double ratio, double knee) {
  if (2 * (x - threshold) < -knee) return x;
  if (2 * std::fabs(x - threshold) <= knee && knee > 0) {
    return x + (1 / ratio - 1) * std::pow(x - threshold + knee / 2, 2) / (2 * knee);
  }
  return threshold + (x - threshold) / ratio;
}

// A constant magnitude that turns its sign every frame.
std::vector<float> square(double level, size_t frames) {
  std::vector<float> samples(frames);
  for (size_t i = 0; i < frames; ++i) {
    samples[i] = static_cast<float>(i % 2 == 0 ? level : -level);
  }
  return samples;
}

// A host that keeps the messages of a node.
struct Mailbox {
  std::vector<float> reductions;
  std::vector<void*> senders;
  AudHostApi api{};

  Mailbox() {
    api.struct_size = sizeof(AudHostApi);
    api.host = this;
    api.emit_message = [](void* host, void* instance, const AudMessage* message) {
      auto* box = static_cast<Mailbox*>(host);
      AUD_CHECK(std::string(message->path) == "/reduction");
      AUD_CHECK(message->num_args == 1);
      AUD_CHECK(message->args[0].type == AUD_ARG_FLOAT);
      box->reductions.push_back(message->args[0].value.f);
      box->senders.push_back(instance);
    };
    // The test calls it on the audio thread of the node under test.
    reductions.reserve(1024);
    senders.reserve(1024);
  }
};

}  // namespace

// ############################################################################
// Compressor

AUD_TEST(compressor_follows_its_static_curve) {
  double worst = 0;
  double worstSine = 0;
  for (double ratio : {2.0, 4.0, 20.0}) {
    for (double knee : {0.0, 12.0}) {
      for (double level = -60.0; level <= 0.0; level += 3.0) {
        for (bool isSine : {false, true}) {
          Instance node(AUD_DSP_EFFECTS_COMPRESSOR_TYPE_ID);
          node.set("threshold", -24.0f);
          node.set("ratio", static_cast<float>(ratio));
          node.set("knee", static_cast<float>(knee));
          node.set("attack", 0.005f);
          const float amplitude = static_cast<float>(gainOf(level));
          const Channels out = node.renderSignal(
              isSine ? sine(1000.0, 24000, amplitude) : square(amplitude, 24000));
          const double answer = toDecibels(peak(out[0], 20000));
          const double difference =
              std::fabs(answer - staticCurve(level, -24.0, ratio, knee));
          (isSine ? worstSine : worst) =
              std::max(isSine ? worstSine : worst, difference);
        }
      }
    }
  }
  if (worst > 0.01 || worstSine > 0.5) {
    std::printf("  %g dB off, with a sine %g dB\n", worst, worstSine);
  }
  AUD_CHECK(worst <= 0.01);
  AUD_CHECK(worstSine <= 0.5);
}

AUD_TEST(compressor_takes_its_time) {
  // From -40 to 0 dBFS and back, 20 dB of reduction in between.
  const size_t up = 9600;
  const size_t down = 9600 + 96000;
  std::vector<float> signal = square(gainOf(-40), down + 96000);
  const std::vector<float> loud = square(1.0, down);
  std::copy(loud.begin() + up, loud.end(), signal.begin() + up);
  for (double seconds : {0.002, 0.05}) {
    Instance node(AUD_DSP_EFFECTS_COMPRESSOR_TYPE_ID);
    node.set("threshold", -20.0f);
    node.set("ratio", 20.0f);
    node.set("knee", 0.0f);
    // The release passes the attack too: next to nothing hides it.
    node.set("attack", static_cast<float>(seconds));
    node.set("release", 0.1f);
    const Channels out = node.renderSignal(signal);
    const auto reduction = [&](size_t i) {
      return toDecibels(std::fabs(signal[i])) - toDecibels(std::fabs(out[0][i]));
    };
    const double most = reduction(down - 1);
    AUD_CHECK_NEAR(most, 19.0, 0.01);
    size_t attacked = up;
    while (reduction(attacked) < 0.63212 * most) attacked += 1;
    AUD_CHECK_NEAR(static_cast<double>(attacked - up + 1), seconds * kRate,
                   0.05 * seconds * kRate);
    if (seconds > 0.01) continue;
    size_t released = down;
    while (reduction(released) > 0.36788 * most) released += 1;
    AUD_CHECK_NEAR(static_cast<double>(released - down), 0.1 * kRate,
                   0.05 * 0.1 * kRate);
  }
}

AUD_TEST(compressor_links_both_sides) {
  Instance node(AUD_DSP_EFFECTS_COMPRESSOR_TYPE_ID);
  node.set("threshold", -40.0f);
  const Channels in = {square(0.5, 9600), square(0.05, 9600)};
  const Channels out = node.render(in);
  const double left = out[0][9000] / in[0][9000];
  AUD_CHECK(left < 0.2);
  AUD_CHECK_NEAR(out[1][9000] / in[1][9000], left, 1e-6);
}

AUD_TEST(compressor_adds_its_makeup_and_mixes) {
  const std::vector<float> signal = square(0.5, 24000);
  const double level = toDecibels(0.5);
  const double wet = gainOf(staticCurve(level, -24.0, 4.0, 6.0) + 6.0);
  for (double mix : {0.0, 0.5, 1.0}) {
    Instance node(AUD_DSP_EFFECTS_COMPRESSOR_TYPE_ID);
    node.set("threshold", -24.0f);
    node.set("makeup", 6.0f);
    node.set("mix", static_cast<float>(mix));
    const Channels out = node.renderSignal(signal);
    AUD_CHECK_NEAR(peak(out[0], 20000), (1 - mix) * 0.5 + mix * wet, 1e-4);
  }
  // Nothing to compress, nothing to add: the input.
  Instance idle(AUD_DSP_EFFECTS_COMPRESSOR_TYPE_ID);
  const std::vector<float> quiet = chord(9600, 0.05f);
  AUD_CHECK(largestDifference(idle.renderSignal(quiet), {quiet, quiet}) == 0.0);
}

AUD_TEST(compressor_survives_what_is_no_number) {
  Instance node(AUD_DSP_EFFECTS_COMPRESSOR_TYPE_ID);
  std::vector<float> broken = chord(9600, 0.5f);
  broken[1000] = std::nanf("");
  broken[2000] = INFINITY;
  node.renderSignal(broken);
  AUD_CHECK(allFinite(node.renderSignal(chord(9600, 0.5f))));
}

// ############################################################################
// Gate

AUD_TEST(gate_lets_a_burst_through_and_lowers_the_noise) {
  // A noise 60 dB down, a burst at -6 dBFS from 0.5 to 1 s.
  std::vector<float> signal = square(gainOf(-60), 96000);
  const std::vector<float> burst = square(0.5, 24000);
  std::copy(burst.begin(), burst.end(), signal.begin() + 24000);
  for (double range : {12.0, 40.0, 80.0}) {
    Instance node(AUD_DSP_EFFECTS_GATE_TYPE_ID);
    node.set("range", static_cast<float>(range));
    const Channels out = node.renderSignal(signal);
    const auto change = [&](size_t i) {
      return toDecibels(std::fabs(out[0][i])) - toDecibels(std::fabs(signal[i]));
    };
    AUD_CHECK_NEAR(change(20000), -range, 0.01);
    AUD_CHECK_NEAR(change(90000), -range, 0.01);
    // The burst itself is the input, once the attack of 1 ms is over.
    AUD_CHECK(change(24000 + 24) < -0.4 * range);
    for (size_t i = 24000 + 50; i < 48000; ++i) AUD_CHECK(out[0][i] == signal[i]);
  }
}

AUD_TEST(gate_holds_and_closes_in_its_time) {
  std::vector<float> signal = square(gainOf(-60), 96000);
  const std::vector<float> burst = square(0.5, 24000);
  std::copy(burst.begin(), burst.end(), signal.begin());
  for (double hold : {0.0, 0.05, 0.5}) {
    Instance node(AUD_DSP_EFFECTS_GATE_TYPE_ID);
    node.set("range", 60.0f);
    node.set("hold", static_cast<float>(hold));
    node.set("release", 0.2f);
    const Channels out = node.renderSignal(signal);
    const auto change = [&](size_t i) {
      return toDecibels(std::fabs(out[0][i])) - toDecibels(std::fabs(signal[i]));
    };
    size_t closing = 24000;
    while (out[0][closing] == signal[closing]) closing += 1;
    AUD_CHECK_NEAR(static_cast<double>(closing), 24000 + hold * kRate, 16);
    // The gain falls by the range in the release, in a straight line in dB.
    AUD_CHECK_NEAR(change(closing + 4800), -30.0, 0.1);
    AUD_CHECK(change(closing + 9500) > -59.9);
    AUD_CHECK_NEAR(change(closing + 9616), -60.0, 0.01);
  }
}

AUD_TEST(gate_does_not_chatter_between_its_two_levels) {
  // 2 dB below the threshold: closed before it was louder, open after it.
  std::vector<float> signal = square(gainOf(-42), 72000);
  const std::vector<float> loud = square(gainOf(-39), 2400);
  std::copy(loud.begin(), loud.end(), signal.begin() + 24000);
  Instance node(AUD_DSP_EFFECTS_GATE_TYPE_ID);
  node.set("hold", 0.0f);
  const Channels out = node.renderSignal(signal);
  AUD_CHECK(peak(out[0], 0, 24000) <= 1e-4f * peak(signal, 0, 24000) * 1.001f);
  for (size_t i = 24100; i < signal.size(); ++i) {
    AUD_CHECK(out[0][i] == signal[i]);
  }
}

AUD_TEST(gate_links_both_sides) {
  Instance node(AUD_DSP_EFFECTS_GATE_TYPE_ID);
  const Channels in = {square(gainOf(-60), 9600), square(0.5, 9600)};
  const Channels out = node.render(in);
  AUD_CHECK(out[0][9000] == in[0][9000] && out[1][9000] == in[1][9000]);
}

AUD_TEST(gate_without_a_range_changes_nothing) {
  Instance node(AUD_DSP_EFFECTS_GATE_TYPE_ID);
  node.set("range", 0.0f);
  const std::vector<float> quiet = chord(9600, 0.001f);
  AUD_CHECK(largestDifference(node.renderSignal(quiet), {quiet, quiet}) == 0.0);
}

AUD_TEST(gate_reports_how_far_it_is_closed) {
  Mailbox box;
  Instance node(AUD_DSP_EFFECTS_GATE_TYPE_ID, kRate, 256, 2, 0, &box.api);
  node.set("range", 30.0f);
  node.set("interval", 0.1f);
  node.renderSignal(square(gainOf(-60), 48000));
  AUD_CHECK(box.reductions.size() == 10);
  AUD_CHECK_NEAR(box.reductions.back(), 30.0, 0.01);
  node.renderSignal(square(0.5, 48000));
  AUD_CHECK(box.reductions.back() == 0.0f);
}

// ############################################################################
// The messages

AUD_TEST(dynamics_report_their_reduction) {
  for (const char* id : {AUD_DSP_EFFECTS_COMPRESSOR_TYPE_ID, AUD_DSP_EFFECTS_GATE_TYPE_ID}) {
    Mailbox box;
    Instance node(id, kRate, 256, 2, 0, &box.api);
    // By default nothing is sent.
    const std::vector<float> signal = square(0.5, 48000);
    node.renderSignal(signal);
    AUD_CHECK(box.reductions.empty());
    node.set("interval", 0.05f);
    const Channels out = node.renderSignal(signal);
    AUD_CHECK(box.reductions.size() == 20);
    AUD_CHECK(box.senders.front() == node.node);
    const double reduction = toDecibels(0.5) - toDecibels(peak(out[0], 40000));
    AUD_CHECK_NEAR(box.reductions.back(), reduction, 0.1);
    // At most 60 a second.
    node.set("interval", 0.001f);
    box.reductions.clear();
    node.renderSignal(signal);
    AUD_CHECK(box.reductions.size() == 60);
    // A bypassed node reduces nothing and says so.
    node.set("bypass", 1.0f);
    node.renderSignal(signal);
    AUD_CHECK(box.reductions.back() == 0.0f);
  }
}
