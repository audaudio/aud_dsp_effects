// @license
// Copyright (c) Audanika. All Rights Reserved.
//
// Use of this source code is governed by terms that can be
// found in the LICENSE file in the root of this package.

// The native tests of the bypass every effect node has: the fade frame by
// frame against the two signals it blends, at every block size, a switch
// back in the middle of a fade, the latency, the state a bypassed node
// forgets, and the steps a switch leaves in a sine.

#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include "aud_effects_fixture.hpp"

using namespace aud_effects_test;

namespace {

// The frames of the fade at 48 kHz: 5 ms.
constexpr int64_t kFade = 240;

const uint32_t kBlocks[] = {1, 33, 256, 512};

// Where the switches fall: no multiple of a block, and at least 16 frames
// into every block larger than one frame.
constexpr size_t kSwitch = 3001;

// The share of the dry signal `place` frames into the fade.
double shareAt(int64_t place) {
  const double at = static_cast<double>(std::min(std::max<int64_t>(place, 0), kFade));
  return 0.5 - 0.5 * std::cos(kPi * at / static_cast<double>(kFade));
}

Channels input(size_t frames) {
  return {chord(frames, 0.5f), chord(frames, 0.5f, kRate, 0.9)};
}

// `in` later by `frames`.
Channels delayed(const Channels& in, uint32_t frames) {
  Channels out = in;
  for (size_t c = 0; c < in.size(); ++c) {
    for (size_t i = 0; i < in[c].size(); ++i) {
      out[c][i] = i < frames ? 0.0f : in[c][i - frames];
    }
  }
  return out;
}

// The frames of `in` from `from` on.
Channels from(const Channels& in, size_t from) {
  Channels out;
  for (const auto& channel : in) {
    out.emplace_back(channel.begin() + static_cast<std::ptrdiff_t>(from),
                     channel.end());
  }
  return out;
}

// The largest change of the slope between neighbouring frames.
double largestBend(const std::vector<float>& x, size_t first, size_t last) {
  double result = 0;
  for (size_t i = first + 2; i < last; ++i) {
    result = std::max(
        result, std::fabs(static_cast<double>(x[i]) - 2.0 * x[i - 1] + x[i - 2]));
  }
  return result;
}

TimedEvent bypassAt(const Instance& node, bool on, size_t frame) {
  return paramEvent(node.type, "bypass", on ? 1.0f : 0.0f, 0, frame);
}

// Checks `out` against the blend of `wet` and `dry` whose place is
// `placeAt(frame)`.
template <class Place>
void checkBlend(const std::string& id, uint32_t block, const Channels& out,
                const Channels& wet, const Channels& dry, Place placeAt) {
  double worst = 0;
  size_t where = 0;
  for (size_t c = 0; c < out.size(); ++c) {
    for (size_t i = 0; i < out[c].size(); ++i) {
      const double share = shareAt(placeAt(static_cast<int64_t>(i)));
      const double expected = (1 - share) * wet[c][i] + share * dry[c][i];
      const double difference = std::fabs(out[c][i] - expected);
      if (difference > worst) {
        worst = difference;
        where = i;
      }
    }
  }
  if (worst > 1e-6) {
    std::printf("  %s, blocks of %u: %g off at frame %zu\n", id.c_str(), block,
                worst, where);
  }
  AUD_CHECK(worst <= 1e-6);
}

}  // namespace

// ############################################################################
// The fade

AUD_TEST(bypass_is_the_last_parameter_of_every_node) {
  for (const std::string& id : typeIds()) {
    const AudNodeDescriptor* d = typeOf(id);
    const AudParamDescriptor& last = d->params[d->num_params - 1];
    AUD_CHECK(std::string(last.id) == "bypass");
    AUD_CHECK(last.flags == (AUD_PARAM_AUTOMATABLE | AUD_PARAM_BOOLEAN));
    AUD_CHECK(last.default_value == 0.0f);
  }
}

