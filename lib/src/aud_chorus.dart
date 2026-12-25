// @license
// Copyright (c) Audanika. All Rights Reserved.
//
// Use of this source code is governed by terms that can be
// found in the LICENSE file in the root of this package.

import 'package:aud_audio_core/aud_audio_core.dart';

// #############################################################################
/// The node `aud.effects.chorus`: DunneAudioKit's modulated delay. A delay per
/// side swings around 14 ms; mixed with the input it thickens a sound. The
/// sides swing a quarter of a period apart, so a mono input, which feeds both,
/// becomes wide. The output is stereo.
abstract final class AudChorus {
  // ...........................................................................
  /// The type id of the node.
  static const String typeId = 'aud.effects.chorus';

  /// The version of the node type.
  static const int version = 1;

  // ...........................................................................
  // Parameters

  /// The frequency of the swing in Hz, 0.1 to 10; default 1.
  static const String rate = 'rate';

  /// The swing of the delay around 14 ms, 0 to 1 for up to 10 ms each way;
  /// default 0.25. A jump glides with a time constant of 50 ms.
  static const String depth = 'depth';

  /// How much of the delayed signal goes in again, 0 to 0.95; default 0.
  static const String feedback = 'feedback';

  /// The crossfade from the input (0) to the delayed signal (1); default 0.25.
  static const String mix = 'mix';

  /// Whether the node hands its input through, 0 or 1; default 0. The switch
  /// fades over 5 ms; a bypassed node forgets its state.
  static const String bypass = 'bypass';

  /// The parameter ids in the order of their indices.
  static const List<String> params = [rate, depth, feedback, mix, bypass];

  /// The parameters as the node declares them, in the order of their
  /// indices: ranges, defaults and flags.
  static const List<AudParamDescriptor> paramDescriptors = [
    AudParamDescriptor(
      id: rate,
      name: 'Rate',
      unit: 'Hz',
      min: 0.1,
      max: 10,
      defaultValue: 1,
      ramped: true,
    ),
    AudParamDescriptor(
      id: depth,
      name: 'Depth',
      defaultValue: 0.25,
      ramped: true,
    ),
    AudParamDescriptor(id: feedback, name: 'Feedback', max: 0.95, ramped: true),
    AudParamDescriptor(id: mix, name: 'Mix', defaultValue: 0.25, ramped: true),
    AudParamDescriptor(id: bypass, name: 'Bypass', boolean: true),
  ];
}
