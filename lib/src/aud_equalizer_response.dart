// @license
// Copyright (c) Audanika. All Rights Reserved.
//
// Use of this source code is governed by terms that can be
// found in the LICENSE file in the root of this package.

import 'dart:ffi';
import 'dart:typed_data';

import 'package:aud_audio_core/aud_audio_core.dart';
import 'package:ffi/ffi.dart';
import 'package:meta/meta.dart';

import 'aud_dsp_effects_bindings_generated.dart' as bindings;
import 'aud_dsp_effects_ffi.dart';
import 'aud_equalizer.dart';

// #############################################################################
/// The curve of an [AudEqualizer]: what it does to every frequency, for a
/// plot. It comes from the calculation the node filters with, so it shows
/// what sounds, and it needs neither a graph nor a node.
abstract final class AudEqualizerResponse {
  // ...........................................................................
  /// The gain of [bands] in dB at each of [frequencies] in Hz, at least -200.
  ///
  /// The call is synchronous and short; it does not belong on the audio
  /// thread. A value of a band out of its range counts like in the node.
  /// Throws an [AudDspEffectsException] for a [sampleRate] that is none.
  @RecordUse()
  static Float32List decibels(
    List<AudEqBand> bands, {
    required Float32List frequencies,
    double sampleRate = 48000,
  }) => using((arena) {
    final params = AudEqualizer.paramsOf(bands);
    final values = arena<Float>(AudEqualizer.params.length);
    var count = 0;
    for (var band = 0; band < bands.length; band++) {
      for (final id in [
        AudEqualizer.on(band),
        AudEqualizer.type(band),
        AudEqualizer.frequency(band),
        AudEqualizer.gain(band),
        AudEqualizer.quality(band),
      ]) {
        values[count++] = params[id]!;
      }
    }
    final at = arena<Float>(frequencies.length + 1);
    at.asTypedList(frequencies.length).setAll(0, frequencies);
    final result = arena<Float>(frequencies.length + 1);
    final code = bindings.aud_dsp_effects_eq_response(
      values,
      count,
      sampleRate,
      at,
      frequencies.length,
      result,
    );
    if (code != AUD_OK) {
      throw AudDspEffectsException(
        code: code,
        operation: 'the curve of the equalizer',
      );
    }
    return Float32List.fromList(result.asTypedList(frequencies.length));
  });
}
