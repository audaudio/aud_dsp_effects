// @license
// Copyright (c) Audanika. All Rights Reserved.
//
// Use of this source code is governed by terms that can be
// found in the LICENSE file in the root of this package.

import 'package:aud_dsp_effects/aud_dsp_effects_ffi.dart';
import 'package:aud_dsp_effects/src/aud_dsp_effects_bindings_generated.dart'
    as bindings;
import 'package:test/test.dart';

void main() {
  group('AudEqBandType', () {
    test('follows the types of the C header', () {
      expect(AudEqBandType.values, hasLength(bindings.AUD_EQ_NUM_TYPES));
      expect(
        {for (final type in AudEqBandType.values) type: type.index},
        {
          AudEqBandType.lowCut: bindings.AUD_EQ_TYPE_LOW_CUT,
          AudEqBandType.lowShelf: bindings.AUD_EQ_TYPE_LOW_SHELF,
          AudEqBandType.peak: bindings.AUD_EQ_TYPE_PEAK,
          AudEqBandType.notch: bindings.AUD_EQ_TYPE_NOTCH,
          AudEqBandType.highShelf: bindings.AUD_EQ_TYPE_HIGH_SHELF,
          AudEqBandType.highCut: bindings.AUD_EQ_TYPE_HIGH_CUT,
        },
      );
    });
  });

  group('AudEqBand', () {
    test('compares by its values', () {
      final band = AudEqBand.example();
      expect(band, AudEqBand.example());
      expect(band.hashCode, AudEqBand.example().hashCode);
      for (final other in [
        AudEqBand.example(type: AudEqBandType.notch),
        AudEqBand.example(frequency: 20),
        AudEqBand.example(gain: -6),
        AudEqBand.example(quality: 2),
        AudEqBand.example(isOn: false),
        Object(),
      ]) {
        expect(band, isNot(other));
      }
    });

    group('toString()', () {
      test('names what it does', () {
        expect(
          [
            AudEqBand.example().toString(),
            AudEqBand.example(isOn: false).toString(),
          ],
          [
            'AudEqBand(peak, 1000.0 Hz, 6.0 dB, quality 1.0, on)',
            'AudEqBand(peak, 1000.0 Hz, 6.0 dB, quality 1.0, off)',
          ],
        );
      });
    });
  });

  group('AudEqualizer', () {
    test('follows the indices of the C header', () {
      expect(AudEqualizer.typeId, bindings.AUD_DSP_EFFECTS_EQ_TYPE_ID);
      expect(AudEqualizer.numBands, bindings.AUD_EQ_NUM_BANDS);
      expect(AudEqualizer.defaultBands, hasLength(AudEqualizer.numBands));
      expect(AudEqualizer.params, hasLength(bindings.AUD_EQ_NUM_PARAMS));
      for (var band = 0; band < AudEqualizer.numBands; band++) {
        final first = band * bindings.AUD_EQ_PARAMS_PER_BAND;
        expect(
          {
            for (final id in [
              AudEqualizer.on(band),
              AudEqualizer.type(band),
              AudEqualizer.frequency(band),
              AudEqualizer.gain(band),
              AudEqualizer.quality(band),
            ])
              id: AudEqualizer.params.indexOf(id) - first,
          },
          {
            'on$band': bindings.AUD_EQ_PARAM_ON,
            'type$band': bindings.AUD_EQ_PARAM_TYPE,
            'frequency$band': bindings.AUD_EQ_PARAM_FREQUENCY,
            'gain$band': bindings.AUD_EQ_PARAM_GAIN,
            'quality$band': bindings.AUD_EQ_PARAM_QUALITY,
          },
        );
      }
      expect(
        AudEqualizer.params.indexOf(AudEqualizer.bypass),
        bindings.AUD_EQ_PARAM_BYPASS,
      );
    });

    test('refuses a band it does not have', () {
      expect(() => AudEqualizer.on(8), throwsRangeError);
      expect(() => AudEqualizer.gain(-1), throwsRangeError);
    });

    group('paramsOf(bands)', () {
      test('sets the bands and switches the others off', () {
        final params = AudEqualizer.paramsOf([
          AudEqBand.example(type: AudEqBandType.highShelf),
          AudEqBand.example(isOn: false),
        ]);
        expect(params, {
          'on0': 1,
          'type0': 4,
          'frequency0': 1000,
          'gain0': 6,
          'quality0': 1,
          'on1': 0,
          'type1': 2,
          'frequency1': 1000,
          'gain1': 6,
          'quality1': 1,
          for (var band = 2; band < 8; band++) 'on$band': 0,
        });
      });

      test('refuses more bands than the node has', () {
        expect(
          () => AudEqualizer.paramsOf(List.filled(9, AudEqBand.example())),
          throwsArgumentError,
        );
      });
    });
  });
}
