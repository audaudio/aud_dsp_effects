// @license
// Copyright (c) Audanika. All Rights Reserved.
//
// Use of this source code is governed by terms that can be
// found in the LICENSE file in the root of this package.

import 'dart:async';

import 'package:aud_audio/aud_audio.dart';
import 'package:aud_dsp_effects/aud_dsp_effects.dart';
import 'package:material_ui/material_ui.dart';

import 'eq_curve.dart';
import 'param_slider.dart';
import 'strip_chain.dart';

// #############################################################################
/// The strip of the example: the chord through utility, equalizer, gate,
/// compressor, saturation and chorus on [engine], with the curve of the equalizer,
/// the reductions the gate and the compressor report and a control for every
/// parameter.
class StripPage extends StatefulWidget {
  /// Creates the page on [engine], which registers `aud_dsp_effects`.
  const StripPage({super.key, required this.engine});

  /// The engine.
  final AudEngine engine;

  @override
  State<StripPage> createState() => StripPageState();
}

// #############################################################################
/// The state of [StripPage]; public for tests.
class StripPageState extends State<StripPage> {
  /// The chord and the strip.
  late final StripChain chain;

  /// The band whose controls the page shows.
  int band = 1;

  /// The reductions the nodes reported last in dB, by node type.
  final Map<String, double> reductions = {};

  @override
  void initState() {
    super.initState();
    final engine = widget.engine;
    // The packages register when the engine prepares for the first time.
    if (engine.registrations.isEmpty) engine.prepare();
    chain = StripChain(graph: engine.graph);
    _messages = engine.graph.messages.listen((event) {
      final reduction = AudGainReduction.of(event.message);
      final typeId = chain.typeOf(event.node);
      if (reduction == null || typeId == null) return;
      setState(() => reductions[typeId] = reduction);
    });
    _states = engine.states.listen((_) => setState(() {}));
  }

  @override
  void dispose() {
    unawaited(_messages.cancel());
    unawaited(_states.cancel());
    if (!widget.engine.graph.isDisposed) chain.dispose();
    super.dispose();
  }

  // ...........................................................................
  @override
  Widget build(BuildContext context) {
    final engine = widget.engine;
    final isRunning =
        engine.state == AudEngineState.running ||
        engine.state == AudEngineState.suspended;
    // A column, not a lazy list: every control exists, also off screen.
    return SingleChildScrollView(
      padding: const EdgeInsets.all(16),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: [
          FilledButton(
            key: const Key('toggle'),
            onPressed: isRunning ? engine.stop : engine.start,
            child: Text(isRunning ? 'Stop' : 'Start'),
          ),
          SwitchListTile(
            key: const Key('chord'),
            contentPadding: EdgeInsets.zero,
            title: const Text('Chord'),
            value: chain.gate,
            onChanged: (on) => setState(() => chain.setGate(on)),
          ),
          for (final node in StripChain.nodes) ...[
            const Divider(),
            Padding(
              padding: const EdgeInsets.only(bottom: 8),
              child: Text(
                '${node.title} (${node.typeId})',
                style: Theme.of(context).textTheme.titleMedium,
              ),
            ),
            if (StripChain.reporting.contains(node.typeId))
              ..._reduction(node.typeId),
            if (node.typeId == AudEqualizer.typeId)
              ..._equalizer()
            else
              ..._controls(node.typeId, node.params),
          ],
        ],
      ),
    );
  }

  // ######################
  // Private
  // ######################

  late final StreamSubscription<AudNodeMessage> _messages;
  late final StreamSubscription<AudEngineState> _states;

  // The largest reduction the bar shows in dB.
  static const double _maxReduction = 24;

  List<Widget> _equalizer() => [
    EqCurve(
      key: const Key('curve'),
      bands: chain.bands,
      sampleRate: widget.engine.format.sampleRate > 0
          ? widget.engine.format.sampleRate
          : 48000,
    ),
    const SizedBox(height: 8),
    Wrap(
      spacing: 8,
      children: [
        for (final (index, setting) in chain.bands.indexed)
          ChoiceChip(
            key: Key('band$index'),
            label: Text('${index + 1}${setting.isOn ? ' on' : ''}'),
            selected: index == band,
            onSelected: (_) => setState(() => band = index),
          ),
      ],
    ),
    const SizedBox(height: 8),
    Text('Type ${chain.bands[band].type.name}'),
    ..._controls(AudEqualizer.typeId, [
      for (final param in AudEqualizer.paramDescriptors)
        if (param.id == AudEqualizer.bypass ||
            [
              AudEqualizer.on(band),
              AudEqualizer.type(band),
              AudEqualizer.frequency(band),
              AudEqualizer.gain(band),
              AudEqualizer.quality(band),
            ].contains(param.id))
          param,
    ]),
  ];

  List<Widget> _reduction(String typeId) {
    final reduction = reductions[typeId] ?? 0;
    return [
      Text('Reduction ${reduction.toStringAsFixed(1)} dB'),
      const SizedBox(height: 4),
      LinearProgressIndicator(
        key: Key('$typeId/reduction'),
        value: (reduction / _maxReduction).clamp(0, 1),
      ),
      const SizedBox(height: 8),
    ];
  }

  List<Widget> _controls(String typeId, List<AudParamDescriptor> params) => [
    for (final param in params)
      if (param.id != AudCompressor.interval)
        ParamSlider(
          key: Key('$typeId/${param.id}'),
          param: param,
          value: chain.valueOf(typeId, param.id),
          onChanged: (value) =>
              setState(() => chain.setParam(typeId, param.id, value)),
        ),
  ];
}