AUD_TEST(bypass_fades_to_the_delayed_input) {
  const Channels in = input(9600);
  for (const std::string& id : typeIds()) {
    for (uint32_t block : kBlocks) {
      Instance reference(id, kRate, 512);
      Instance node(id, kRate, 512);
      const Channels wet = reference.render(in, {block});
      const Channels dry = delayed(in, node.latency());
      const Channels out =
          node.render(in, {block}, false, {bypassAt(node, true, kSwitch)});
      checkBlend(id, block, out, wet, dry, [](int64_t i) {
        return i - static_cast<int64_t>(kSwitch) + 1;
      });
    }
  }
}

AUD_TEST(bypass_fades_back_to_a_fresh_effect) {
  const Channels in = input(9600);
  for (const std::string& id : typeIds()) {
    for (uint32_t block : kBlocks) {
      Instance fresh(id, kRate, 512);
      Instance node(id, kRate, 512);
      const int64_t latency = node.latency();
      node.set("bypass", 1.0f);
      const Channels started = fresh.render(from(in, kSwitch), {block});
      Channels wet(started.size(), silence(kSwitch));
      for (size_t c = 0; c < wet.size(); ++c) {
        wet[c].insert(wet[c].end(), started[c].begin(), started[c].end());
      }
      const Channels dry = delayed(in, node.latency());
      const Channels out =
          node.render(in, {block}, false, {bypassAt(node, false, kSwitch)});
      // The effect has nothing to say before its latency is over.
      checkBlend(id, block, out, wet, dry, [latency](int64_t i) {
        const int64_t since = i - static_cast<int64_t>(kSwitch) - latency + 1;
        return kFade - std::max<int64_t>(since, 0);
      });
    }
  }
}

AUD_TEST(bypass_turns_around_in_the_middle_of_a_fade) {
  const Channels in = input(9600);
  constexpr int64_t on = kSwitch;
  for (const std::string& id : typeIds()) {
    Instance reference(id);
    Instance node(id);
    const Channels wet = reference.render(in);
    const Channels dry = delayed(in, node.latency());
    // On for 100 frames, off again: the effect never stopped.
    const Channels out = node.render(
        in, {}, false, {bypassAt(node, true, kSwitch), bypassAt(node, false, kSwitch + 100)});
    checkBlend(id, 256, out, wet, dry, [](int64_t i) {
      return i < on + 100 ? i - on + 1 : 100 - (i - on - 100 + 1);
    });
  }
}

AUD_TEST(bypass_applies_at_once_before_the_first_render) {
  const Channels in = input(4800);
  for (const std::string& id : typeIds()) {
    Instance node(id);
    node.set("bypass", 1.0f);
    const Channels dry = delayed(in, node.latency());
    AUD_CHECK(node.tail() == node.latency());
    AUD_CHECK(largestDifference(node.render(in), dry) == 0.0);
    // And after a reset, in both directions.
    node.set("bypass", 0.0f);
    node.reset();
    Instance fresh(id);
    AUD_CHECK(largestDifference(node.render(in), fresh.render(in)) == 0.0);
    node.reset();
    node.set("bypass", 1.0f);
    AUD_CHECK(largestDifference(node.render(in), dry) == 0.0);
  }
}

AUD_TEST(bypass_renders_in_place_and_from_mono) {
  const std::vector<float> signal = chord(9600, 0.5f);
  for (const std::string& id : typeIds()) {
    Instance separate(id);
    Instance aliased(id);
    Instance mono(id, kRate, 256, 1, 2);
    const std::vector<TimedEvent> events = {bypassAt(separate, true, kSwitch),
                                            bypassAt(separate, false, 6001)};
    const Channels a = separate.renderSignal(signal, {100, 256, 7}, false, events);
    const Channels b = aliased.renderSignal(signal, {100, 256, 7}, true, events);
    const Channels c = mono.renderSignal(signal, {100, 256, 7}, false, events);
    AUD_CHECK(largestDifference(a, b) == 0.0);
    AUD_CHECK(largestDifference(a, c) == 0.0);
  }
}

