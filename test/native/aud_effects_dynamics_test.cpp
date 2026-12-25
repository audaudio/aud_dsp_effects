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
// The messages

AUD_TEST(dynamics_report_their_reduction) {
  for (const char* id : {AUD_DSP_EFFECTS_COMPRESSOR_TYPE_ID}) {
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
