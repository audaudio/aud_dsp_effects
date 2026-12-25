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
  group('AudChorus', () {
    test('follows the indices of the C header', () {
      expect(AudChorus.typeId, bindings.AUD_DSP_EFFECTS_CHORUS_TYPE_ID);
      expect(AudChorus.params, hasLength(bindings.AUD_CHORUS_NUM_PARAMS));
      expect(
        {for (final (index, id) in AudChorus.params.indexed) id: index},
        {
          AudChorus.rate: bindings.AUD_CHORUS_PARAM_RATE,
          AudChorus.depth: bindings.AUD_CHORUS_PARAM_DEPTH,
          AudChorus.feedback: bindings.AUD_CHORUS_PARAM_FEEDBACK,
          AudChorus.mix: bindings.AUD_CHORUS_PARAM_MIX,
          AudChorus.bypass: bindings.AUD_CHORUS_PARAM_BYPASS,
        },
      );
    });

    test('delays by 14 ms in the middle of its swing', () {
      final graph = AudGraphFfi(listen: false, inputChannels: const [2]);
      addTearDown(graph.dispose);
      AudDspEffects.registerWith(graph.hostApi);
      final node = graph.createNode(AudChorus.typeId);
      graph.setParam(node, AudChorus.depth, 0);
      graph.setParam(node, AudChorus.mix, 1);
      graph.transaction((tx) {
        tx.connect(graph.io, node);
        tx.connect(node, graph.io);
      });
      graph.start();
      final signal = Float32List(4800)..[1000] = 1;
      final out = AudOfflineRenderer(graph).render(
        frames: 4800,
        inputs: [
          [signal, signal],
        ],
      )[0];
      for (final channel in out) {
        expect(channel.indexWhere((x) => x.abs() > 0.5), 1000 + 672);
      }
    });
  });
}
