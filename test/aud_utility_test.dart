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
  group('AudUtility', () {
    test('follows the indices of the C header', () {
      expect(AudUtility.typeId, bindings.AUD_DSP_EFFECTS_UTILITY_TYPE_ID);
      expect(AudUtility.params, hasLength(bindings.AUD_UTILITY_NUM_PARAMS));
      expect(
        {for (final (index, id) in AudUtility.params.indexed) id: index},
        {
          AudUtility.gain: bindings.AUD_UTILITY_PARAM_GAIN,
          AudUtility.invertLeft: bindings.AUD_UTILITY_PARAM_INVERT_LEFT,
          AudUtility.invertRight: bindings.AUD_UTILITY_PARAM_INVERT_RIGHT,
          AudUtility.width: bindings.AUD_UTILITY_PARAM_WIDTH,
          AudUtility.lowCutOn: bindings.AUD_UTILITY_PARAM_LOW_CUT_ON,
          AudUtility.lowCut: bindings.AUD_UTILITY_PARAM_LOW_CUT,
          AudUtility.lowCutSlope: bindings.AUD_UTILITY_PARAM_LOW_CUT_SLOPE,
          AudUtility.highCutOn: bindings.AUD_UTILITY_PARAM_HIGH_CUT_ON,
          AudUtility.highCut: bindings.AUD_UTILITY_PARAM_HIGH_CUT,
          AudUtility.highCutSlope: bindings.AUD_UTILITY_PARAM_HIGH_CUT_SLOPE,
          AudUtility.bypass: bindings.AUD_UTILITY_PARAM_BYPASS,
        },
      );
      expect(AudUtility.slope12, bindings.AUD_CUT_SLOPE_12);
      expect(AudUtility.slope24, bindings.AUD_CUT_SLOPE_24);
    });

    test('changes nothing, then turns a side before it makes mono', () {
      final graph = AudGraphFfi(
        listen: false,
        maxFrames: 128,
        inputChannels: const [2],
      );
      addTearDown(graph.dispose);
      AudDspEffects.registerWith(graph.hostApi);
      final node = graph.createNode(AudUtility.typeId);
      graph.transaction((tx) {
        tx.connect(graph.io, node);
        tx.connect(node, graph.io);
      });
      graph.start();
      final left = Float32List(4800)..fillRange(0, 4800, 0.5);
      final right = Float32List(4800)..fillRange(0, 4800, 0.25);
      List<Float32List> render() => AudOfflineRenderer(graph).render(
        frames: 4800,
        inputs: [
          [left, right],
        ],
      )[0];
      expect(render(), [left, right]);
      graph.setParam(node, AudUtility.width, 0);
      graph.setParam(node, AudUtility.invertRight, 1);
      final out = render();
      expect(out[0].last, closeTo(0.125, 1e-6));
      expect(out[1].last, closeTo(0.125, 1e-6));
    });
  });
}
