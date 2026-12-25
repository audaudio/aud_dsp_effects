// @license
// Copyright (c) Audanika. All Rights Reserved.
//
// Use of this source code is governed by terms that can be
// found in the LICENSE file in the root of this package.

import 'package:aud_audio/aud_audio.dart';
import 'package:aud_dsp_effects/aud_dsp_effects.dart';

import 'effects_chain.dart';

// #############################################################################
/// One node of a [StripChain]: its type, its name on the page and its
/// parameters.
typedef StripNode = ({
  String typeId,
  String title,
  List<AudParamDescriptor> params,
});

// #############################################################################
/// The chord of the example through the effects of a channel strip on a
/// graph: utility, equalizer, gate, compressor, saturation and chorus,
/// then the limiter before the output.
class StripChain {
  /// Creates the chord and the strip on [graph], whose packages have to be
  /// registered.
  StripChain({required this.graph}) {
    for (final note in EffectsChain.notes) {
      final oscillator = graph.createNode(AUD_GRAPH_OSCILLATOR_TYPE_ID);
      graph
        ..setParam(
          oscillator,
          AUD_OSCILLATOR_PARAM_WAVEFORM,
          EffectsChain.sawWaveform,
        )
        ..setParam(
          oscillator,
          AUD_OSCILLATOR_PARAM_FREQUENCY,
          EffectsChain.frequency(note),
        )
        ..setParam(oscillator, AUD_OSCILLATOR_PARAM_AMPLITUDE, 0);
      _oscillators.add(oscillator);
    }
    for (final node in nodes) {
      final created = graph.createNode(node.typeId);
      _nodes[node.typeId] = created;
      _values[node.typeId] = {
        for (final param in node.params) param.id: param.defaultValue,
      };
    }
    AudEqualizer.paramsOf(startBands)
        .forEach((id, value) => setParam(AudEqualizer.typeId, id, value));
    setParam(AudCompressor.typeId, AudCompressor.threshold, -24);
    for (final typeId in reporting) {
      setParam(typeId, AudCompressor.interval, 1 / 30);
    }
    _limiter = graph.createNode(AudLimiter.typeId);
    graph.transaction((tx) {
      final strip = [..._nodes.values, _limiter, graph.io];
      for (final oscillator in _oscillators) {
        tx.connect(oscillator, strip.first);
      }
      for (var i = 1; i < strip.length; i++) {
        tx.connect(strip[i - 1], strip[i]);
      }
    });
  }

  // ...........................................................................
  /// The nodes of the strip in the order of the signal.
  static final List<StripNode> nodes = [
    (
      typeId: AudUtility.typeId,
      title: 'Utility',
      params: AudUtility.paramDescriptors,
    ),
    (
      typeId: AudEqualizer.typeId,
      title: 'Equalizer',
      params: AudEqualizer.paramDescriptors,
    ),
    (typeId: AudGate.typeId, title: 'Gate', params: AudGate.paramDescriptors),
    (
      typeId: AudCompressor.typeId,
      title: 'Compressor',
      params: AudCompressor.paramDescriptors,
    ),
    (
      typeId: AudSaturation.typeId,
      title: 'Saturation',
      params: AudSaturation.paramDescriptors,
    ),
    (
      typeId: AudChorus.typeId,
      title: 'Chorus',
      params: AudChorus.paramDescriptors,
    ),
  ];

  /// The bands the equalizer starts with.
  static const List<AudEqBand> startBands = [
    AudEqBand(type: AudEqBandType.lowCut, frequency: 80),
    AudEqBand(type: AudEqBandType.peak, frequency: 450, gain: -9, quality: 1.4),
    AudEqBand(type: AudEqBandType.highShelf, frequency: 5000, gain: 6),
  ];

  /// The types of the nodes that report how far they lower the gain.
  static const List<String> reporting = [AudGate.typeId, AudCompressor.typeId];

  // ...........................................................................
  /// The graph.
  final AudGraph graph;

  /// Whether the chord sounds.
  bool get gate => _gate;

  /// The bands of the equalizer as its parameters stand.
  List<AudEqBand> get bands => [
    for (var band = 0; band < AudEqualizer.numBands; band++)
      AudEqBand(
        type:
            AudEqBandType.values[valueOf(
              AudEqualizer.typeId,
              AudEqualizer.type(band),
            ).round()],
        frequency: valueOf(AudEqualizer.typeId, AudEqualizer.frequency(band)),
        gain: valueOf(AudEqualizer.typeId, AudEqualizer.gain(band)),
        quality: valueOf(AudEqualizer.typeId, AudEqualizer.quality(band)),
        isOn: valueOf(AudEqualizer.typeId, AudEqualizer.on(band)) > 0.5,
      ),
  ];

  /// The value of the parameter [param] of the node type [typeId].
  double valueOf(String typeId, String param) => _values[typeId]![param]!;

  /// The type of the node with the handle [handle], or null.
  String? typeOf(int handle) => _nodes.entries
      .where((entry) => entry.value.handle == handle)
      .firstOrNull
      ?.key;

  /// Opens the chord ([on]) or closes it, ramped.
  void setGate(bool on) {
    _gate = on;
    for (final oscillator in _oscillators) {
      graph.setParam(
        oscillator,
        AUD_OSCILLATOR_PARAM_AMPLITUDE,
        on ? EffectsChain.voiceAmplitude : 0,
        rampFrames: EffectsChain.rampFrames,
      );
    }
  }

  /// Sets a parameter of the node type [typeId]: a ramped one over a short
  /// ramp, a switch at once - the node fades by itself.
  void setParam(String typeId, String param, double value) {
    _values[typeId]![param] = value;
    final ramped = nodes
        .firstWhere((node) => node.typeId == typeId)
        .params
        .any((p) => p.id == param && p.ramped);
    graph.setParam(
      _nodes[typeId]!,
      param,
      value,
      rampFrames: ramped ? EffectsChain.rampFrames : 0,
    );
  }

  /// Removes the nodes of the strip from the graph.
  void dispose() => graph.transaction((tx) {
    for (final node in [..._oscillators, ..._nodes.values, _limiter]) {
      tx.remove(node);
    }
  });

  // ######################
  // Private
  // ######################

  final List<AudNode> _oscillators = [];
  final Map<String, AudNode> _nodes = {};
  final Map<String, Map<String, double>> _values = {};
  late final AudNode _limiter;
  bool _gate = false;
}
