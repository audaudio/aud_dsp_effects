// @license
// Copyright (c) Audanika. All Rights Reserved.
//
// Use of this source code is governed by terms that can be
// found in the LICENSE file in the root of this package.

import 'package:aud_audio_core/aud_audio_core.dart';

// #############################################################################
/// Reads the message with which a compressor or a gate reports how far it
/// lowers the gain, for a meter. The nodes send it when their parameter
/// `interval` is above 0.
///
/// ```dart
/// graph.messages.listen((event) {
///   final reduction = AudGainReduction.of(event.message);
///   if (reduction != null) meters[event.node]?.show(reduction);
/// });
/// ```
abstract final class AudGainReduction {
  // ...........................................................................
  /// The path of the message.
  static const String path = '/reduction';

  /// The largest reduction since the last message in dB, from 0 up; null for
  /// another [message].
  static double? of(AudOscMessage message) => switch (message.arguments) {
    [final double reduction] when message.address == path => reduction,
    _ => null,
  };
}
