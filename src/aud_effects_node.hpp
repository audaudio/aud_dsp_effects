// @license
// Copyright (c) Audanika. All Rights Reserved.
//
// Use of this source code is governed by terms that can be
// found in the LICENSE file in the root of this package.

// What the effect nodes of the package share (ticket 28): a base on
// AudNodeBase of aud_audio_core that clamps the parameters to their
// descriptors, allocates in prepare only, reads a mono or a stereo input and
// publishes the tail for the control thread, and fades a bypass; the vtable of
// a node type; and the small building blocks of the nodes - a sine oscillator without a sine
// per frame, a smoother, the flush of tiny values against denormals.

#ifndef AUD_EFFECTS_NODE_HPP
#define AUD_EFFECTS_NODE_HPP

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <new>
#include <vector>

#include "aud_abi.h"
#include "aud_node_base.hpp"
#include "aud_param_ramp.hpp"

namespace aud_effects {

// ############################################################################
// Constants

// The vendor of every node type of the package.
constexpr const char* kVendor = "Audanika";

// The capabilities every node type of the package declares.
constexpr uint32_t kCapabilities = AUD_NODE_CAP_IN_PLACE |
                                   AUD_NODE_CAP_VARIABLE_BLOCK |
                                   AUD_NODE_CAP_EVENTS | AUD_NODE_CAP_TAIL;

// The flags of a ramped, a stepped and a boolean parameter.
constexpr uint32_t kRamped = AUD_PARAM_AUTOMATABLE | AUD_PARAM_RAMPED;
constexpr uint32_t kStepped = AUD_PARAM_AUTOMATABLE | AUD_PARAM_STEPPED;
constexpr uint32_t kBoolean = AUD_PARAM_AUTOMATABLE | AUD_PARAM_BOOLEAN;

// The most channels a node of the package has.
constexpr uint32_t kMaxChannels = 16;

// The longest tail a node reports, in seconds.
constexpr double kMaxTailSeconds = 30.0;

// The frames of a chunk over which a node holds coefficients it derives
// from a ramped parameter.
constexpr uint32_t kControlFrames = 32;

// The length of the fade of a bypass in seconds.
constexpr double kBypassSeconds = 0.005;

constexpr double kPi = 3.14159265358979323846;

// The parameter every node of the package ends with: a switch that hands
// the input through.
constexpr AudParamDescriptor kBypassParam = {
    sizeof(AudParamDescriptor), "bypass", "Bypass", "", 0.0f, 1.0f, 0.0f,
    kBoolean, 0, 0};

// The input of the reverbs and the delays: mono or stereo.
constexpr AudBusDescriptor kStereoInputs[] = {
    {sizeof(AudBusDescriptor), "in", "Input", AUD_BUS_MAIN, 1, 2, 2},
};

// The output of the reverbs and the delays: stereo.
constexpr AudBusDescriptor kStereoOutputs[] = {
    {sizeof(AudBusDescriptor), "out", "Output", AUD_BUS_MAIN, 2, 2, 2},
};

// ############################################################################
// Building blocks

// `x`, or 0 when its magnitude is below 1e-15 (-300 dBFS), so that a
// decaying feedback path never reaches the denormal range, where some CPUs
// slow down. A comparison, which compiles to a select: adding and
// subtracting a constant would round tiny values up to its quantum, and a
// loop with a gain above 0.5 would then cycle there for ever.
inline float flush(float x) { return std::fabs(x) < 1e-15f ? 0.0f : x; }

// `value` within `low` and `high`.
inline float clampTo(float value, float low, float high) {
  return value < low ? low : (value > high ? high : value);
}

// `value` within the range of the parameter `d`; a value that is no number
// counts as the default.
inline float clampedTo(const AudParamDescriptor& d, float value) {
  if (std::isnan(value)) return d.default_value;
  return clampTo(value, d.min_value, d.max_value);
}

// `frames` rounded up and capped at kMaxTailSeconds at `sampleRate`.
inline uint32_t tailFrames(double frames, double sampleRate) {
  const double cap = std::ceil(kMaxTailSeconds * sampleRate);
  const double rounded = std::ceil(frames);
  if (!(rounded < cap)) return static_cast<uint32_t>(cap);
  return rounded > 0 ? static_cast<uint32_t>(rounded) : 0;
}

// A sine and a cosine at a frequency: a rotation of a unit vector per frame,
// so that no frame calls the sine; renormalize() keeps its length at 1. The
// same input renders the same output on every platform.
class AudQuadratureOscillator {
 public:
  // Sets the frequency in Hz at `sampleRate`; the phase continues.
  void setFrequency(double frequency, double sampleRate) {
    const double increment = 2.0 * kPi * frequency / sampleRate;
    cosStep_ = std::cos(increment);
    sinStep_ = std::sin(increment);
  }

