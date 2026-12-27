// @license
// Copyright (c) Audanika. All Rights Reserved.
//
// Use of this source code is governed by terms that can be
// found in the LICENSE file in the root of this package.

// The entry point of aud_dsp_effects (step S10a, ticket 28): registers the
// effect nodes of the package with an engine through the C ABI of
// aud_audio_core (ABI 0.4), and a bench that times a node on the calling
// thread.
//
// Every node renders its main input bus in place, takes any block up to the
// prepared maximum, ramps its parameters through AUD_EVENT_PARAM events and
// allocates only in prepare. The reverbs and the delays take a mono or a
// stereo input - a mono input feeds both sides - and render stereo; `mix` is
// a linear crossfade from the dry (0) to the wet signal (1). The limiter
// takes 1 to 16 channels.
//
// The last parameter of every node is "bypass": 1 hands the input through,
// delayed by the latency of the node, 0 lets the effect work. The change
// fades over 5 ms without a click, the latency stays the same, and a bypassed
// node renders nothing and forgets what it held. A node with a latency starts
// the fade back after that latency. Before the first render and after a reset
// the switch applies without a fade.

#ifndef AUD_DSP_EFFECTS_H
#define AUD_DSP_EFFECTS_H

#include <stdint.h>

#include "aud_abi.h"

