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
  group('AudCompressor', () {
    test('follows the indices of the C header', () {
      expect(AudCompressor.typeId, bindings.AUD_DSP_EFFECTS_COMPRESSOR_TYPE_ID);
      expect(
        AudCompressor.params,
        hasLength(bindings.AUD_COMPRESSOR_NUM_PARAMS),
      );
      expect(
        {for (final (index, id) in AudCompressor.params.indexed) id: index},
        {
          AudCompressor.threshold: bindings.AUD_COMPRESSOR_PARAM_THRESHOLD,
          AudCompressor.ratio: bindings.AUD_COMPRESSOR_PARAM_RATIO,
          AudCompressor.attack: bindings.AUD_COMPRESSOR_PARAM_ATTACK,
          AudCompressor.release: bindings.AUD_COMPRESSOR_PARAM_RELEASE,
          AudCompressor.knee: bindings.AUD_COMPRESSOR_PARAM_KNEE,
          AudCompressor.makeup: bindings.AUD_COMPRESSOR_PARAM_MAKEUP,
          AudCompressor.mix: bindings.AUD_COMPRESSOR_PARAM_MIX,
          AudCompressor.interval: bindings.AUD_COMPRESSOR_PARAM_INTERVAL,
          AudCompressor.bypass: bindings.AUD_COMPRESSOR_PARAM_BYPASS,
        },
      );
    });

    test('reports the reduction the signal shows', () async {
      final graph = AudGraphFfi(maxFrames: 128, inputChannels: const [2]);
      addTearDown(graph.dispose);
      AudDspEffects.registerWith(graph.hostApi);
      final node = graph.createNode(AudCompressor.typeId);
      graph.setParam(node, AudCompressor.threshold, -30);
      graph.setParam(node, AudCompressor.interval, 0.1);
      graph.transaction((tx) {
        tx.connect(graph.io, node);
        tx.connect(node, graph.io);
      });
      final reductions = <double?>[];
      final senders = <int>{};
      graph.messages.listen((event) {
        reductions.add(AudGainReduction.of(event.message));
        senders.add(event.node);
      });
      graph.start();
      final ones = Float32List(48000)..fillRange(0, 48000, 0.5);
      final out = AudOfflineRenderer(graph).render(
        frames: 48000,
        inputs: [
          [ones, ones],
        ],
      )[0][0];
      await Future<void>.delayed(const Duration(milliseconds: 200));
      expect(reductions, hasLength(10));
      expect(senders, {node.handle});
      expect(reductions.last, closeTo(-20 * log(out.last / 0.5) / ln10, 0.1));
      // -6 dBFS is 24 dB over the threshold: three quarters of it go.
      expect(reductions.last, closeTo(18, 0.05));
    });
  });
}