  // Restarts at phase 0: sine 0, cosine 1.
  void restart() {
    sin_ = 0.0;
    cos_ = 1.0;
  }

  // Advances by one frame.
  void advance() {
    const double s = sin_ * cosStep_ + cos_ * sinStep_;
    const double c = cos_ * cosStep_ - sin_ * sinStep_;
    sin_ = s;
    cos_ = c;
  }

  // Pulls the vector back onto the unit circle; once per block is enough.
  void renormalize() {
    const double k = 1.5 - 0.5 * (sin_ * sin_ + cos_ * cos_);
    sin_ *= k;
    cos_ *= k;
  }

  double sine() const { return sin_; }
  double cosine() const { return cos_; }

 private:
  double sin_ = 0.0;
  double cos_ = 1.0;
  double sinStep_ = 0.0;
  double cosStep_ = 1.0;
};

// A one-pole glide of a value towards a target, e.g. a delay time, so that
// a jump of the target does not click.
class AudSmoother {
 public:
  // Sets the time constant in seconds at `sampleRate`.
  void setTime(double seconds, double sampleRate) {
    coefficient_ = 1.0 - std::exp(-1.0 / (seconds * sampleRate));
  }

  // Jumps to `value`.
  void reset(double value) { value_ = value; }

  // Moves one frame towards `target` and returns the new value.
  double next(double target) {
    const double difference = target - value_;
    value_ = std::fabs(difference) < 1e-9 ? target
                                          : value_ + difference * coefficient_;
    return value_;
  }

  double value() const { return value_; }

 private:
  double value_ = 0.0;
  double coefficient_ = 1.0;
};

// A linear gain of a value in dB, calculated again only when it changes.
struct AudDecibels {
  float db = 1e30f;
  float linear = 1.0f;

  float of(float value) {
    if (value != db) {
      db = value;
      linear = static_cast<float>(std::pow(10.0, value / 20.0));
    }
    return linear;
  }
};

// ############################################################################
// The base of a node

// A node of the package: its parameters clamped to the descriptors, the
// input as a pair of channels, the tail published for the control thread and
// the bypass. A derived node implements allocate(), renderFrames() and,
// optionally, computeTail(), clear() and latencyAt().
//
// The bypass is the last parameter of every node. Its place moves by one
// step per frame between 0 (the effect) and fadeFrames_ (the dry signal);
// the share of the dry signal is a raised cosine of the place, whose corners
// stay below -80 dBFS where those of a straight line click. A switch back in
// the middle of a fade turns around where it is. The dry signal is delayed by
// the latency of the node, so a bypass moves nothing in time. When the dry
// signal is reached the node clears its state and renders nothing: an old
// echo does not come back later, and a bypassed node costs next to nothing.
// When it comes back a node with a latency first renders as long as its
// latency unheard, since it has nothing to hand out before.
class AudEffectNode : public AudNodeBase {
 public:
  // Creates a node with the parameters `params`, each at its default.
  AudEffectNode(const AudParamDescriptor* params, uint32_t numParams)
      : AudNodeBase(numParams), params_(params), bypass_(numParams - 1) {
    for (uint32_t i = 0; i < numParams; ++i) {
      AudNodeBase::setParam(i, params[i].default_value);
    }
  }

