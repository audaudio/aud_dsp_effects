// @license
// Copyright (c) Audanika. All Rights Reserved.
//
// Use of this source code is governed by terms that can be
// found in the LICENSE file in the root of this package.

import 'dart:math';
import 'dart:typed_data';

import 'package:aud_audio_core/aud_audio_core.dart';
import 'package:aud_audio_graph/aud_audio_graph_ffi.dart';
import 'package:aud_dsp_effects/aud_dsp_effects_ffi.dart';
import 'package:test/test.dart';

void main() {
  const bands = [
    AudEqBand(type: AudEqBandType.lowCut, frequency: 80),
    AudEqBand(type: AudEqBandType.peak, frequency: 1000, gain: 9, quality: 2),
    AudEqBand(type: AudEqBandType.peak, frequency: 3000, gain: 9, isOn: false),
    AudEqBand(type: AudEqBandType.highShelf, frequency: 6000, gain: -6),
  ];

  group('AudEqualizerResponse', () {
    group('decibels(bands)', () {
      test('is flat without bands', () {
        final at = Float32List.fromList([20, 1000, 20000]);
        expect(AudEqualizerResponse.decibels(const [], frequencies: at), [
          0,
          0,
          0,
        ]);
        expect(
          AudEqualizerResponse.decibels(bands, frequencies: Float32List(0)),
          isEmpty,
        );
      });

      test('knows the points a band is made of', () {
        final result = AudEqualizerResponse.decibels(
          bands,
          frequencies: Float32List.fromList([80, 1000, 20000]),
        );
        expect(result[0], closeTo(-3, 0.05));
        expect(result[1], closeTo(9, 0.1));
        expect(result[2], closeTo(-6, 0.1));
      });

      test('shows what the node does to a sine', () {
        final graph = AudGraphFfi(listen: false, inputChannels: const [2]);
        addTearDown(graph.dispose);
        AudDspEffects.registerWith(graph.hostApi);
        final node = graph.createNode(AudEqualizer.typeId);
        AudEqualizer.paramsOf(bands)
            .forEach((id, value) => graph.setParam(node, id, value));
        graph.transaction((tx) {
          tx.connect(graph.io, node);
          tx.connect(node, graph.io);
        });
        graph.start();
        for (final hz in [100.0, 1100.0, 3000.0, 9000.0]) {
          final sine = Float32List.fromList([
            for (var i = 0; i < 48000; i++) 0.2 * sin(2 * pi * hz * i / 48000),
          ]);
          final out = AudOfflineRenderer(graph).render(
            frames: 48000,
            inputs: [
              [sine, sine],
            ],
          )[0][0];
          double power(Float32List x) =>
              x.skip(24000).fold(0.0, (sum, v) => sum + v * v);
          expect(
            AudEqualizerResponse.decibels(
              bands,
              frequencies: Float32List.fromList([hz]),
            ).single,
            closeTo(10 * log(power(out) / power(sine)) / ln10, 0.01),
            reason: '$hz Hz',
          );
        }
      });

      test('throws for a sample rate that is none', () {
        expect(
          () => AudEqualizerResponse.decibels(
            bands,
            frequencies: Float32List(1),
            sampleRate: 0,
          ),
          throwsA(
            isA<AudDspEffectsException>()
                .having((e) => e.code, 'code', AUD_ERROR_INVALID_ARGUMENT)
                .having(
                  (e) => e.operation,
                  'operation',
                  'the curve of the equalizer',
                ),
          ),
        );
      });
    });
  });
}
