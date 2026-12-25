// @license
// Copyright (c) Audanika. All Rights Reserved.
//
// Use of this source code is governed by terms that can be
// found in the LICENSE file in the root of this package.

import 'package:aud_audio_core/aud_audio_core.dart';

// #############################################################################
/// The node `aud.effects.saturation`: it rounds off what is loud with the
/// hyperbolic tangent and adds odd harmonics. A mono input feeds both sides;
/// the output is stereo.
///
/// The curve runs at four times the sample rate, so that its harmonics do
/// not fold down as false tones. The filters for it delay the signal by
/// [latencyFrames], which the node reports; its dry signal is as late.
abstract final class AudSaturation {
  // ...........................................................................
  /// The type id of the node.
  static const String typeId = 'aud.effects.saturation';

  /// The version of the node type.
  static const int version = 1;

  /// The latency of the node in frames, at every sample rate.
  static const int latencyFrames = 30;

  // ...........................................................................
  // Parameters

  /// The gain into the curve in dB, 0 to 24; default 6.
  static const String drive = 'drive';

  /// The gain of the saturated signal in dB, -24 to 24; default 0.
  static const String output = 'output';

  /// The crossfade from the input (0) to the saturated signal (1); default 1.
  static const String mix = 'mix';

  /// Whether the node hands its input through, 0 or 1; default 0. The switch
  /// fades over 5 ms and keeps the latency; a bypassed node forgets its state.
  static const String bypass = 'bypass';

  /// The parameter ids in the order of their indices.
  static const List<String> params = [drive, output, mix, bypass];

  /// The parameters as the node declares them, in the order of their
  /// indices: ranges, defaults and flags.
  static const List<AudParamDescriptor> paramDescriptors = [
    AudParamDescriptor(
      id: drive,
      name: 'Drive',
      unit: 'dB',
      max: 24,
      defaultValue: 6,
      ramped: true,
    ),
    AudParamDescriptor(
      id: output,
      name: 'Output',
      unit: 'dB',
      min: -24,
      max: 24,
      ramped: true,
    ),
    AudParamDescriptor(id: mix, name: 'Mix', defaultValue: 1, ramped: true),
    AudParamDescriptor(id: bypass, name: 'Bypass', boolean: true),
  ];
}