  // [control] Allocates the buffers of the node for `info` into locals and
  // swaps them in, so that a failed allocation keeps the node as it was;
  // then clears the state.
  int32_t prepare(const AudPrepareInfo& info) override {
    if (!(info.sample_rate > 0) || !std::isfinite(info.sample_rate) ||
        info.max_frames == 0) {
      return AUD_ERROR_INVALID_ARGUMENT;
    }
    const uint32_t inputs =
        info.num_input_buses > 0 && info.input_channels != nullptr
            ? info.input_channels[0]
            : 0;
    const uint32_t outputs =
        info.num_output_buses > 0 && info.output_channels != nullptr
            ? info.output_channels[0]
            : 0;
    if (outputs > kMaxChannels) return AUD_ERROR_INVALID_ARGUMENT;
    const uint32_t latency = latencyAt(info.sample_rate);
    const uint32_t fade = std::max(
        1u, static_cast<uint32_t>(kBypassSeconds * info.sample_rate + 0.5));
    try {
      std::vector<float> silence(info.max_frames, 0.0f);
      std::vector<float> dry(static_cast<size_t>(info.max_frames) * outputs);
      std::vector<float> delay(static_cast<size_t>(latency) * outputs);
      std::vector<float> shares(fade + 1);
      for (uint32_t i = 0; i <= fade; ++i) {
        shares[i] =
            static_cast<float>(0.5 - 0.5 * std::cos(kPi * i / fade));
      }
      const int32_t result = allocate(info, inputs, outputs);
      if (result != AUD_OK) return result;
      silence_.swap(silence);
      dry_.swap(dry);
      dryDelay_.swap(delay);
      shares_.swap(shares);
      dryChannels_ = outputs;
      latency_ = latency;
      fadeFrames_ = fade;
    } catch (...) {
      return AUD_ERROR_OUT_OF_MEMORY;
    }
    const int32_t result = AudNodeBase::prepare(info);
    restart();
    refreshTail();
    return result;
  }

  // [realtime] Clears the state: the buffers ring out no more, and a bypass
  // applies without a fade.
  void reset(uint32_t reason) override {
    (void)reason;
    restart();
  }

  // [realtime] Sets a parameter at once; hides the base's, so that the
  // vtable reaches it and the tail follows.
  void setParam(uint32_t index, float value) {
    AudNodeBase::setParam(index, value);
    refreshTail();
  }

  // [control] The tail the node reported last, in frames.
  uint32_t tail() const override {
    return tail_.load(std::memory_order_relaxed);
  }

  // [control] The latency of the prepared node in frames, bypassed or not.
  uint32_t latency() const override { return latency_; }

 protected:
  // [control] Allocates the buffers for `info` with `inputs` and `outputs`
  // channels on the main buses into locals and swaps them in; may throw.
  virtual int32_t allocate(const AudPrepareInfo& info, uint32_t inputs,
                           uint32_t outputs) = 0;

  // The latency of the node at `sampleRate` in frames; 0 by default.
  virtual uint32_t latencyAt(double sampleRate) const {
    (void)sampleRate;
    return 0;
  }

  // [realtime] Clears the state after prepare, on a reset and when a bypass
  // has faded in.
  virtual void clear() {}

  // [realtime] Renders `frames` frames of the main input `in` to the main
  // output `out` from `offset`; `in` and `out` may alias.
  virtual void renderFrames(const AudProcessContext& context,
                            const AudAudioBus& in, const AudAudioBus& out,
                            uint32_t offset, uint32_t frames) = 0;

  // [realtime] Follows the last frame of a block of `frames` frames, bypassed
  // or not.
  virtual void endBlock(uint32_t frames) { (void)frames; }

  // The tail in frames for the targets of the parameters at the prepared
  // sample rate; 0 by default. Runs at the end of every block and when a
  // parameter is set, so it neither allocates nor blocks.
  virtual uint32_t computeTail() const { return 0; }

  // [realtime] Publishes the tail for get_tail on the control thread; a
  // bypassed node hands out what its latency holds back.
  void refreshTail() {
    uint32_t frames = 0;
    if (sampleRate() > 0) frames = bypassed() ? latency_ : computeTail();
    tail_.store(frames, std::memory_order_relaxed);
  }

