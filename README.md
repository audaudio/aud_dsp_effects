# aud_dsp_effects

English | [Deutsch](README.de.md)

[![CI](https://github.com/audaudio/aud_dsp_effects/actions/workflows/quick_check.yaml/badge.svg)](https://github.com/audaudio/aud_dsp_effects/actions/workflows/quick_check.yaml)

Effects of the Audanika Audio Engine: reverbs, delays, oscillators,
filters, dynamics, modulation, distortion. Today the package ships
Freeverb, a plate reverb, a stereo and a tempo-synced delay, a look-ahead
limiter for the sum of a graph, a tremolo and the effects of a channel
strip: a utility with gain, polarity, width and cuts, an equalizer with
eight bands, a gate, a compressor, a saturation and a chorus. The nodes run
on the engine of `aud_audio` on iOS and Android, ramp their parameters,
switch off without a click and allocate nothing on the audio thread.

Part of the Audanika Audio Engine; planned in [aud_audio_pm](https://github.com/audaudio/aud_audio_pm).

## Motivation

- Reverb, delay and a master limiter as nodes of the engine (ticket 28,
  step S10a), for a master chain of an app: delay, reverb, limiter
- Code only with clear provenance: Freeverb (public domain), DunneAudioKit's
  StereoDelay (MIT) and Audanika's own code from the literature; no Faust,
  no Soundpipe, no LGPL (dsp-001, license-002)
- A limiter whose output never exceeds its ceiling, also 24 dB over full
  scale, with its look-ahead reported as the latency
- Nothing allocates, locks or blocks on the audio thread; the native tests
  run every node under ASan/UBSan, the RealtimeSanitizer and TSan
- The render time of each node measured on the device that plays it
- An app that does not use the effects ships without their library
  (interop-001)

## Installation

```yaml
dependencies:
  aud_dsp_effects:
    git:
      url: git@github.com:audaudio/aud_dsp_effects.git
      tag_pattern: "{{version}}"
    version: ^1.2.0
```

An app depends on `aud_audio` and on the DSP packages it uses, and
registers them with its engine (family-001). The build hook compiles the
nodes with the C++ toolchain of the target against the ABI header of
`aud_audio_core`; the package needs no Flutter. The native tests need
Node.js and `clang++`; their RealtimeSanitizer build needs a clang that has
it, e.g. LLVM from Homebrew on macOS (`brew install llvm`), and is skipped
without one.

```bash
dart test                       # Dart tests, goldens, native tests
node scripts/test-native.js     # the native tests alone
node scripts/check-notices.js   # the third-party notices
UPDATE_GOLDENS=1 dart test test/aud_effects_golden_test.dart
```

## Usage

The master chain of an app on the engine of `aud_audio`
(`aud_audio_ffi.dart` on native platforms): the sum of the instruments
enters the delay, the plate and the limiter, then the output.

```dart
import 'package:aud_audio/aud_audio_ffi.dart';
import 'package:aud_dsp_effects/aud_dsp_effects_ffi.dart';

void main() {
  final engine = AudEngine(
    packages: [
      AudNativeNodePackage(AudDspEffects.name, AudDspEffects.register),
    ],
  );
  engine.prepare();
  final graph = engine.graph;
  final delay = graph.createNode(AudStereoDelay.typeId);
  final plate = graph.createNode(AudPlateReverb.typeId);
  final limiter = graph.createNode(AudLimiter.typeId);
  graph.setParam(delay, AudStereoDelay.time, 0.4);
  graph.setParam(delay, AudStereoDelay.feedback, 0.15);
  graph.setParam(delay, AudStereoDelay.mix, 0.06);
  graph.setParam(delay, AudStereoDelay.pingPong, 1);
  graph.setParam(delay, AudStereoDelay.width, 0.7);
  graph.setParam(plate, AudPlateReverb.mix, 0.15);
  graph.transaction(
    (tx) => tx
      ..connect(delay, plate)
      ..connect(plate, limiter)
      ..connect(limiter, graph.io),
  );
  engine.start();
  // Connect the instruments to `delay`; their connections sum.

  // A preset with more reverb, ramped over 100 ms.
  graph.setParam(plate, AudPlateReverb.mix, 0.3, rampFrames: 4800);
  graph.setParam(plate, AudPlateReverb.decay, 0.7, rampFrames: 4800);
  print(graph.latencyOf(limiter)); // 72 frames at 48 kHz: the look-ahead
}
```

The effects of a channel strip, the curve of its equalizer and a meter for
the reduction of its compressor:

```dart
import 'dart:typed_data';

import 'package:aud_audio/aud_audio_ffi.dart';
import 'package:aud_dsp_effects/aud_dsp_effects_ffi.dart';

void strip(AudGraph graph, AudNode source) {
  final utility = graph.createNode(AudUtility.typeId);
  final equalizer = graph.createNode(AudEqualizer.typeId);
  final gate = graph.createNode(AudGate.typeId);
  final compressor = graph.createNode(AudCompressor.typeId);
  graph.transaction(
    (tx) => tx
      ..connect(source, utility)
      ..connect(utility, equalizer)
      ..connect(equalizer, gate)
      ..connect(gate, compressor)
      ..connect(compressor, graph.io),
  );

  const bands = [
    AudEqBand(type: AudEqBandType.lowCut, frequency: 80),
    AudEqBand(type: AudEqBandType.peak, frequency: 2500, gain: 3),
  ];
  AudEqualizer.paramsOf(bands)
      .forEach((id, value) => graph.setParam(equalizer, id, value));
  final curve = AudEqualizerResponse.decibels(
    bands,
    frequencies: Float32List.fromList([20, 200, 2000, 20000]),
  );
  print(curve); // the gain in dB at each frequency

  graph.setParam(compressor, AudCompressor.threshold, -24);
  graph.setParam(compressor, AudCompressor.interval, 1 / 30);
  graph.messages.listen((event) {
    final reduction = AudGainReduction.of(event.message);
    if (reduction != null) print('${event.node}: -$reduction dB');
  });

  // Every node has a bypass; it fades by itself.
  graph.setParam(gate, AudGate.bypass, 1);
}
```

The parameters as the nodes declare them, without an engine and on the
web (`aud_dsp_effects.dart` imports no `dart:ffi`):

```dart
import 'package:aud_dsp_effects/aud_dsp_effects.dart';

void main() {
  for (final param in AudPlateReverb.paramDescriptors) {
    print('${param.id}: ${param.min} to ${param.max}, ${param.defaultValue}');
  }
  print(AudTempoDelay.divisions); // [1/32, 1/16T, 1/32D, 1/16, ...]
  print(AudLimiter.lookaheadFrames(44100)); // 66
}
```

The render time of a node, measured on the calling thread - in `dart test`
or in an integration test on a phone:

```dart
import 'package:aud_dsp_effects/aud_dsp_effects.dart';
import 'package:aud_dsp_effects/testing.dart';

void main() {
  final result = AudEffectsBench.measure(
    AudPlateReverb.typeId,
    params: {AudPlateReverb.decay: 0.7},
  );
  print(result); // aud.effects.plate: mean 3.5 µs, p99 4.5 µs, ...
  print(result.toJson());
}
```

### The example app

`example/` plays a dense chord - eight saws across three octaves - through
the stereo delay, the plate or Freeverb and the limiter on the engine of
`aud_audio`, on iOS and Android: a slider for every parameter, a drive
into the limiter up to +24 dB, the render time, the xruns, the output
peak and the latency of the limiter, and a report to copy. A second page
plays the chord, an audio file or the microphone through the effects of a
channel strip and draws the curve of the equalizer, the reductions of the gate
and the compressor and a meter behind the limiter.

```bash
cd example
flutter run -d <device>
flutter test integration_test/effects_test.dart -d <device> \
  --dart-define=AUD_MEASURE_SECONDS=10
# The sources and the meter of the strip on the null device, silent
flutter test integration_test/strip_test.dart -d <device>
# The numbers on an iPhone over Wi-Fi
flutter drive --driver=test_driver/integration_test.dart \
  --target=integration_test/effects_test.dart -d <device> --publish-port \
  --dart-define=AUD_MEASURE_SECONDS=10
```

The integration test prints two lines of JSON. `EFFECTS_BENCH` holds the
bench of every node at the sample rate and the block of the device and at
48 kHz, 256 frames, and the sum of a channel strip. `EFFECTS_CHAIN` holds the chord played live for
`AUD_MEASURE_SECONDS` (default 10), first straight to the output, then
through delay, plate and limiter driven 12 dB over full scale: callbacks,
xruns, late callbacks, the render time with and without the effects and
the output peak, which stays at the ceiling; and the latency of the
limiter, which an impulse rendered offline on the device confirms.

## Limitations

- Oscillators and further modulation, which the description names, are
  planned in `aud_audio_pm`
- A graph document that holds a parameter of a later version, such as
  `bypass` of 1.1.0 or the `width` of the delays of 1.2.0, does not load
  with an older version of the package
- The gate and the compressor have no look-ahead: a fast peak gets through
  while the attack begins
- The saturation delays the signal by 30 frames for its filters and reports
  them as its latency
- No Faust, no Soundpipe, no LGPL: a node is taken only with clear
  provenance (dsp-001, license-002)
- The limiter delays the signal by its look-ahead, 1.5 ms (72 frames at
  48 kHz), and reports it as its latency
- The tempo delay plays at most 4 s: divisions longer than that at the
  tempo of the transport leave the beat
- The stereo delay never decays from feedback 0.999 on

## Documentation

- [The plan of ticket 28](https://github.com/audaudio/aud_audio_pm/blob/main/doc/2026-Q4/tickets/2026-10-13-28-build-reverb-delay-and-a-master-limiter.md)
  with the nodes, their defaults and the measurements
- The decisions behind the package:
  [dsp-001](https://github.com/audaudio/aud_audio_pm/blob/main/doc/2026-Q4/concepts/decisions/dsp-001.md)
  (sources with clear provenance),
  [license-002](https://github.com/audaudio/aud_audio_pm/blob/main/doc/2026-Q4/concepts/decisions/license-002.md)
  (MIT, no LGPL),
  [abi-001](https://github.com/audaudio/aud_audio_pm/blob/main/doc/2026-Q4/concepts/decisions/abi-001.md)
  (the C ABI),
  [build-001](https://github.com/audaudio/aud_audio_pm/blob/main/doc/2026-Q4/concepts/decisions/build-001.md)
  (vendored C++ compiled by the hook)
- The C API: [`src/aud_dsp_effects.h`](src/aud_dsp_effects.h)
- The vendored code, its licenses and the audit:
  [`src/third_party/NOTICES.md`](src/third_party/NOTICES.md)
- The guides in [`doc/guides`](doc/guides)

## How it works

Every node renders its input in place, takes any block up to the prepared
maximum and ramps its parameters through the engine's parameter events
(`AudNodeBase` of `aud_audio_core`). Buffers are allocated in `prepare`;
`process`, `reset` and `set_param` neither allocate nor lock. The reverbs
and delays take a mono or a stereo input - a mono input feeds both sides -
and render stereo; `mix` crossfades linearly from dry (0) to wet (1).
Feedback paths flush values below 1e-15 to zero, so long tails never slow
down on denormals.
The reverbs, the delays and the chorus take an input sample that is not
finite - no number or infinite - as silence, so it does not stay in their
feedback.

| Node | Parameters (range, default) | Latency, tail | Source |
| --- | --- | --- | --- |
| `aud.effects.freeverb` | `room_size` (0..1, 0.5), `damping` (0..1, 0.5), `width` (0..1, 1), `mix` (0..1, 0.25) | 0; until the longest comb decays by 60 dB, at most 30 s | Freeverb by Jezar at Dreampoint, public domain; tunings scaled from 44.1 kHz |
| `aud.effects.plate` | `pre_delay` (s, 0..0.25, 0.02), `bandwidth` (0..1, 0.9995), `decay` (0..0.99, 0.5), `damping` (0..1, 0.0005), `mix` (0..1, 0.25) | 0; until the tank decays by 60 dB, at most 30 s | Own code from J. Dattorro, "Effect Design, Part 1", JAES 45(9), 1997; delays scaled from 29761 Hz |
| `aud.effects.stereo_delay` | `time` (s, 0.001..2, 0.4), `feedback` (0..1, 0.3), `mix` (0..1, 0.25), `ping_pong` (0/1, 0), `width` (0..1, 1) | 0; until the echoes decay by 60 dB, endless from feedback 0.999 | DunneAudioKit's StereoDelay, MIT, Copyright (c) 2021 AudioKit; mix no longer inverted |
| `aud.effects.tempo_delay` | `division` (0..15, 8 = 1/8D), `feedback` (0..1, 0.3), `mix` (0..1, 0.25), `ping_pong` (0/1, 0), `width` (0..1, 1) | 0; as the stereo delay | The stereo delay's lines; time = beats(division) · 60 / tempo of the transport (120 BPM without one), up to 4 s; longer divisions play 4 s and leave the beat |
| `aud.effects.limiter` | `ceiling` (dBFS, -24..0, -1), `release` (s, 0.001..2, 0.1), `gain` (dB, -24..24, 0) | 1.5 ms (72 frames at 48 kHz) for both | Own code after Giannoulis, Massberg, Reiss, JAES 60(6), 2012, and Zoelzer, DAFX ch. 4 |
| `aud.effects.tremolo` | `rate` (Hz, 0.1..20, 5), `depth` (0..1, 0.5) | 0; 0 | Own code |
| `aud.effects.utility` | `gain` (dB, -24..24, 0), `invert_left`, `invert_right` (0/1, 0), `width` (0..2, 1), `low_cut_on` (0/1, 0), `low_cut` (Hz, 20..20000, 80), `low_cut_slope` (0 = 12 dB, 1 = 24 dB, 0), `high_cut_on` (0/1, 0), `high_cut` (Hz, 20..20000, 18000), `high_cut_slope` (as the low cut) | 0; until the cuts ring out | Own code; filters after Simper and Bristow-Johnson |
| `aud.effects.eq` | for the bands 0 to 7: `on0` (0/1, 0), `type0` (0 low cut, 1 low shelf, 2 peak, 3 notch, 4 high shelf, 5 high cut), `frequency0` (Hz, 20..20000), `gain0` (dB, -18..18, 0), `quality0` (0.1..10, 0.7071) | 0; until the bands ring out | Own code; filters after Simper and Bristow-Johnson |
| `aud.effects.gate` | `threshold` (dBFS, -80..0, -40), `range` (dB, 0..80, 80), `attack` (s, 0.0001..0.1, 0.001), `hold` (s, 0..2, 0.05), `release` (s, 0.005..2, 0.1), `interval` (s, 0..1, 0) | 0; 0 | Own code |
| `aud.effects.compressor` | `threshold` (dBFS, -60..0, -18), `ratio` (1..20, 4), `attack` (s, 0.0001..0.2, 0.01), `release` (s, 0.005..2, 0.1), `knee` (dB, 0..24, 6), `makeup` (dB, 0..24, 0), `mix` (0..1, 1), `interval` (s, 0..1, 0) | 0; 0 | Own code after Giannoulis, Massberg, Reiss, JAES 60(6), 2012 |
| `aud.effects.saturation` | `drive` (dB, 0..24, 6), `output` (dB, -24..24, 0), `mix` (0..1, 1) | 30 frames; 60 frames | Own code |
| `aud.effects.chorus` | `rate` (Hz, 0.1..10, 1), `depth` (0..1, 0.25), `feedback` (0..0.95, 0), `mix` (0..1, 0.25) | 0; until the echoes decay by 60 dB | DunneAudioKit's ModulatedDelay, MIT, Copyright (c) 2021 AudioKit; slow rates run exactly |

Every node has the parameter `bypass` (0/1, 0) as its last one. It hands
the input through, later by the latency of the node, so the output does not
move in time. The switch fades over 5 ms; then the node forgets its state
and costs next to nothing until it returns.

The bands of the equalizer and the cuts of the utility are state-variable
filters, stable while a frequency moves, with the curves of the well-known
cookbook. A band that is off costs nothing. `AudEqualizerResponse` runs the
settings through the same calculation, so a plot shows what sounds.

The compressor and the gate measure the louder side and give both sides the
same gain. The compressor bends its curve over the knee and smooths the
reduction in dB, first with the release, then with the attack. The gate
opens at its threshold, closes once the input stayed 4 dB below it for the
hold time, and moves in a straight line in dB. With `interval` above 0 both
send `/reduction`, the largest reduction in dB since the last message, at
most 60 times a second.

The saturation is the hyperbolic tangent at four times the sample rate. At
48 kHz, what folds back below 20 kHz from a sine of 5 kHz at -6 dBFS stays
more than 60 dB below it, also at the highest drive.

The chorus delays each side by 14 ms and swings that delay along a sine by up
to 10 ms each way, the right side a quarter of a period ahead of the left. So
a mono input becomes wide. A jump of the depth glides with a time constant of
50 ms, and a new rate changes the speed of the swing, not its place.

The delays glide to a new time with a time constant of 50 ms, like a tape,
instead of clicking. The tempo delay reads the tempo of the segment at the
start of every block; its divisions are sorted by length: 1/32, 1/16T,
1/32D, 1/16, 1/8T, 1/16D, 1/8, 1/4T, 1/8D, 1/4, 1/2T, 1/4D, 1/2, 1/1T,
1/2D, 1/1.

In ping-pong the echoes of both delays alternate between the sides, and
`width` says how far they go: at 1 all the way, at 0 they stay in the
middle, half as loud on each side. What lies between moves them along a
straight line, so the sum of both sides never changes. The width acts behind
the delay lines: the dry signal, the times and the feedback stay as they are,
and at 1 no sample differs from a delay without it. A jump glides within
about 50 ms. Without ping-pong the width does nothing.

The limiter applies the input gain, takes the gain each frame needs to
stay below the ceiling - linked over all channels -, holds its minimum over
the look-ahead of L frames, lets a release follower raise it no faster than
the release, smooths it with a box filter of L + 1 frames and applies it to
the signal delayed by L frames, so every peak meets the fully reduced gain;
a final clamp to the ceiling guards the rounding. Samples that are not
finite - no number or infinite, also after the gain - count as silence.

The bench (`testing.dart`) registers the package with a host of its own,
runs one node through its vtable and times each process call of a dense
chord at -6 dBFS that decays into silence every 4 seconds. On an Apple M5
at 48 kHz, 256 frames per block, the mean per block is about 4 µs for
Freeverb, 3.5 µs for the plate, 2 µs for each delay, 1 µs for the limiter
and 0.6 µs for the tremolo - well below 0.1 % of the block. A channel
strip - utility with both cuts, equalizer with all eight bands, gate and
compressor - takes about 25 µs, 0.5 % of the block, the saturation 11 µs,
the chorus 3 µs.

### The Dart API

- `aud_dsp_effects.dart` is platform-neutral and compiles for the web: one
  class per node - `AudFreeverb`, `AudPlateReverb`, `AudStereoDelay`,
  `AudTempoDelay`, `AudLimiter`, `AudTremolo`, `AudUtility`,
  `AudEqualizer`, `AudGate`, `AudCompressor`, `AudSaturation`,
  `AudChorus` - holds its `typeId`, its `version`, the parameter ids,
  `params` in the order of their indices and `paramDescriptors` with ranges and defaults. `AudTempoDelay` adds
  `divisions`, `divisionBeats` and `maxSeconds`, `AudLimiter` adds
  `lookaheadSeconds` and `lookaheadFrames(sampleRate)`.
  `AudEqualizer.paramsOf` turns a list of `AudEqBand` into parameter
  values, and `AudGainReduction.of` reads the message of the gate and the
  compressor. `audDspEffectsVersion` is the version of the package.
- `aud_dsp_effects_ffi.dart` adds `AudDspEffects`: `name` and `register` -
  the register function - for the package list of an engine;
  `registerWith` registers with the host api of a graph and throws an
  `AudDspEffectsException` with the result `code` and the `operation` when
  the engine refuses. `AudEqualizerResponse.decibels` calculates the curve
  of an equalizer without a graph.
- `register`, `registerWith`, `AudEqualizerResponse.decibels` and
  `AudEffectsBench.measure` are recorded with `@RecordUse`: in a profile or release build the link hook keeps the
  native library only when the app uses one of them.
- `testing.dart` adds `AudEffectsBench.measure`, which returns an
  `AudEffectsBenchResult`: the mean, the p99 and the maximum in
  nanoseconds, their shares of the block and `toJson()`.

## Status

Before 1.0 — the API may change between minor versions. The package ships the nodes for a
master chain and a channel strip; the other effects of its description are
planned in `aud_audio_pm`.

## Contributing

Work is done ticket by ticket with the `gg` workflow; see the
[Develop Guide](doc/guides/develop-guide.md) and the
[Review Guide](doc/guides/for-ai/ai-review-guide.md). Every commit passes
`dart analyze`, `dart format`, `dart test` with 100 % coverage of `lib/`,
the native tests and the notices check.

## License

MIT — see [LICENSE](LICENSE). The vendored code under `src/third_party`
keeps its own licenses; [`src/third_party/NOTICES.md`](src/third_party/NOTICES.md)
names them and the audit of every node's origin.
