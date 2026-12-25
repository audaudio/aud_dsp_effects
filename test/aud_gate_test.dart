// @license
// Copyright (c) Audanika. All Rights Reserved.
//
// Use of this source code is governed by terms that can be
// found in the LICENSE file in the root of this package.

import 'dart:typed_data';

import 'package:aud_audio_graph/aud_audio_graph_ffi.dart';
import 'package:aud_dsp_effects/aud_dsp_effects_ffi.dart';
import 'package:aud_dsp_effects/src/aud_dsp_effects_bindings_generated.dart'
    as bindings;
import 'package:test/test.dart';

void main() {
  group('AudGate', () {
    test('follows the indices of the C header', () {
      expect(AudGate.typeId, bindings.AUD_DSP_EFFECTS_GATE_TYPE_ID);
      expect(AudGate.params, hasLength(bindings.AUD_GATE_NUM_PARAMS));
      expect(
        {for (final (index, id) in AudGate.params.indexed) id: index},
        {
          AudGate.threshold: bindings.AUD_GATE_PARAM_THRESHOLD,
          AudGate.range: bindings.AUD_GATE_PARAM_RANGE,
          AudGate.attack: bindings.AUD_GATE_PARAM_ATTACK,
          AudGate.hold: bindings.AUD_GATE_PARAM_HOLD,
          AudGate.release: bindings.AUD_GATE_PARAM_RELEASE,
          AudGate.interval: bindings.AUD_GATE_PARAM_INTERVAL,
          AudGate.bypass: bindings.AUD_GATE_PARAM_BYPASS,
        },
      );
    });

    test('lowers what is quiet by its range', () {
      final graph = AudGraphFfi(listen: false, inputChannels: const [2]);
      addTearDown(graph.dispose);
      AudDspEffects.registerWith(graph.hostApi);
      final node = graph.createNode(AudGate.typeId);
      graph.setParam(node, AudGate.range, 20);
      graph.transaction((tx) {
        tx.connect(graph.io, node);
        tx.connect(node, graph.io);
      });
      graph.start();
      double last(double level) {
        final signal = Float32List(24000)..fillRange(0, 24000, level);
        return AudOfflineRenderer(graph)
            .render(
              frames: 24000,
              inputs: [
                [signal, signal],
              ],
            )[0][0]
            .last;
      }

      expect(last(0.5), 0.5);
      expect(last(0.001), closeTo(0.0001, 1e-8));
    });
  });
}