#ifdef __cplusplus
extern "C" {
#endif

// ............................................................................
// Type ids

// Jezar's Freeverb (public domain): eight combs and four allpasses per side,
// the tunings scaled from 44.1 kHz to the sample rate.
#define AUD_DSP_EFFECTS_FREEVERB_TYPE_ID "aud.effects.freeverb"

// The plate reverb of J. Dattorro, "Effect Design, Part 1", JAES 45(9), 1997,
// written from the paper; the delays scaled from 29761 Hz.
#define AUD_DSP_EFFECTS_PLATE_TYPE_ID "aud.effects.plate"

// DunneAudioKit's StereoDelay (MIT), the time in seconds.
#define AUD_DSP_EFFECTS_STEREO_DELAY_TYPE_ID "aud.effects.stereo_delay"

// The delay lines of the stereo delay with the time of a note value at the
// tempo of the transport.
#define AUD_DSP_EFFECTS_TEMPO_DELAY_TYPE_ID "aud.effects.tempo_delay"

// A look-ahead peak limiter: no output sample exceeds the ceiling.
#define AUD_DSP_EFFECTS_LIMITER_TYPE_ID "aud.effects.limiter"

// A gain modulated by a sine LFO.
#define AUD_DSP_EFFECTS_TREMOLO_TYPE_ID "aud.effects.tremolo"

// A gain, the polarity of each side, the stereo width, a low cut and a high
// cut, in this order; with its defaults it changes nothing.
#define AUD_DSP_EFFECTS_UTILITY_TYPE_ID "aud.effects.utility"

// Eight filters in a row, each a cut, a shelf, a peak or a notch with a
// switch of its own; with its defaults it changes nothing.
#define AUD_DSP_EFFECTS_EQ_TYPE_ID "aud.effects.eq"

// A compressor without look-ahead, both sides linked, that reports how far
// it lowers the gain.
#define AUD_DSP_EFFECTS_COMPRESSOR_TYPE_ID "aud.effects.compressor"

// A gate, both sides linked, that reports how far it lowers the gain.
#define AUD_DSP_EFFECTS_GATE_TYPE_ID "aud.effects.gate"

// A saturation, the hyperbolic tangent at four times the sample rate, with a
// latency of 30 frames.
#define AUD_DSP_EFFECTS_SATURATION_TYPE_ID "aud.effects.saturation"

// A chorus: DunneAudioKit's modulated delay.
#define AUD_DSP_EFFECTS_CHORUS_TYPE_ID "aud.effects.chorus"

// ............................................................................
// Parameters by index; their ids are stable

// aud.effects.freeverb
enum {
  // "room_size": the feedback of the combs, 0 to 1; default 0.5.
  AUD_FREEVERB_PARAM_ROOM_SIZE = 0,
  // "damping": the low-pass in the combs, 0 to 1; default 0.5.
  AUD_FREEVERB_PARAM_DAMPING = 1,
  // "width": the stereo width of the wet signal, 0 to 1; default 1.
  AUD_FREEVERB_PARAM_WIDTH = 2,
  // "mix": dry (0) to wet (1); default 0.25.
  AUD_FREEVERB_PARAM_MIX = 3,
  // "bypass": 0 or 1, see above; default 0.
  AUD_FREEVERB_PARAM_BYPASS = 4,
  AUD_FREEVERB_NUM_PARAMS = 5,
};

// aud.effects.plate
enum {
  // "pre_delay": the delay before the reverb in seconds, 0 to 0.25;
  // default 0.02.
  AUD_PLATE_PARAM_PRE_DELAY = 0,
  // "bandwidth": the input low-pass, 0 to 1 (1 passes all); default
  // 0.9995.
  AUD_PLATE_PARAM_BANDWIDTH = 1,
  // "decay": the gain of the tank, 0 to 0.99; default 0.5.
  AUD_PLATE_PARAM_DECAY = 2,
  // "damping": the low-pass in the tank, 0 (none) to 1; default 0.0005.
  AUD_PLATE_PARAM_DAMPING = 3,
  // "mix": dry (0) to wet (1); default 0.25.
  AUD_PLATE_PARAM_MIX = 4,
  // "bypass": 0 or 1, see above; default 0.
  AUD_PLATE_PARAM_BYPASS = 5,
  AUD_PLATE_NUM_PARAMS = 6,
};

// aud.effects.stereo_delay
enum {
  // "time": the delay in seconds, 0.001 to 2; default 0.4.
  AUD_STEREO_DELAY_PARAM_TIME = 0,
  // "feedback": 0 to 1; default 0.3.
  AUD_STEREO_DELAY_PARAM_FEEDBACK = 1,
  // "mix": dry (0) to wet (1); default 0.25.
  AUD_STEREO_DELAY_PARAM_MIX = 2,
  // "ping_pong": 0 or 1; the echoes alternate between the sides.
  AUD_STEREO_DELAY_PARAM_PING_PONG = 3,
  // "width": how far the echoes of the ping-pong go to the sides, 0 (all in
  // the middle) to 1 (all the way); default 1. Without ping-pong it does
  // nothing.
  AUD_STEREO_DELAY_PARAM_WIDTH = 4,
  // "bypass": 0 or 1, see above; default 0.
  AUD_STEREO_DELAY_PARAM_BYPASS = 5,
  AUD_STEREO_DELAY_NUM_PARAMS = 6,
};

// aud.effects.tempo_delay
enum {
  // "division": the note value, an index into the divisions below; default
  // AUD_TEMPO_DELAY_DIVISION_8D.
  AUD_TEMPO_DELAY_PARAM_DIVISION = 0,
  // "feedback": 0 to 1; default 0.3.
  AUD_TEMPO_DELAY_PARAM_FEEDBACK = 1,
  // "mix": dry (0) to wet (1); default 0.25.
  AUD_TEMPO_DELAY_PARAM_MIX = 2,
  // "ping_pong": 0 or 1; the echoes alternate between the sides.
  AUD_TEMPO_DELAY_PARAM_PING_PONG = 3,
  // "width": as of the stereo delay, 0 to 1; default 1.
  AUD_TEMPO_DELAY_PARAM_WIDTH = 4,
  // "bypass": 0 or 1, see above; default 0.
  AUD_TEMPO_DELAY_PARAM_BYPASS = 5,
  AUD_TEMPO_DELAY_NUM_PARAMS = 6,
};

// The note values of the tempo delay, sorted by length; T is a triplet, D a
// dotted note.
enum {
  AUD_TEMPO_DELAY_DIVISION_32 = 0,
  AUD_TEMPO_DELAY_DIVISION_16T = 1,
  AUD_TEMPO_DELAY_DIVISION_32D = 2,
  AUD_TEMPO_DELAY_DIVISION_16 = 3,
  AUD_TEMPO_DELAY_DIVISION_8T = 4,
  AUD_TEMPO_DELAY_DIVISION_16D = 5,
  AUD_TEMPO_DELAY_DIVISION_8 = 6,
  AUD_TEMPO_DELAY_DIVISION_4T = 7,
  AUD_TEMPO_DELAY_DIVISION_8D = 8,
  AUD_TEMPO_DELAY_DIVISION_4 = 9,
  AUD_TEMPO_DELAY_DIVISION_2T = 10,
  AUD_TEMPO_DELAY_DIVISION_4D = 11,
  AUD_TEMPO_DELAY_DIVISION_2 = 12,
  AUD_TEMPO_DELAY_DIVISION_1T = 13,
  AUD_TEMPO_DELAY_DIVISION_2D = 14,
  AUD_TEMPO_DELAY_DIVISION_1 = 15,
  AUD_TEMPO_DELAY_NUM_DIVISIONS = 16,
};

// aud.effects.limiter
enum {
  // "ceiling": the largest output in dBFS, -24 to 0; default -1.
  AUD_LIMITER_PARAM_CEILING = 0,
  // "release": the time the gain takes to recover in seconds, 0.001 to 2;
  // default 0.1.
  AUD_LIMITER_PARAM_RELEASE = 1,
  // "gain": the input gain in dB, -24 to 24; default 0.
  AUD_LIMITER_PARAM_GAIN = 2,
  // "bypass": 0 or 1, see above; default 0.
  AUD_LIMITER_PARAM_BYPASS = 3,
  AUD_LIMITER_NUM_PARAMS = 4,
};

// aud.effects.tremolo
enum {
  // "rate": the LFO in Hz, 0.1 to 20; default 5.
  AUD_TREMOLO_PARAM_RATE = 0,
  // "depth": 0 to 1; default 0.5.
  AUD_TREMOLO_PARAM_DEPTH = 1,
  // "bypass": 0 or 1, see above; default 0.
  AUD_TREMOLO_PARAM_BYPASS = 2,
  AUD_TREMOLO_NUM_PARAMS = 3,
};

// aud.effects.utility
enum {
  // "gain": in dB, -24 to 24; default 0.
  AUD_UTILITY_PARAM_GAIN = 0,
  // "invert_left", "invert_right": 0 or 1, turns the polarity of the side.
  AUD_UTILITY_PARAM_INVERT_LEFT = 1,
  AUD_UTILITY_PARAM_INVERT_RIGHT = 2,
  // "width": the gain of the difference of the sides, 0 (mono) to 2;
  // default 1.
  AUD_UTILITY_PARAM_WIDTH = 3,
  // "low_cut_on": 0 or 1; takes away what lies below "low_cut".
  AUD_UTILITY_PARAM_LOW_CUT_ON = 4,
  // "low_cut": where the cut is 3 dB down in Hz, 20 to 20000; default 80.
  AUD_UTILITY_PARAM_LOW_CUT = 5,
  // "low_cut_slope": AUD_CUT_SLOPE_12 or AUD_CUT_SLOPE_24; default 12.
  AUD_UTILITY_PARAM_LOW_CUT_SLOPE = 6,
  // "high_cut_on": 0 or 1; takes away what lies above "high_cut".
  AUD_UTILITY_PARAM_HIGH_CUT_ON = 7,
  // "high_cut": where the cut is 3 dB down in Hz, 20 to 20000; default
  // 18000.
  AUD_UTILITY_PARAM_HIGH_CUT = 8,
  // "high_cut_slope": AUD_CUT_SLOPE_12 or AUD_CUT_SLOPE_24; default 12.
  AUD_UTILITY_PARAM_HIGH_CUT_SLOPE = 9,
  // "bypass": 0 or 1, see above; default 0.
  AUD_UTILITY_PARAM_BYPASS = 10,
  AUD_UTILITY_NUM_PARAMS = 11,
};

// The slopes of a cut: 12 or 24 dB per octave.
enum {
  AUD_CUT_SLOPE_12 = 0,
  AUD_CUT_SLOPE_24 = 1,
};

// aud.effects.eq: the parameters of band 0 to 7 follow each other, the index
// is band * AUD_EQ_PARAMS_PER_BAND + AUD_EQ_PARAM_*, and the ids end with the
// number of the band: "on0", "type0", "frequency0", "gain0", "quality0",
// "on1" and so on.
enum {
  // "on0": 0 or 1; default 0. A band that is off costs nothing.
  AUD_EQ_PARAM_ON = 0,
  // "type0": one of AUD_EQ_TYPE_*; by default a low cut, a low shelf, four
  // peaks, a high shelf and a high cut.
  AUD_EQ_PARAM_TYPE = 1,
  // "frequency0": in Hz, 20 to 20000; by default 40, 120, 300, 800, 2000,
  // 5000, 8000 and 18000.
  AUD_EQ_PARAM_FREQUENCY = 2,
  // "gain0": in dB, -18 to 18; default 0. The cuts and the notch ignore it.
  AUD_EQ_PARAM_GAIN = 3,
  // "quality0": 0.1 to 10; default 0.7071.
  AUD_EQ_PARAM_QUALITY = 4,
  AUD_EQ_PARAMS_PER_BAND = 5,
  AUD_EQ_NUM_BANDS = 8,
  // "bypass": 0 or 1, see above; default 0.
  AUD_EQ_PARAM_BYPASS = 40,
  AUD_EQ_NUM_PARAMS = 41,
};

// The types of a band. A cut falls by 12 dB per octave.
enum {
  AUD_EQ_TYPE_LOW_CUT = 0,
  AUD_EQ_TYPE_LOW_SHELF = 1,
  AUD_EQ_TYPE_PEAK = 2,
  AUD_EQ_TYPE_NOTCH = 3,
  AUD_EQ_TYPE_HIGH_SHELF = 4,
  AUD_EQ_TYPE_HIGH_CUT = 5,
  AUD_EQ_NUM_TYPES = 6,
};

// [any] Fills `decibels` with the gain of an equalizer at `count`
// `frequencies` in Hz, at least -200 dB: the curve of the node, without a
// node. `values` holds the parameters of its first bands in the order of
// their indices, `num_values` a multiple of AUD_EQ_PARAMS_PER_BAND; the bands
// it leaves out are off, and a value out of range counts like in the node.
// Allocates nothing and does not block. AUD_OK, or AUD_ERROR_INVALID_ARGUMENT
// for a missing array, another number of values or a sample rate that is none.
AUD_EXPORT int32_t aud_dsp_effects_eq_response(
    const float* values, uint32_t num_values, double sample_rate,
    const float* frequencies, uint32_t count, float* decibels);

// aud.effects.compressor
enum {
  // "threshold": where it starts to reduce in dBFS, -60 to 0; default -18.
  AUD_COMPRESSOR_PARAM_THRESHOLD = 0,
  // "ratio": the dB of input per dB of output above it, 1 to 20; default 4.
  AUD_COMPRESSOR_PARAM_RATIO = 1,
  // "attack": the time for 63 % of a reduction in seconds, 0.0001 to 0.2;
  // default 0.01.
  AUD_COMPRESSOR_PARAM_ATTACK = 2,
  // "release": the time for 63 % of the way back in seconds, 0.005 to 2;
  // default 0.1. The attack smooths the way back too.
  AUD_COMPRESSOR_PARAM_RELEASE = 3,
  // "knee": the width of the bend around the threshold in dB, 0 to 24;
  // default 6.
  AUD_COMPRESSOR_PARAM_KNEE = 4,
  // "makeup": the gain behind the reduction in dB, 0 to 24; default 0.
  AUD_COMPRESSOR_PARAM_MAKEUP = 5,
  // "mix": the input (0) to the compressed signal (1); default 1.
  AUD_COMPRESSOR_PARAM_MIX = 6,
  // "interval": the time between two messages in seconds, 0 to 1; 0, the
  // default, sends none, a value below 1/60 counts as 1/60. The message
  // "/reduction" (f) holds the largest reduction in dB, from 0 up, since the
  // last one, before the mix.
  AUD_COMPRESSOR_PARAM_INTERVAL = 7,
  // "bypass": 0 or 1, see above; default 0.
  AUD_COMPRESSOR_PARAM_BYPASS = 8,
  AUD_COMPRESSOR_NUM_PARAMS = 9,
};

// aud.effects.gate
enum {
  // "threshold": the level that opens it in dBFS, -80 to 0; default -40. It
  // closes 4 dB below, so that a level around it does not chatter.
  AUD_GATE_PARAM_THRESHOLD = 0,
  // "range": how far the closed gate lowers the gain in dB, 0 to 80;
  // default 80.
  AUD_GATE_PARAM_RANGE = 1,
  // "attack": the time from closed to open in seconds, 0.0001 to 0.1;
  // default 0.001.
  AUD_GATE_PARAM_ATTACK = 2,
  // "hold": how long it stays open once the input is quiet in seconds, 0 to
  // 2; default 0.05.
  AUD_GATE_PARAM_HOLD = 3,
  // "release": the time from open to closed in seconds, 0.005 to 2; default
  // 0.1.
  AUD_GATE_PARAM_RELEASE = 4,
  // "interval": the time between two messages "/reduction", as for the
  // compressor; default 0, none.
  AUD_GATE_PARAM_INTERVAL = 5,
  // "bypass": 0 or 1, see above; default 0.
  AUD_GATE_PARAM_BYPASS = 6,
  AUD_GATE_NUM_PARAMS = 7,
};

// aud.effects.saturation
enum {
  // "drive": the gain into the curve in dB, 0 to 24; default 6.
  AUD_SATURATION_PARAM_DRIVE = 0,
  // "output": the gain of the saturated signal in dB, -24 to 24; default 0.
  AUD_SATURATION_PARAM_OUTPUT = 1,
  // "mix": the input (0) to the saturated signal (1); default 1. Both are
  // later by the latency.
  AUD_SATURATION_PARAM_MIX = 2,
  // "bypass": 0 or 1, see above; default 0.
  AUD_SATURATION_PARAM_BYPASS = 3,
  AUD_SATURATION_NUM_PARAMS = 4,
};

// aud.effects.chorus
enum {
  // "rate": the frequency of the swing in Hz, 0.1 to 10; default 1.
  AUD_CHORUS_PARAM_RATE = 0,
  // "depth": the swing of the delay around 14 ms, 0 to 1 for up to 10 ms each
  // way; default 0.25. A jump glides with a time constant of 50 ms.
  AUD_CHORUS_PARAM_DEPTH = 1,
  // "feedback": 0 to 0.95; default 0.
  AUD_CHORUS_PARAM_FEEDBACK = 2,
  // "mix": the input (0) to the delayed signal (1); default 0.25.
  AUD_CHORUS_PARAM_MIX = 3,
  // "bypass": 0 or 1, see above; default 0.
  AUD_CHORUS_PARAM_BYPASS = 4,
  AUD_CHORUS_NUM_PARAMS = 5,
};

// ............................................................................
// Registration

// [control] Registers the node types with the host api of an engine; AUD_OK
// or the first error code. An AudRegisterFunction.
AUD_EXPORT int32_t aud_dsp_effects_register(const AudHostApi* host);

// ............................................................................
// Bench

// What aud_dsp_effects_bench_run measures: a node of `type_id` prepared for
// `sample_rate` and blocks of `frames`, with `channels` input channels and
// the parameters `param_ids` set to `param_values`.
typedef struct AudEffectsBenchRequest {
  uint32_t struct_size;
  // The frames of a block, at least 1.
  uint32_t frames;
  // The blocks that are timed, at least 1.
  uint32_t blocks;
  // The blocks rendered before the timed ones.
  uint32_t warmup_blocks;
  // The channels of the input bus; the limiter's output has as many.
  uint32_t channels;
  // The entries of param_ids and param_values.
  uint32_t num_params;
  double sample_rate;
  const char* type_id;
  const char* const* param_ids;
  const float* param_values;
} AudEffectsBenchRequest;

// The time the process calls of the timed blocks took.
typedef struct AudEffectsBenchResult {
  uint32_t struct_size;
  // The blocks that were timed.
  uint32_t blocks;
  // The duration of a block at the sample rate in nanoseconds.
  double block_ns;
  // The mean, the 99th percentile and the maximum of the process calls in
  // nanoseconds.
  double mean_ns;
  double p99_ns;
  double max_ns;
} AudEffectsBenchResult;

// [offline] Times a node of the package on the calling thread: registers
// the package with a minimal host, creates the node, prepares it, sets the
// parameters and renders `warmup_blocks` and then `blocks` blocks of a
// stereo test signal - a dense chord at -6 dBFS that decays into silence
// within every 4 seconds -, each process call timed with a steady clock.
// AUD_OK, AUD_ERROR_INVALID_ARGUMENT for a missing or short struct, no
// frames, no blocks, a channel count the node does not take or a sample rate
// outside 8 to 384 kHz, AUD_ERROR_UNKNOWN_TYPE for a type id the package
// does not register, AUD_ERROR_NOT_FOUND for an unknown parameter id, or the
// error of the node's prepare.
AUD_EXPORT int32_t aud_dsp_effects_bench_run(
    const AudEffectsBenchRequest* request, AudEffectsBenchResult* result);

#ifdef __cplusplus
}
#endif

#endif  // AUD_DSP_EFFECTS_H
