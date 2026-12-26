// @license
// Copyright (c) Audanika. All Rights Reserved.
//
// Use of this source code is governed by terms that can be
// found in the LICENSE file in the root of this package.

import 'package:aud_audio/aud_audio_ffi.dart';
import 'package:aud_dsp_effects/aud_dsp_effects_ffi.dart';
import 'package:aud_dsp_sampler/aud_dsp_sampler_ffi.dart';
import 'package:material_ui/material_ui.dart';

import 'effects_page.dart';
import 'strip_page.dart';

void main() => runApp(const EffectsApp());

// #############################################################################
/// The example of `aud_dsp_effects` on the engine of `aud_audio`: a chord
/// through the stereo delay, a reverb and the limiter, with the numbers of
/// the engine, and on a second page the chord, an audio file or the microphone
/// through the effects of a channel strip.
class EffectsApp extends StatefulWidget {
  /// Creates the app; [config] replaces the engine's configuration and
  /// [effects] false starts the chord without the effects (tests).
  const EffectsApp({
    super.key,
    this.config = const AudEngineConfig(inputChannels: 1, measurement: true),
    this.effects = true,
    this.strip = false,
  });

  /// The configuration of the engine.
  final AudEngineConfig config;

  /// Whether the chord starts with the effects.
  final bool effects;

  /// Whether the app starts on the page of the strip.
  final bool strip;

  @override
  State<EffectsApp> createState() => EffectsAppState();
}

// #############################################################################
/// The state of [EffectsApp]: the engine with the effects registered, and the
/// sampler that plays the audio file.
class EffectsAppState extends State<EffectsApp> {
  /// The engine.
  late final AudEngine engine = AudEngine(
    config: widget.config,
    packages: [
      AudNativeNodePackage(AudDspEffects.name, AudDspEffects.register),
      AudNativeNodePackage(AudDspSampler.name, AudDspSampler.register),
    ],
  );

  late bool _strip = widget.strip;

  @override
  void dispose() {
    engine.dispose();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) => MaterialApp(
    title: 'aud_dsp_effects',
    theme: ThemeData(colorSchemeSeed: Colors.teal, useMaterial3: true),
    home: Scaffold(
      appBar: AppBar(title: const Text('aud_dsp_effects')),
      body: _strip
          ? StripPage(engine: engine)
          : EffectsPage(engine: engine, effects: widget.effects),
      bottomNavigationBar: NavigationBar(
        selectedIndex: _strip ? 1 : 0,
        onDestinationSelected: (index) => setState(() => _strip = index == 1),
        destinations: const [
          NavigationDestination(
            icon: Icon(Icons.speaker_outlined),
            label: 'Master',
          ),
          NavigationDestination(icon: Icon(Icons.tune), label: 'Strip'),
        ],
      ),
    ),
  );
}
