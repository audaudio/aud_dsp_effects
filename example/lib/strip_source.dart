// @license
// Copyright (c) Audanika. All Rights Reserved.
//
// Use of this source code is governed by terms that can be
// found in the LICENSE file in the root of this package.

import 'dart:io';

import 'package:aud_audio/aud_audio.dart';
import 'package:aud_dsp_sampler/aud_dsp_sampler.dart';
import 'package:aud_midi_standard/aud_midi_standard.dart';

import 'effects_chain.dart';

// #############################################################################
/// What plays through the strip.
enum StripSource {
  /// The chord of eight saws.
  chord('Chord'),

  /// An audio file, over and over.
  file('Audio file'),

  /// The input of the engine.
  microphone('Microphone');

  /// Creates a source.
  const StripSource(this.label);

  /// The name on the page.
  final String label;
}

// #############################################################################
/// The sources of the strip on a graph, one of which sounds at a time: they
/// meet in [output], where the one that is chosen is opened.
class StripSources {
  /// Creates the sources on [graph], whose packages have to be registered. The
  /// microphone needs a graph with an input.
  StripSources(this.graph) {
    output = graph.createNode(AUD_GRAPH_MIXER_TYPE_ID);
    _player = graph.createNode(AudSfzSampler.typeId);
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
        ..setParam(
          oscillator,
          AUD_OSCILLATOR_PARAM_AMPLITUDE,
          EffectsChain.voiceAmplitude,
        );
      _oscillators.add(oscillator);
    }
    _open(null);
    graph.transaction((tx) {
      for (final oscillator in _oscillators) {
        tx.connect(oscillator, output, toBus: StripSource.chord.index);
      }
      tx.connect(_player, output, toBus: StripSource.file.index);
      if (hasInput) {
        tx.connect(graph.io, output, toBus: StripSource.microphone.index);
      }
    });
  }

  /// Removes the nodes of the sources from the graph.
  void dispose() {
    graph.transaction((tx) {
      for (final node in [..._oscillators, _player, output]) {
        tx.remove(node);
      }
    });
    _folder?.deleteSync(recursive: true);
  }

  // ...........................................................................
  /// The graph.
  final AudGraph graph;

  /// The node the sources meet in.
  late final AudNode output;

  /// Whether the graph has an input for the microphone.
  bool get hasInput => graph.io.outputChannels.isNotEmpty;

  /// The name of the file that is loaded, null without one.
  String? get fileName => _fileName;

  /// The source that is chosen.
  StripSource get source => _source;

  /// Whether the source sounds.
  bool get isOn => _isOn;

  // ...........................................................................
  /// Chooses [source]. It is silent until [setOn].
  void select(StripSource source) {
    setOn(false);
    _source = source;
  }

  /// Lets the source sound ([on]) or fades it out. A file begins at its start.
  void setOn(bool on) {
    if (on == _isOn) return;
    _isOn = on;
    if (_source == StripSource.file) _play(on);
    _open(on ? _source : null);
  }

  /// Loads the audio file at [path] - WAV, AIFF, FLAC, OGG or MP3 -, which
  /// sounds with the next [setOn]. Throws a [StateError] for a file the
  /// sampler cannot read.
  Future<void> loadFile(String path) async {
    if (_source == StripSource.file) setOn(false);
    // The name of a file may hold what means something in an SFZ text.
    final folder = _folder ??= Directory.systemTemp.createTempSync('strip_');
    final name = path.split(Platform.pathSeparator).last;
    final dot = name.lastIndexOf('.');
    final copy = 'file${_loads += 1}${dot < 0 ? '' : name.substring(dot)}';
    await File(path).copy('${folder.path}/$copy');
    graph.setString(
      _player,
      AudSfzSampler.sfzVirtualPath,
      '${folder.path}/file.sfz',
    );
    final load = await graph.loadEnded(
      graph.setString(
        _player,
        AudSfzSampler.sfzText,
        '<region> sample=$copy key=$_key pitch_keycenter=$_key '
        'loop_mode=loop_continuous amp_veltrack=0 ampeg_release=0.05 '
        'volume=$_ownLevel\n',
      ),
    );
    if (!load.succeeded || load.message.isNotEmpty) {
      _fileName = null;
      throw StateError('$name: ${load.resultName} ${load.message}');
    }
    _fileName = name;
  }

  // ######################
  // Private
  // ######################

  // The key that plays the file at its own speed.
  static const int _key = 60;

  // The gain in dB that gives the file its own level back: the sampler plays a
  // region this much below its sample, and the thresholds of the gate and the
  // compressor are levels.
  static const double _ownLevel = 11.5;

  final List<AudNode> _oscillators = [];
  late final AudNode _player;
  Directory? _folder;
  int _loads = 0;
  String? _fileName;
  StripSource _source = StripSource.chord;
  bool _isOn = false;

  // Opens the way of [source] and closes the others.
  void _open(StripSource? source) {
    for (final other in StripSource.values) {
      graph.setParam(
        output,
        'gain${other.index}',
        other == source ? 1 : 0,
        rampFrames: EffectsChain.rampFrames,
      );
    }
  }

  void _play(bool on) {
    final message = on
        ? const MidiNoteOn(channel: 0, note: _key, velocity: 127)
        : const MidiNoteOff(channel: 0, note: _key);
    for (final event in AudUmpEvent.fromMessage(message)) {
      graph.sendEvent(_player, event);
    }
  }
}
