// @license
// Copyright (c) Audanika. All Rights Reserved.
//
// Use of this source code is governed by terms that can be
// found in the LICENSE file in the root of this package.

// The native tests of the saturation: its harmonics against the series of
// the hyperbolic tangent, the false tones, the dry signal and the latency
// the engine aligns a parallel path with.

#include <cmath>
#include <cstdint>
#include <vector>

#include "aud_effects_response.hpp"

using namespace aud_effects_test;

namespace {

constexpr uint32_t kLatency = 30;

// The part of `x` at `hz`, as an amplitude; `x` holds whole periods.
double partAt(const std::vector<float>& x, double hz, double rate) {
  return 2.0 * std::pow(10.0, measured(x, 1.0, hz, rate) / 20.0) /
         static_cast<double>(x.size());
}

// The amplitude of harmonic `n` of tanh(`amplitude` * sin(t)), by the sum
// over one period.
double harmonicOfTanh(double amplitude, int n) {
  constexpr int kSteps = 4096;
  double sum = 0;
  for (int i = 0; i < kSteps; ++i) {
    const double t = 2 * kPi * i / kSteps;
    sum += std::tanh(amplitude * std::sin(t)) * std::sin(n * t);
  }
  return std::fabs(2 * sum / kSteps);
}

// One second of a sine from the node, whose first second is dropped.
std::vector<float> saturated(double hz, float amplitude, float drive) {
  Instance node(AUD_DSP_EFFECTS_SATURATION_TYPE_ID);
  node.set("drive", drive);
  const Channels out = node.renderSignal(sine(hz, 96000, amplitude));
  return std::vector<float>(out[0].begin() + 48000, out[0].end());
}

}  // namespace

// ############################################################################
// The curve

AUD_TEST(saturation_adds_the_harmonics_of_the_tangent) {
  for (float drive : {0.0f, 12.0f, 24.0f}) {
    const std::vector<float> out = saturated(1000.0, 0.5f, drive);
    const double amplitude = 0.5 * std::pow(10.0, drive / 20.0);
    for (int n : {1, 3, 5}) {
      const double answer = toDecibels(partAt(out, 1000.0 * n, kRate));
      const double expected = toDecibels(harmonicOfTanh(amplitude, n));
      if (std::fabs(answer - expected) > 0.1) {
        std::printf("  drive %g, harmonic %d: %g dB, not %g dB\n", drive, n,
                    answer, expected);
      }
      AUD_CHECK_NEAR(answer, expected, 0.1);
    }
    // An odd curve adds no even harmonic.
    AUD_CHECK(toDecibels(partAt(out, 2000.0, kRate)) < -100.0);
  }
}

AUD_TEST(saturation_keeps_false_tones_away) {
  // 5 kHz at -6 dBFS under the highest drive: what is not a harmonic below
  // 20 kHz folded down.
  const std::vector<float> out = saturated(5000.0, 0.5f, 24.0f);
  const double loudest = partAt(out, 5000.0, kRate);
  double worst = -200;
  for (int hz = 100; hz <= 20000; hz += 100) {
    if (hz % 5000 == 0 && (hz / 5000) % 2 == 1) continue;
    worst = std::max(worst, toDecibels(partAt(out, hz, kRate) / loudest));
  }
  if (worst > -60.0) std::printf("  a false tone of %g dB\n", worst);
  AUD_CHECK(worst <= -60.0);
}

// ############################################################################
// The mix and the latency

AUD_TEST(saturation_without_a_mix_is_the_input_later) {
  const Channels in = {chord(9600, 0.5f), chord(9600, 0.5f, kRate, 0.9)};
  Instance node(AUD_DSP_EFFECTS_SATURATION_TYPE_ID);
  node.set("mix", 0.0f);
  AUD_CHECK(node.latency() == kLatency && node.tail() == 2 * kLatency);
  AUD_CHECK(largestDifference(node.render(in, {1, 33, 256}),
                              delayed(in, kLatency)) <= 1e-5);
}

AUD_TEST(saturation_mixes_in_time) {
  // So quiet that the curve is a line: the saturated signal lies on the dry
  // one at every mix.
  const Channels in(2, sine(3000.0, 9600, 0.001f));
  for (float mix : {0.3f, 1.0f}) {
    Instance node(AUD_DSP_EFFECTS_SATURATION_TYPE_ID);
    node.set("drive", 0.0f);
    node.set("mix", mix);
    const Channels out = node.render(in);
    const Channels dry = delayed(in, kLatency);
    double worst = 0;
    for (size_t i = 100; i < out[0].size(); ++i) {
      worst = std::max(worst, std::fabs(static_cast<double>(out[0][i]) - dry[0][i]));
    }
    AUD_CHECK(worst <= 1e-6);
  }
}

AUD_TEST(saturation_rings_as_long_as_its_filters) {
  Instance node(AUD_DSP_EFFECTS_SATURATION_TYPE_ID);
  const Channels out = node.renderSignal(impulse(4800, 100, 0.5f));
  AUD_CHECK(peak(out[0], 100 + 2 * kLatency + 1) == 0.0f);
  AUD_CHECK(peak(out[0], 100, 101 + 2 * kLatency) == std::fabs(out[0][100 + kLatency]));
}

AUD_TEST(saturation_moves_its_drive_without_a_step) {
  const Channels in(2, sine(440.0, 24000, 0.1f));
  Instance node(AUD_DSP_EFFECTS_SATURATION_TYPE_ID);
  node.set("drive", 0.0f);
  const Channels out = node.render(
      in, {}, false, {paramEvent(node.type, "drive", 24.0f, 2400, 9001)});
  Instance loud(AUD_DSP_EFFECTS_SATURATION_TYPE_ID);
  loud.set("drive", 24.0f);
  const double most = largestBend(loud.render(in)[0], 4800);
  AUD_CHECK(largestBend(out[0], 4800) <= most + 1e-3);
}

AUD_TEST(saturation_is_aligned_with_a_parallel_path) {
  // The input runs through the node and past it; with `mix` 0 the engine
  // adds the same signal twice.
  Graph g;
  const int32_t node = g.node(AUD_DSP_EFFECTS_SATURATION_TYPE_ID);
  g.param(node, AUD_SATURATION_PARAM_MIX, 0.0f);
  g.chain({node});
  AUD_CHECK(aud_graph_node_latency(g.graph, node) == kLatency);
  AUD_CHECK(aud_graph_begin(g.graph) == AUD_OK);
  AUD_CHECK(aud_graph_connect(g.graph, AUD_GRAPH_NODE, 0, AUD_GRAPH_NODE, 0, 0) ==
            AUD_OK);
  AUD_CHECK(aud_graph_commit(g.graph) > 0);
  const Channels quiet = {silence(4800), silence(4800)};
  g.renderOffline(quiet);
  const Channels in = {chord(9600, 0.25f), chord(9600, 0.25f, kRate, 0.9)};
  const Channels out = g.renderOffline(in);
  Channels twice = delayed(in, kLatency);
  for (auto& channel : twice) {
    for (float& sample : channel) sample *= 2;
  }
  AUD_CHECK(largestDifference(out, twice) <= 1e-5);
}
