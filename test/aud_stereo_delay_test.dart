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
  // The node between the stereo input and the output of a graph at 48 kHz,
  // with [params] set; renders an impulse on both inputs and returns the
  // output channels.
  List<Float32List> echoes(Map<String, double> params, {int frames = 24000}) {
    final graph = AudGraphFfi(
      listen: false,
      maxFrames: 128,
      inputChannels: const [2],
    );
    addTearDown(graph.dispose);
    AudDspEffects.registerWith(graph.hostApi);
    final node = graph.createNode(AudStereoDelay.typeId);
    params.forEach((id, value) => graph.setParam(node, id, value));
    graph.transaction((tx) {
      tx.connect(graph.io, node);
      tx.connect(node, graph.io);
    });
    graph.start();
    final input = Float32List(frames)..[0] = 1;
    return AudOfflineRenderer(graph).render(
      frames: frames,
      blockFrames: 128,
      inputs: [
        [input, input],
      ],
    )[0];
  }

  group('AudStereoDelay', () {
    test('follows the indices of the C header', () {
      expect(
        AudStereoDelay.typeId,
        bindings.AUD_DSP_EFFECTS_STEREO_DELAY_TYPE_ID,
      );
      expect(
        AudStereoDelay.params,
        hasLength(bindings.AUD_STEREO_DELAY_NUM_PARAMS),
      );
      expect(
        {for (final (index, id) in AudStereoDelay.params.indexed) id: index},
        {
          AudStereoDelay.time: bindings.AUD_STEREO_DELAY_PARAM_TIME,
          AudStereoDelay.feedback: bindings.AUD_STEREO_DELAY_PARAM_FEEDBACK,
          AudStereoDelay.mix: bindings.AUD_STEREO_DELAY_PARAM_MIX,
          AudStereoDelay.pingPong: bindings.AUD_STEREO_DELAY_PARAM_PING_PONG,
          AudStereoDelay.width: bindings.AUD_STEREO_DELAY_PARAM_WIDTH,
          AudStereoDelay.bypass: bindings.AUD_STEREO_DELAY_PARAM_BYPASS,
        },
      );
    });

    test('echoes after its time with the feedback', () {
      final out = echoes({
        AudStereoDelay.time: 0.125,
        AudStereoDelay.feedback: 0.5,
        AudStereoDelay.mix: 1,
      });
      for (final channel in out) {
        expect(
          [channel[0], channel[6000], channel[12000], channel[18000]],
          [0, closeTo(1, 1e-6), closeTo(0.5, 1e-6), closeTo(0.25, 1e-6)],
        );
      }
    });

    test('crossfades from dry at mix 0 to wet at mix 1', () {
      // DunneAudioKit's mix was inverted; the port's is not.
      final out = echoes({
        AudStereoDelay.time: 0.125,
        AudStereoDelay.feedback: 0,
        AudStereoDelay.mix: 0.25,
      });
      expect(
        [out[0][0], out[0][6000]],
        [closeTo(0.75, 1e-6), closeTo(0.25, 1e-6)],
      );
    });

    test('alternates the sides in ping-pong', () {
      final out = echoes({
        AudStereoDelay.time: 0.125,
        AudStereoDelay.feedback: 0.5,
        AudStereoDelay.mix: 1,
        AudStereoDelay.pingPong: 1,
      });
      expect([out[0][6000], out[1][6000]], [closeTo(1, 1e-6), 0]);
      expect([out[0][12000], out[1][12000]], [0, closeTo(1, 1e-6)]);
    });

    group('width', () {
      const pingPong = {
        AudStereoDelay.time: 0.125,
        AudStereoDelay.feedback: 0.5,
        AudStereoDelay.mix: 1.0,
        AudStereoDelay.pingPong: 1.0,
      };

      test('sends the echoes all the way to the sides at 1, the default', () {
        expect(
          echoes({...pingPong, AudStereoDelay.width: 1}),
          echoes(pingPong),
        );
      });

      test('keeps the echoes in the middle at 0', () {
        final out = echoes({...pingPong, AudStereoDelay.width: 0});
        expect(out[0], out[1]);
        expect(
          [out[0][6000], out[0][12000]],
          [closeTo(0.5, 1e-6), closeTo(0.5, 1e-6)],
        );
      });

      test('moves the echoes half way at 0.5', () {
        final out = echoes({...pingPong, AudStereoDelay.width: 0.5});
        expect(
          [out[0][6000], out[1][6000]],
          [closeTo(0.75, 1e-6), closeTo(0.25, 1e-6)],
        );
        expect(
          [out[0][12000], out[1][12000]],
          [closeTo(0.25, 1e-6), closeTo(0.75, 1e-6)],
        );
      });

      test('leaves the dry signal', () {
        final out = echoes({
          ...pingPong,
          AudStereoDelay.mix: 0.25,
          AudStereoDelay.width: 0,
        });
        expect([out[0][0], out[1][0]], [0.75, 0.75]);
      });

      test('does nothing without ping-pong', () {
        final params = {...pingPong, AudStereoDelay.pingPong: 0.0};
        expect(echoes({...params, AudStereoDelay.width: 0}), echoes(params));
      });

      test('changes without a step while the delay plays', () {
        final graph = AudGraphFfi(
          listen: false,
          maxFrames: 128,
          inputChannels: const [2],
        );
        addTearDown(graph.dispose);
        AudDspEffects.registerWith(graph.hostApi);
        final node = graph.createNode(AudStereoDelay.typeId);
        pingPong.forEach((id, value) => graph.setParam(node, id, value));
        graph.transaction((tx) {
          tx.connect(graph.io, node);
          tx.connect(node, graph.io);
        });
        graph.start();
        final renderer = AudOfflineRenderer(graph);
        // Both sides hear a sine of 100 Hz, one upside down: the echo of the
        // right side comes 0.125 s after the one of the left side. A quarter
        // of a period moves the jump to a peak.
        List<Float32List> play(int from, int frames) {
          final tone = Float32List.fromList([
            for (var i = from; i < from + frames; i++)
              0.5 * sin(2 * pi * 100 * i / 48000),
          ]);
          return renderer.render(
            frames: frames,
            inputs: [
              [tone, tone],
            ],
          )[0];
        }

        final before = play(0, 48120);
        graph.setParam(node, AudStereoDelay.width, 0);
        final after = play(48120, 24000);
        for (var side = 0; side < 2; side++) {
          final samples = [...before[side].skip(36000), ...after[side]];
          var largest = 0.0;
          for (var i = 1; i < samples.length; i++) {
            largest = max(largest, (samples[i] - samples[i - 1]).abs());
          }
          // The echoes sum up to at most twice the tone, which moves by at
          // most 0.0066 per frame.
          expect(largest, inExclusiveRange(0, 0.0132));
        }
        expect(after[0].skip(12000), after[1].skip(12000));
      });
    });
  });
}