  // The value of parameter `index` at frame `i` of the sub-range, within
  // its range; a value that is no number counts as the default.
  float paramAt(uint32_t index, uint32_t i) const {
    const AudParamRamp& r = ramp(index);
    const float value = i < r.remaining()
                            ? r.value() + r.step() * static_cast<float>(i)
                            : r.target();
    return clamped(index, value);
  }

  // The target of parameter `index` within its range.
  float targetOf(uint32_t index) const {
    return clamped(index, ramp(index).target());
  }

  // The target of a stepped parameter as its step.
  int stepOf(uint32_t index) const {
    return static_cast<int>(std::floor(targetOf(index) + 0.5f));
  }

  // The shares of a fade without a click by place, from 0 at place 0 to 1 at
  // fadeFrames().
  const float* shares() const { return shares_.data(); }
  uint32_t fadeFrames() const { return fadeFrames_; }

  // Zeros for the prepared largest block: the input of a missing channel.
  const float* silence() const { return silence_.data(); }

  // The pair of input channels from `offset`: the left one twice for a
  // mono input, silence without an input.
  void inputPair(const AudAudioBus& in, uint32_t offset, const float*& left,
                 const float*& right) const {
    if (in.num_channels == 0 || in.channels == nullptr) {
      left = right = silence();
      return;
    }
    left = in.channels[0] + offset;
    right = in.num_channels > 1 ? in.channels[1] + offset : left;
  }

  // `value` clamped to the range of parameter `index`.
  float clamped(uint32_t index, float value) const {
    return clampedTo(params_[index], value);
  }

  void renderRange(const AudProcessContext& context, uint32_t offset,
                   uint32_t frames) override {
    if (context.num_output_buses < 1 || context.outputs == nullptr) return;
    static const AudAudioBus kNoInput = {sizeof(AudAudioBus), 0, nullptr};
    const AudAudioBus& in = context.num_input_buses > 0 &&
                                    context.inputs != nullptr
                                ? context.inputs[0]
                                : kNoInput;
    const AudAudioBus& out = context.outputs[0];
    const bool bypass = bypassWanted();
    if (snap_) {
      snap_ = false;
      place_ = bypass ? fadeFrames_ : 0;
      holdsState_ = !bypass;
    }
    if (bypass) {
      renderBypassed(context, in, out, offset, frames);
    } else if (place_ > 0) {
      renderReturning(context, in, out, offset, frames);
    } else {
      if (latency_ > 0) handDry(in, offset, frames, nullptr);
      renderFrames(context, in, out, offset, frames);
    }
    if (offset + frames >= context.frames) {
      refreshTail();
      endBlock(context.frames);
    }
  }

 private:
  // Whether the parameter asks for the dry signal.
  bool bypassWanted() const { return targetOf(bypass_) > 0.5f; }

  // Whether only the dry signal is heard.
  bool bypassed() const {
    return bypassWanted() && (snap_ || place_ == fadeFrames_);
  }

  // Clears the state and the dry signal; the next render starts at the place
  // the bypass asks for.
  void restart() {
    clear();
    std::fill(dryDelay_.begin(), dryDelay_.end(), 0.0f);
    dryPosition_ = 0;
    unheard_ = 0;
    snap_ = true;
  }

  // The bypass is on: fades the rest of the way, then hands the input
  // through.
  void renderBypassed(const AudProcessContext& context, const AudAudioBus& in,
                      const AudAudioBus& out, uint32_t offset,
                      uint32_t frames) {
    const uint32_t fading = std::min(frames, fadeFrames_ - place_);
    if (fading > 0) {
      keepDry(in, offset, fading);
      renderFrames(context, in, out, offset, fading);
      crossfade(out, offset, 0, fading, 1);
    }
    if (place_ == fadeFrames_ && holdsState_) {
      clear();
      holdsState_ = false;
      unheard_ = 0;
    }
    if (fading < frames) {
      handDry(in, offset + fading, frames - fading, &out);
    }
  }

