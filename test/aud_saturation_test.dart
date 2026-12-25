// @license
// Copyright (c) Audanika. All Rights Reserved.
//
// Use of this source code is governed by terms that can be
// found in the LICENSE file in the root of this package.

import 'dart:math';
import 'dart:typed_data';

import 'package:aud_audio_graph/aud_audio_graph_ffi.dart';
import 'package:aud_dsp_effects/aud_dsp_effects_ffi.dart';
import 'package:aud_dsp_effects/src/aud_dsp_effects_bindings_generated.dart'
    as bindings;
import 'package:test/test.dart';

void main() {
  group('AudSaturation', () {
    test('follows the indices of the C header', () {
      expect(AudSaturation.typeId, bindings.AUD_DSP_EFFECTS_SATURATION_TYPE_ID);
      expect(
        AudSaturation.params,
        hasLength(bindings.AUD_SATURATION_NUM_PARAMS),
      );
      expect(
        {for (final (index, id) in AudSaturation.params.indexed) id: index},
        {
          AudSaturation.drive: bindings.AUD_SATURATION_PARAM_DRIVE,
          AudSaturation.output: bindings.AUD_SATURATION_PARAM_OUTPUT,
          AudSaturation.mix: bindings.AUD_SATURATION_PARAM_MIX,
          AudSaturation.bypass: bindings.AUD_SATURATION_PARAM_BYPASS,
        },
      );
    });

    test('bends a level along the hyperbolic tangent', () {
      final graph = AudGraphFfi(listen: false, inputChannels: const [2]);
      addTearDown(graph.dispose);
      AudDspEffects.registerWith(graph.hostApi);
      final node = graph.createNode(AudSaturation.typeId);
      graph.setParam(node, AudSaturation.drive, 20);
      graph.setParam(node, AudSaturation.output, -20);
      graph.transaction((tx) {
        tx.connect(graph.io, node);
        tx.connect(node, graph.io);
      });
      graph.start();
      expect(graph.latencyOf(node), AudSaturation.latencyFrames);
      double tanh(double x) => (exp(2 * x) - 1) / (exp(2 * x) + 1);
      for (final level in [0.01, 0.1, 0.5]) {
        final signal = Float32List(4800)..fillRange(0, 4800, level);
        final out = AudOfflineRenderer(graph).render(
          frames: 4800,
          inputs: [
            [signal, signal],
          ],
        )[0][0];
        expect(out.last, closeTo(0.1 * tanh(10 * level), 1e-4));
      }
    });
  });
}
