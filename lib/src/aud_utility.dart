// @license
// Copyright (c) Audanika. All Rights Reserved.
//
// Use of this source code is governed by terms that can be
// found in the LICENSE file in the root of this package.

import 'package:aud_audio_core/aud_audio_core.dart';

// #############################################################################
/// The node `aud.effects.utility`: what a channel needs before its effects.
/// In this order a gain, the polarity of each side, the stereo width, a low
/// cut and a high cut. With its defaults it changes nothing. A mono input
/// feeds both sides; the output is stereo.
///
/// Every switch fades over 5 ms.
abstract final class AudUtility {
  // ...........................................................................
  /// The type id of the node.
  static const String typeId = 'aud.effects.utility';

  /// The version of the node type.
  static const int version = 1;

  // ...........................................................................
  // Parameters

  /// The gain in dB, -24 to 24; default 0.
  static const String gain = 'gain';

  /// Whether the polarity of the left side is turned, 0 or 1; default 0.
  static const String invertLeft = 'invert_left';

  /// Whether the polarity of the right side is turned, 0 or 1; default 0.
  static const String invertRight = 'invert_right';

  /// The gain of the difference between the sides, 0 (mono) to 2; default 1.
  static const String width = 'width';

  /// Whether the low cut works, 0 or 1; default 0.
  static const String lowCutOn = 'low_cut_on';

  /// The frequency below which the low cut takes away in Hz, 20 to 20000;
  /// default 80.
  static const String lowCut = 'low_cut';

  /// The slope of the low cut, [slope12] or [slope24]; default [slope12].
  static const String lowCutSlope = 'low_cut_slope';

  /// Whether the high cut works, 0 or 1; default 0.
  static const String highCutOn = 'high_cut_on';

  /// The frequency above which the high cut takes away in Hz, 20 to 20000;
  /// default 18000.
  static const String highCut = 'high_cut';

  /// The slope of the high cut, [slope12] or [slope24]; default [slope12].
  static const String highCutSlope = 'high_cut_slope';

  /// Whether the node hands its input through, 0 or 1; default 0. The switch
  /// fades over 5 ms and keeps the latency; a bypassed node forgets its state.
  static const String bypass = 'bypass';

  /// The value of a slope of 12 dB per octave.
  static const double slope12 = 0;

  /// The value of a slope of 24 dB per octave.
  static const double slope24 = 1;

  /// The parameter ids in the order of their indices.
  static const List<String> params = [
    gain,
    invertLeft,
    invertRight,
    width,
    lowCutOn,
    lowCut,
    lowCutSlope,
    highCutOn,
    highCut,
    highCutSlope,
    bypass,
  ];

  /// The parameters as the node declares them, in the order of their
  /// indices: ranges, defaults and flags.
  static const List<AudParamDescriptor> paramDescriptors = [
    AudParamDescriptor(
      id: gain,
      name: 'Gain',
      unit: 'dB',
      min: -24,
      max: 24,
      ramped: true,
    ),
    AudParamDescriptor(id: invertLeft, name: 'Invert left', boolean: true),
    AudParamDescriptor(id: invertRight, name: 'Invert right', boolean: true),
    AudParamDescriptor(
      id: width,
      name: 'Width',
      max: 2,
      defaultValue: 1,
      ramped: true,
    ),
    AudParamDescriptor(id: lowCutOn, name: 'Low cut on', boolean: true),
    AudParamDescriptor(
      id: lowCut,
      name: 'Low cut',
      unit: 'Hz',
      min: 20,
      max: 20000,
      defaultValue: 80,
      ramped: true,
    ),
    AudParamDescriptor(
      id: lowCutSlope,
      name: 'Low cut slope',
      stepped: true,
      steps: 2,
    ),
    AudParamDescriptor(id: highCutOn, name: 'High cut on', boolean: true),
    AudParamDescriptor(
      id: highCut,
      name: 'High cut',
      unit: 'Hz',
      min: 20,
      max: 20000,
      defaultValue: 18000,
      ramped: true,
    ),
    AudParamDescriptor(
      id: highCutSlope,
      name: 'High cut slope',
      stepped: true,
      steps: 2,
    ),
    AudParamDescriptor(id: bypass, name: 'Bypass', boolean: true),
  ];
}