  // The bypass is off again, but the dry signal is still heard.
  void renderReturning(const AudProcessContext& context, const AudAudioBus& in,
                       const AudAudioBus& out, uint32_t offset,
                       uint32_t frames) {
    if (!holdsState_) {
      holdsState_ = true;
      unheard_ = latency_;
    }
    keepDry(in, offset, frames);
    renderFrames(context, in, out, offset, frames);
    const uint32_t unheard = std::min(frames, unheard_);
    unheard_ -= unheard;
    crossfade(out, offset, 0, unheard, 0);
    const uint32_t fading = std::min(frames - unheard, place_);
    crossfade(out, offset, unheard, fading, -1);
  }

  // Blends the kept dry signal into `out` over `frames` frames from frame
  // `from` of the sub-range at `offset`; the place moves by `step` before
  // each frame.
  void crossfade(const AudAudioBus& out, uint32_t offset, uint32_t from,
                 uint32_t frames, int32_t step) {
    const uint32_t channels = std::min(out.num_channels, dryChannels_);
    for (uint32_t c = 0; c < channels; ++c) {
      float* wet = out.channels[c] + offset + from;
      const float* dry = dryBlock(c) + from;
      int32_t place = static_cast<int32_t>(place_);
      for (uint32_t i = 0; i < frames; ++i) {
        place += step;
        const float share = shares_[static_cast<uint32_t>(place)];
        wet[i] = (1.0f - share) * wet[i] + share * dry[i];
      }
    }
    place_ = static_cast<uint32_t>(static_cast<int32_t>(place_) +
                                   step * static_cast<int32_t>(frames));
  }

  // Keeps the dry signal of a sub-range aside, before the effect renders
  // over its input.
  void keepDry(const AudAudioBus& in, uint32_t offset, uint32_t frames) {
    float* channels[kMaxChannels];
    for (uint32_t c = 0; c < dryChannels_; ++c) channels[c] = dryBlock(c);
    moveDry(in, offset, frames, channels, dryChannels_);
  }

  // Hands the dry signal of a sub-range to `out`, or only into the delay
  // when `out` is null.
  void handDry(const AudAudioBus& in, uint32_t offset, uint32_t frames,
               const AudAudioBus* out) {
    if (out == nullptr) {
      moveDry(in, offset, frames, nullptr, dryChannels_);
      return;
    }
    float* channels[kMaxChannels];
    const uint32_t count = std::min(out->num_channels, dryChannels_);
    for (uint32_t c = 0; c < count; ++c) {
      channels[c] = out->channels[c] + offset;
    }
    moveDry(in, offset, frames, channels, count);
    for (uint32_t c = count; c < out->num_channels; ++c) {
      std::fill(out->channels[c] + offset, out->channels[c] + offset + frames,
                0.0f);
    }
  }

  // Moves the input of a sub-range, delayed by the latency, into `targets`,
  // which may alias it: a mono input feeds every channel, a missing one is
  // silent. The first channel goes last, since a mono input may lie in it.
  void moveDry(const AudAudioBus& in, uint32_t offset, uint32_t frames,
               float* const* targets, uint32_t channels) {
    const uint32_t inputs = in.channels == nullptr ? 0 : in.num_channels;
    uint32_t next = dryPosition_;
    for (uint32_t c = channels; c-- > 0;) {
      const float* source =
          c < inputs ? in.channels[c] + offset
                     : (inputs == 1 ? in.channels[0] + offset : silence());
      float* target = targets == nullptr ? nullptr : targets[c];
      if (latency_ == 0) {
        if (target != nullptr && target != source) {
          std::memmove(target, source, frames * sizeof(float));
        }
        continue;
      }
      float* line = dryDelay_.data() + static_cast<size_t>(c) * latency_;
      next = dryPosition_;
      for (uint32_t done = 0; done < frames;) {
        const uint32_t run = std::min(frames - done, latency_ - next);
        exchange(line + next, source + done,
                 target == nullptr ? nullptr : target + done, run);
        done += run;
        next += run;
        if (next == latency_) next = 0;
      }
    }
    dryPosition_ = next;
  }