// ############################################################################
// Latency, tail and state

AUD_TEST(bypass_keeps_the_latency) {
  for (const std::string& id : typeIds()) {
    for (float bypass : {0.0f, 1.0f}) {
      Instance node(id);
      const uint32_t latency = node.latency();
      node.set("bypass", bypass);
      const Channels out = node.renderSignal(impulse(4800, 100, 0.25f));
      AUD_CHECK(node.latency() == latency);
      AUD_CHECK(firstAbove(out[0], 1e-6f) == 100 + latency);
    }
  }
}

AUD_TEST(bypassed_node_forgets_what_it_held) {
  for (const std::string& id : typeIds()) {
    Instance node(id);
    if (node.index("mix") >= 0) node.set("mix", 1.0f);
    const uint32_t tail = node.tail();
    node.renderSignal(chord(9600, 0.5f));
    node.set("bypass", 1.0f);
    // The fade is not over yet: the effect still rings.
    node.renderSignal(silence(200));
    AUD_CHECK(node.tail() == tail);
    const Channels fading = node.renderSignal(silence(256));
    AUD_CHECK(node.tail() == node.latency());
    AUD_CHECK(peak(fading[0], 40 + node.latency()) == 0.0f);
    node.set("bypass", 0.0f);
    const Channels back = node.renderSignal(silence(48000));
    AUD_CHECK(peak(back[0]) == 0.0f && peak(back[1]) == 0.0f);
    AUD_CHECK(node.tail() == tail);
  }
}

// ############################################################################
// Clicks

AUD_TEST(bypass_leaves_no_step_in_a_sine) {
  const Channels in(2, sine(110.0, 24000, 0.5f));
  const size_t on = 9001;
  const size_t off = 15001;
  for (const std::string& id : typeIds()) {
    Instance reference(id);
    Instance fresh(id);
    Instance node(id);
    const Channels wet = reference.render(in);
    const Channels started = fresh.render(from(in, off));
    const Channels out = node.render(
        in, {}, false, {bypassAt(node, true, on), bypassAt(node, false, off)});
    for (size_t c = 0; c < 2; ++c) {
      const double dry = largestBend(in[c], 0, in[c].size());
      const double effect = std::max(largestBend(wet[c], 1000, wet[c].size()),
                                     largestBend(started[c], node.latency(),
                                                 started[c].size()));
      const double bend = largestBend(out[c], on - 100, out[c].size());
      // -80 dBFS above the bends of the two signals.
      if (bend > std::max(dry, effect) + 1e-4) {
        std::printf("  %s bends by %g; dry %g, wet %g\n", id.c_str(), bend, dry,
                    effect);
      }
      AUD_CHECK(bend <= std::max(dry, effect) + 1e-4);
    }
  }
}

// ############################################################################
// The engine

AUD_TEST(bypass_changes_neither_latency_nor_output_time_on_the_engine) {
  Graph g;
  std::vector<int32_t> nodes;
  for (const std::string& id : typeIds()) nodes.push_back(g.node(id.c_str()));
  g.chain(nodes);
  const int32_t latency = aud_graph_output_latency(g.graph);
  AUD_CHECK(latency >= 72);
  const Channels in = input(24000);
  g.renderLive(in);
  // Every node of the chain bypassed: the input, later by the latency.
  for (size_t n = 0; n < nodes.size(); ++n) {
    const AudNodeDescriptor* type = typeOf(typeIds()[n]);
    g.param(nodes[n], static_cast<uint32_t>(paramIndex(type, "bypass")), 1.0f);
  }
  g.renderLive(in);
  AUD_CHECK(aud_graph_output_latency(g.graph) == latency);
  g.renderLive({silence(4800), silence(4800)});
  const Channels out = g.renderLive(in);
  AUD_CHECK(largestDifference(out, delayed(in, static_cast<uint32_t>(latency))) ==
            0.0);
}
