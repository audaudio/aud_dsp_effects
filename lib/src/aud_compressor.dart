// @license
// Copyright (c) Audanika. All Rights Reserved.
//
// Use of this source code is governed by terms that can be
// found in the LICENSE file in the root of this package.

import 'package:aud_audio_core/aud_audio_core.dart';

// #############################################################################
/// The node `aud.effects.compressor`: it lowers what is louder than
/// [threshold], both sides by the same gain. A mono input feeds both sides;
/// the output is stereo.
///
/// The curve bends over [knee] around the threshold; a peak detector in dB
/// follows it with [attack] and [release]. There is no look-ahead, so the
/// node has no latency, and a fast peak gets through at the start of the
/// attack. With [interval] above 0 the node reports its reduction, which
/// `AudGainReduction` reads.
abstract final class AudCompressor {
  // ...........................................................................
  /// The type id of the node.
  static const String typeId = 'aud.effects.compressor';

  /// The version of the node type.
  static const int version = 1;

  // ...........................................................................
  // Parameters

  /// The level above which the gain falls in dBFS, -60 to 0; default -18.
  static const String threshold = 'threshold';

  /// The dB of input per dB of output above the threshold, 1 to 20;
  /// default 4.
  static const String ratio = 'ratio';

  /// The time for 63 % of a reduction in seconds, 0.0001 to 0.2;
  /// default 0.01.
  static const String attack = 'attack';

  /// The time for 63 % of the way back in seconds, 0.005 to 2; default 0.1.
  static const String release = 'release';

  /// The width of the bend around the threshold in dB, 0 to 24; default 6.
  static const String knee = 'knee';

  /// The gain behind the reduction in dB, 0 to 24; default 0.
  static const String makeup = 'makeup';

  /// The crossfade from the input (0) to the compressed signal (1);
  /// default 1.
  static const String mix = 'mix';

  /// The time between two messages with the reduction in seconds, 0 to 1. 0,
  /// the default, sends none; a value below 1/60 counts as 1/60.
  static const String interval = 'interval';

  /// Whether the node hands its input through, 0 or 1; default 0. The switch
  /// fades over 5 ms and keeps the latency; a bypassed node forgets its state.
  static const String bypass = 'bypass';

  /// The parameter ids in the order of their indices.
  static const List<String> params = [
    threshold,
    ratio,
    attack,
    release,
    knee,
    makeup,
    mix,
    interval,
    bypass,
  ];

  /// The parameters as the node declares them, in the order of their
  /// indices: ranges, defaults and flags.
  static const List<AudParamDescriptor> paramDescriptors = [
    AudParamDescriptor(
      id: threshold,
      name: 'Threshold',
      unit: 'dB',
      min: -60,
      max: 0,
      defaultValue: -18,
      ramped: true,
    ),
    AudParamDescriptor(
      id: ratio,
      name: 'Ratio',
      min: 1,
      max: 20,
      defaultValue: 4,
      ramped: true,
    ),
    AudParamDescriptor(
      id: attack,
      name: 'Attack',
      unit: 's',
      min: 0.0001,
      max: 0.2,
      defaultValue: 0.01,
      ramped: true,
    ),
    AudParamDescriptor(
      id: release,
      name: 'Release',
      unit: 's',
      min: 0.005,
      max: 2,
      defaultValue: 0.1,
      ramped: true,
    ),
    AudParamDescriptor(
      id: knee,
      name: 'Knee',
      unit: 'dB',
      max: 24,
      defaultValue: 6,
      ramped: true,
    ),
    AudParamDescriptor(
      id: makeup,
      name: 'Make-up',
      unit: 'dB',
      max: 24,
      ramped: true,
    ),
    AudParamDescriptor(id: mix, name: 'Mix', defaultValue: 1, ramped: true),
    AudParamDescriptor(id: interval, name: 'Interval', unit: 's', ramped: true),
    AudParamDescriptor(id: bypass, name: 'Bypass', boolean: true),
  ];
}
