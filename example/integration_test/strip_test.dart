// @license
// Copyright (c) Audanika. All Rights Reserved.
//
// Use of this source code is governed by terms that can be
// found in the LICENSE file in the root of this package.

// The sources and the meter of the strip on the null device, which plays
// nothing and whose output is its input:
//
//   flutter test integration_test/strip_test.dart -d <device>

import 'dart:io';
import 'dart:math';
import 'dart:typed_data';

import 'package:aud_audio/aud_audio_ffi.dart';
import 'package:aud_dsp_effects/aud_dsp_effects.dart';
import 'package:aud_dsp_effects_example/level_meter.dart';
import 'package:aud_dsp_effects_example/main.dart';
import 'package:aud_dsp_effects_example/strip_page.dart';
import 'package:aud_dsp_effects_example/strip_source.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:integration_test/integration_test.dart';
import 'package:material_ui/material_ui.dart';

void main() {
  IntegrationTestWidgetsFlutterBinding.ensureInitialized();

  const amplitude = 0.25;

  testWidgets('plays the chord, a file and the input into the meter', (
    tester,
  ) async {
    await tester.pumpWidget(
      const EffectsApp(
        config: AudEngineConfig(
          backend: AudIoBackend.nullDevice,
          inputChannels: 1,
        ),
        strip: true,
      ),
    );
    final page = tester.state<StripPageState>(find.byType(StripPage));
    final meter = tester.state<LevelMeterState>(find.byType(LevelMeter));
    final engine = page.widget.engine;
    final sources = page.chain.sources;

    // Lets the engine and the page run for [duration].
    Future<void> run([
      Duration duration = const Duration(milliseconds: 600),
    ]) async {
      await tester.runAsync(() => Future<void>.delayed(duration));
      await tester.pump(const Duration(milliseconds: 40));
      await tester.pump(const Duration(milliseconds: 40));
    }

    Future<void> tap(Finder finder) async {
      await tester.ensureVisible(finder);
      await tester.pump();
      await tester.tap(finder);
      await run();
    }

    // The effects leave what is measured alone.
    for (final typeId in [
      AudEqualizer.typeId,
      AudGate.typeId,
      AudCompressor.typeId,
      AudSaturation.typeId,
      AudChorus.typeId,
    ]) {
      page.chain.setParam(typeId, 'bypass', 1);
    }
    final toggle = find.byKey(const Key('source-on'));

    await tap(find.byKey(const Key('toggle')));
    expect(engine.state, AudEngineState.running);
    expect(meter.levels, hasLength(2));
    expect(meter.levels.first.rms, lessThan(1e-4));

    // The chord moves the meter, and the held peak outlasts it.
    await tap(toggle);
    expect(sources.isOn, isTrue);
    expect(meter.levels.first.rms, greaterThan(0.05));
    final held = meter.levels.first.held;
    expect(held, greaterThan(meter.levels.first.rms));
    await tap(toggle);
    expect(meter.levels.first.rms, lessThan(held / 2));
    // It may have risen until the chord went.
    expect(meter.levels.first.held, greaterThanOrEqualTo(held));
    await tap(find.byKey(const Key('meter-clear')));
    expect(meter.levels.first.held, lessThan(held / 2));

    // A file of half a second plays over and over. Its name would end the
    // sample of an SFZ text.
    final folder = Directory.systemTemp.createTempSync('strip_test_');
    addTearDown(() => folder.deleteSync(recursive: true));
    final file = '${folder.path}/a loop=\$1 volume=-60.wav';
    final sine = Float32List.fromList([
      for (var i = 0; i < 24000; i++) amplitude * sin(2 * pi * 500 * i / 48000),
    ]);
    AudWavFile.write(
      file,
      AudWavData(channels: [sine, sine], sampleRate: 48000),
    );
    sources.select(StripSource.file);
    await tester.runAsync(() => page.loadFile(file));
    await tester.pump();
    expect(page.error, isNull);
    expect(sources.isOn, isFalse);
    expect(find.text('a loop=\$1 volume=-60.wav'), findsOneWidget);
    await tap(toggle);
    await run(const Duration(milliseconds: 1200));
    expect(meter.levels.first.rms, closeTo(amplitude / sqrt2, 0.01));
    expect(meter.levels.last.rms, closeTo(amplitude / sqrt2, 0.01));

    // What is no audio file is refused with its name.
    final text = File('${folder.path}/notes.wav')..writeAsStringSync('notes');
    await tester.runAsync(() => page.loadFile(text.path));
    await tester.pump();
    expect(page.error, contains('notes.wav'));
    expect(sources.fileName, isNull);

    // The microphone opens the input, and the file is silent.
    await tap(find.text('Microphone'));
    expect(page.error, isNull);
    expect(engine.isInputOpen, isTrue);
    expect(sources.isOn, isFalse);
    expect(find.textContaining('headphones'), findsOneWidget);
    // The null device hears its own output: a tone beside the strip returns
    // through it. The gate of the source stays closed until it is on.
    final graph = engine.graph;
    final tone = graph.createNode('aud.graph.oscillator');
    graph
      ..setParam(tone, 'amplitude', 0.01)
      ..transaction((tx) => tx.connect(tone, graph.io));
    await tap(find.byKey(const Key('meter-clear')));
    expect(meter.levels.first.rms, lessThan(1e-4));
    page.chain.setParam(AudUtility.typeId, AudUtility.gain, -12);
    await tap(toggle);
    expect(meter.levels.first.rms, greaterThan(1e-3));
    await tap(toggle);
    graph.transaction((tx) => tx.remove(tone));

    // Back to the chord the input closes.
    await tap(find.text('Chord'));
    expect(engine.isInputOpen, isFalse);
    expect(engine.counters.renderErrors, 0);

    // On the other page the input is closed too, and the app may end while it
    // is open.
    await tap(find.text('Microphone'));
    expect(engine.isInputOpen, isTrue);
    await tap(find.text('Master'));
    expect(engine.isInputOpen, isFalse);
    await tap(find.text('Strip'));
    // So is one that was still opening when the page went.
    await tester.tap(find.text('Microphone'));
    expect(engine.isInputOpen, isFalse);
    await tester.tap(find.text('Master'));
    await run(const Duration(seconds: 2));
    expect(find.byType(StripPage), findsNothing);
    expect(engine.isInputOpen, isFalse);
    await tap(find.text('Strip'));
    await tap(find.text('Microphone'));
    expect(engine.isInputOpen, isTrue);
    await tester.pumpWidget(const SizedBox());
    await run();
    expect(engine.state, AudEngineState.disposed);
  });
}
