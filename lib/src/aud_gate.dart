// @license
// Copyright (c) Audanika. All Rights Reserved.
//
// Use of this source code is governed by terms that can be
// found in the LICENSE file in the root of this package.

import 'package:aud_audio_core/aud_audio_core.dart';

// #############################################################################
/// The node `aud.effects.gate`: it closes while the input is quiet, both
/// sides together. A mono input feeds both sides; the output is stereo.
///
/// The gate opens at [threshold] and closes once the input stayed 4 dB below
/// it for [hold], so a level around the threshold does not make it chatter.
/// The closed gate lowers the gain by [range]. With [interval] above 0 the
/// node reports its reduction, which `AudGainReduction` reads.
abstract final class AudGate {
  // ...........................................................................
  /// The type id of the node.
  static const String typeId = 'aud.effects.gate';

  /// The version of the node type.
  static const int version = 1;

  // ...........................................................................
  // Parameters

  /// The level that opens the gate in dBFS, -80 to 0; default -40. It closes
  /// 4 dB below.
  static const String threshold = 'threshold';

  /// How far the closed gate lowers the gain in dB, 0 to 80; default 80.
  static const String range = 'range';

  /// The time from closed to open in seconds, 0.0001 to 0.1; default 0.001.
  static const String attack = 'attack';

  /// How long the gate stays open once the input is quiet in seconds, 0 to
  /// 2; default 0.05.
  static const String hold = 'hold';

  /// The time from open to closed in seconds, 0.005 to 2; default 0.1.
  static const String release = 'release';

  /// The time between two messages with the reduction in seconds, 0 to 1. 0,
  /// the default, sends none; a value below 1/60 counts as 1/60.
  static const String interval = 'interval';

  /// Whether the node hands its input through, 0 or 1; default 0. The switch
  /// fades over 5 ms and keeps the latency; a bypassed node forgets its state.
  static const String bypass = 'bypass';

  /// The parameter ids in the order of their indices.
  static const List<String> params = [
    threshold,
    range,
    attack,
    hold,
    release,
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
      min: -80,
      max: 0,
      defaultValue: -40,
      ramped: true,
    ),
    AudParamDescriptor(
      id: range,
      name: 'Range',
      unit: 'dB',
      max: 80,
      defaultValue: 80,
      ramped: true,
    ),
    AudParamDescriptor(
      id: attack,
      name: 'Attack',
      unit: 's',
      min: 0.0001,
      max: 0.1,
      defaultValue: 0.001,
      ramped: true,
    ),
    AudParamDescriptor(
      id: hold,
      name: 'Hold',
      unit: 's',
      max: 2,
      defaultValue: 0.05,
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
    AudParamDescriptor(id: interval, name: 'Interval', unit: 's', ramped: true),
    AudParamDescriptor(id: bypass, name: 'Bypass', boolean: true),
  ];
}