  // Puts `count` samples of `source` into `line` and hands what lay there to
  // `target`, which is null, `source` itself or apart from it.
  static void exchange(float* line, const float* source, float* target,
                       uint32_t count) {
    if (target == source) {
      std::swap_ranges(target, target + count, line);
      return;
    }
    if (target != nullptr) std::copy(line, line + count, target);
    std::copy(source, source + count, line);
  }

  // The kept dry signal of channel `c`.
  float* dryBlock(uint32_t c) {
    return dry_.data() + static_cast<size_t>(c) * maxFrames();
  }

  const AudParamDescriptor* params_;
  uint32_t bypass_;  // the index of the bypass, the last one
  std::vector<float> silence_;
  std::atomic<uint32_t> tail_{0};
  // The dry signal of a sub-range, and the frames the latency holds back,
  // per channel of the output.
  std::vector<float> dry_;
  std::vector<float> dryDelay_;
  uint32_t dryPosition_ = 0;
  uint32_t dryChannels_ = 0;
  uint32_t latency_ = 0;
  // The share of the dry signal by place, 0 to fadeFrames_.
  std::vector<float> shares_;
  uint32_t fadeFrames_ = 0;
  uint32_t place_ = 0;
  uint32_t unheard_ = 0;     // the frames until a returning node is heard
  bool snap_ = true;         // the next render takes its place without a fade
  bool holdsState_ = false;  // rendered since the state was cleared
};

// ############################################################################
// The vtable of a node type

// The vtable of a node type T derived from AudEffectNode: the one of
// AudNodeVTableFor<T>, with a create that lets no exception through and
// without the entries of string settings and states, which no node of the
// package has.
template <class T>
AudNodeVTable effectVTable() {
  AudNodeVTable table = AudNodeVTableFor<T>::vtable();
  table.create = [](const AudNodeDescriptor* descriptor,
                    const AudHostApi* host) -> void* {
    try {
      return new (std::nothrow) T(descriptor, host);
    } catch (...) {
      return nullptr;
    }
  };
  table.set_string = nullptr;
  table.save_state = nullptr;
  table.load_state = nullptr;
  return table;
}

// The descriptor of a node type of the package.
inline AudNodeDescriptor effectDescriptor(
    const char* typeId, const char* name, uint32_t capabilities,
    const AudBusDescriptor* inputs, const AudBusDescriptor* outputs,
    uint32_t numParams, const AudParamDescriptor* params,
    const AudNodeVTable* vtable) {
  AudNodeDescriptor d = {};
  d.struct_size = sizeof(AudNodeDescriptor);
  d.abi_major = AUD_ABI_VERSION_MAJOR;
  d.abi_minor = AUD_ABI_VERSION_MINOR;
  d.version = 1;
  d.type_id = typeId;
  d.name = name;
  d.vendor = kVendor;
  d.capabilities = capabilities;
  d.num_input_buses = 1;
  d.num_output_buses = 1;
  d.input_buses = inputs;
  d.output_buses = outputs;
  d.num_params = numParams;
  d.params = params;
  d.vtable = vtable;
  return d;
}

// The descriptors of the node types, defined next to each node.
const AudNodeDescriptor& freeverbDescriptor();
const AudNodeDescriptor& plateDescriptor();
const AudNodeDescriptor& stereoDelayDescriptor();
const AudNodeDescriptor& tempoDelayDescriptor();
const AudNodeDescriptor& limiterDescriptor();
const AudNodeDescriptor& tremoloDescriptor();
const AudNodeDescriptor& utilityDescriptor();
const AudNodeDescriptor& eqDescriptor();
const AudNodeDescriptor& compressorDescriptor();
const AudNodeDescriptor& gateDescriptor();
const AudNodeDescriptor& saturationDescriptor();
const AudNodeDescriptor& chorusDescriptor();

}  // namespace aud_effects

#endif  // AUD_EFFECTS_NODE_HPP
