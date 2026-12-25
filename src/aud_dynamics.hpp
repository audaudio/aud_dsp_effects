// @license
// Copyright (c) Audanika. All Rights Reserved.
//
// Use of this source code is governed by terms that can be
// found in the LICENSE file in the root of this package.

// What the compressor and the gate share: levels in dB, the level of a
// frame linked over both sides, and the message with the reduction of the
// gain, for a meter.

#ifndef AUD_DYNAMICS_HPP
#define AUD_DYNAMICS_HPP

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "aud_effects_node.hpp"

namespace aud_effects {

// The shortest time between two messages, in seconds: 60 a second.
constexpr double kMinReportSeconds = 1.0 / 60.0;

// The parameter with the time between two messages, the same for every node
// that reports.
constexpr AudParamDescriptor kIntervalParam = {
    sizeof(AudParamDescriptor), "interval", "Interval", "s", 0.0f, 1.0f, 0.0f,
    kRamped, 0, 0};

// `level` in dBFS, from a magnitude above 0.
inline double levelToDecibels(double level) {
  return 20.0 * std::log10(level);
}

// The linear gain of `db`.
inline double decibelsToGain(double db) {
  constexpr double kLn10By20 = 0.11512925464970229;
  return std::exp(db * kLn10By20);
}

// The magnitude of a frame, the louder side; a sample that is no number
// counts as silence.
inline double linkedLevel(float left, float right) {
  const double level = std::max(std::fabs(left), std::fabs(right));
  return std::isfinite(level) ? level : 0.0;
}

// The factor of a one-pole follower that covers 63 % of a step in `seconds`.
inline double followerFactor(double seconds, double sampleRate) {
  return std::exp(-1.0 / (seconds * sampleRate));
}

// Sends the largest reduction in dB since the last message as "/reduction"
// (f), at the end of the block an interval ends in.
class AudReductionReporter {
 public:
  explicit AudReductionReporter(const AudHostApi* host) : host_(host) {}

  // [realtime] Notes a reduction, in dB above 0.
  void note(double decibels) { largest_ = std::max(largest_, decibels); }

  // [realtime] Ends a block of `frames` frames of the node `instance`;
  // an `interval` of 0 sends nothing.
  void endBlock(void* instance, double interval, uint32_t frames,
                double sampleRate) {
    if (interval <= 0) {
      since_ = 0;
      largest_ = 0;
      return;
    }
    const uint32_t every = std::max(
        1u, static_cast<uint32_t>(std::lround(
                std::max(interval, kMinReportSeconds) * sampleRate)));
    since_ += frames;
    if (since_ < every) return;
    // What the block runs beyond the interval counts for the next one, so
    // that the rate is right on average.
    since_ %= every;
    if (host_ != nullptr && host_->emit_message != nullptr) {
      AudMessageArg arg = {};
      arg.struct_size = sizeof(AudMessageArg);
      arg.type = AUD_ARG_FLOAT;
      arg.value.f = static_cast<float>(largest_);
      const AudMessage message{sizeof(AudMessage), 1, "/reduction", &arg};
      host_->emit_message(host_->host, instance, &message);
    }
    largest_ = 0;
  }

 private:
  const AudHostApi* host_;
  double largest_ = 0;
  uint32_t since_ = 0;
};

}  // namespace aud_effects

#endif  // AUD_DYNAMICS_HPP
