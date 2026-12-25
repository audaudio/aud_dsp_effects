// @license
// Copyright (c) Audanika. All Rights Reserved.
//
// Use of this source code is governed by terms that can be
// found in the LICENSE file in the root of this package.

import 'package:aud_audio_core/aud_audio_core.dart';
import 'package:aud_dsp_effects/aud_dsp_effects.dart';
import 'package:test/test.dart';

void main() {
  group('AudGainReduction', () {
    group('of(message)', () {
      test('reads the reduction in dB', () {
        expect(
          AudGainReduction.of(AudOscMessage(AudGainReduction.path, [6.5])),
          6.5,
        );
      });

      test('is null for another message', () {
        for (final message in [
          AudOscMessage('/levels', [6.5]),
          AudOscMessage(AudGainReduction.path),
          AudOscMessage(AudGainReduction.path, ['loud']),
        ]) {
          expect(AudGainReduction.of(message), isNull);
        }
      });
    });
  });
}
