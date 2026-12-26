// @license
// Copyright (c) Audanika. All Rights Reserved.
//
// Use of this source code is governed by terms that can be
// found in the LICENSE file in the root of this package.

import 'dart:async';

import 'package:aud_audio/aud_audio.dart';
import 'package:aud_dsp_effects/aud_dsp_effects.dart';
import 'package:file_selector/file_selector.dart';
import 'package:material_ui/material_ui.dart';

import 'eq_curve.dart';
import 'level_meter.dart';
import 'param_slider.dart';
import 'strip_chain.dart';
import 'strip_source.dart';

// #############################################################################
/// The strip of the example: the chord, an audio file or the microphone through
/// utility, equalizer, gate, compressor, saturation and chorus on [engine], with
/// a meter at the output, the curve of the equalizer, the reductions the gate
/// and the compressor report and a control for every parameter.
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
  /// The sources and the strip.
  late final StripChain chain;

  /// What went wrong last, null when nothing did.
  String? error;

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
    final engine = widget.engine;
    if (!engine.graph.isDisposed) {
      chain.dispose();
      if (engine.isInputOpen) unawaited(_closeInput(engine));
    }
    super.dispose();
  }

  // ...........................................................................
  /// Chooses [source], which is silent until the switch is on: the input is
  /// open while the microphone is chosen, and a file is asked for when there is
  /// none.
  Future<void> select(StripSource source) => _try(() async {
    chain.sources.select(source);
    final engine = widget.engine;
    if (source != StripSource.microphone) {
      await engine.closeInput();
    } else if (!engine.isInputOpen) {
      await engine.session.requestPermission();
      if (!mounted) return;
      await engine.openInput();
      // The page may have gone while the input opened.
      if (!mounted) return _closeInput(engine);
    }
    if (!mounted) return;
    if (source == StripSource.file && chain.sources.fileName == null) {
      await _chooseFile();
    }
  });

  /// Loads the audio file at [path].
  Future<void> loadFile(String path) =>
      _try(() => chain.sources.loadFile(path));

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
          const SizedBox(height: 16),
          ..._source(),
          const Divider(),
          Padding(
            padding: const EdgeInsets.only(bottom: 8),
            child: Text(
              'Output, behind the limiter',
              style: Theme.of(context).textTheme.titleMedium,
            ),
          ),
          LevelMeter(
            key: const Key('meter'),
            graph: engine.graph,
            tap: chain.tap,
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

  // The files the sampler reads.
  static const List<XTypeGroup> _audioFiles = [
    XTypeGroup(
      label: 'Audio',
      extensions: ['wav', 'aif', 'aiff', 'flac', 'ogg', 'mp3'],
      mimeTypes: ['audio/*'],
      uniformTypeIdentifiers: ['public.audio'],
    ),
  ];

  // Whether a source is being chosen or a file is loading.
  bool _busy = false;

  // Closes the input behind the page; the app may go with it.
  static Future<void> _closeInput(AudEngine engine) async {
    try {
      await engine.closeInput();
    } on StateError {
      // The engine was disposed meanwhile, and the input with it.
    }
  }

  // Runs [action] and shows what it throws.
  Future<void> _try(Future<void> Function() action) async {
    setState(() {
      _busy = true;
      error = null;
    });
    try {
      await action();
    } on Object catch (e) {
      error = '$e';
    }
    if (mounted) setState(() => _busy = false);
  }

  Future<void> _chooseFile() async {
    final file = await openFile(acceptedTypeGroups: _audioFiles);
    if (file != null) await chain.sources.loadFile(file.path);
  }

  // The choice of the source and the switch that lets it sound.
  List<Widget> _source() {
    final sources = chain.sources;
    final source = sources.source;
    final isReady = switch (source) {
      StripSource.chord => true,
      StripSource.file => sources.fileName != null,
      StripSource.microphone => widget.engine.isInputOpen,
    };
    return [
      SegmentedButton<StripSource>(
        key: const Key('source'),
        segments: [
          for (final source in StripSource.values)
            ButtonSegment(
              value: source,
              label: Text(source.label),
              enabled: source != StripSource.microphone || sources.hasInput,
            ),
        ],
        selected: {source},
        onSelectionChanged: _busy
            ? null
            : (selection) => unawaited(select(selection.single)),
      ),
      if (source == StripSource.file) ...[
        const SizedBox(height: 8),
        OutlinedButton(
          key: const Key('choose-file'),
          onPressed: _busy ? null : () => unawaited(_try(_chooseFile)),
          child: Text(sources.fileName ?? 'Choose a file'),
        ),
      ],
      if (source == StripSource.microphone) ...[
        const SizedBox(height: 8),
        const Text('Use headphones: the output plays what the input hears.'),
      ],
      if (error case final error?)
        Text(
          error,
          key: const Key('error'),
          style: TextStyle(color: Theme.of(context).colorScheme.error),
        ),
      SwitchListTile(
        key: const Key('source-on'),
        contentPadding: EdgeInsets.zero,
        title: Text('${source.label} on'),
        value: sources.isOn,
        onChanged: _busy || !isReady
            ? null
            : (on) => setState(() => sources.setOn(on)),
      ),
    ];
  }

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
