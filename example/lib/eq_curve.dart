// @license
// Copyright (c) Audanika. All Rights Reserved.
//
// Use of this source code is governed by terms that can be
// found in the LICENSE file in the root of this package.

import 'dart:math';
import 'dart:typed_data';

import 'package:aud_dsp_effects/aud_dsp_effects_ffi.dart';
import 'package:material_ui/material_ui.dart';

// #############################################################################
/// The curve of an equalizer with [bands] from 20 Hz to 20 kHz, over ±18 dB,
/// as `AudEqualizerResponse` calculates it: what sounds, at every frame of a
/// drag.
class EqCurve extends StatelessWidget {
  /// Creates the curve of [bands] at [sampleRate].
  const EqCurve({super.key, required this.bands, required this.sampleRate});

  /// The bands.
  final List<AudEqBand> bands;

  /// The sample rate of the engine.
  final double sampleRate;

  /// The number of points of the curve.
  static const int points = 256;

  /// The frequencies of the points, evenly spaced to the ear.
  static final Float32List frequencies = Float32List.fromList([
    for (var i = 0; i < points; i++) 20.0 * pow(1000, i / (points - 1)),
  ]);

  @override
  Widget build(BuildContext context) => SizedBox(
    height: 200,
    child: CustomPaint(
      painter: _CurvePainter(
        AudEqualizerResponse.decibels(
          bands,
          frequencies: frequencies,
          sampleRate: sampleRate,
        ),
        Theme.of(context),
      ),
    ),
  );
}

// #############################################################################
class _CurvePainter extends CustomPainter {
  _CurvePainter(this.decibels, this.theme);

  final Float32List decibels;
  final ThemeData theme;

  static const double _range = 18;

  @override
  void paint(Canvas canvas, Size size) {
    double x(double hz) => size.width * log(hz / 20) / log(1000);
    double y(double db) => size.height * (0.5 - db / (2 * _range));
    final grid = Paint()..color = theme.colorScheme.outlineVariant;
    for (final (hz, name) in [
      (100.0, '100'),
      (1000.0, '1k'),
      (10000.0, '10k'),
    ]) {
      canvas.drawLine(Offset(x(hz), 0), Offset(x(hz), size.height), grid);
      _label(canvas, name, Offset(x(hz) + 4, size.height - 16));
    }
    for (var db = -12.0; db <= 12; db += 6) {
      canvas.drawLine(Offset(0, y(db)), Offset(size.width, y(db)), grid);
      _label(canvas, '${db.round()} dB', Offset(4, y(db) + 1));
    }
    final path = Path();
    for (var i = 0; i < decibels.length; i++) {
      final at = Offset(
        size.width * i / (decibels.length - 1),
        y(decibels[i].clamp(-2 * _range, 2 * _range)),
      );
      i == 0 ? path.moveTo(at.dx, at.dy) : path.lineTo(at.dx, at.dy);
    }
    canvas
      ..clipRect(Offset.zero & size)
      ..drawPath(
        path,
        Paint()
          ..color = theme.colorScheme.primary
          ..style = PaintingStyle.stroke
          ..strokeWidth = 2.5,
      );
  }

  void _label(Canvas canvas, String text, Offset at) => (TextPainter(
    text: TextSpan(text: text, style: theme.textTheme.labelSmall),
    textDirection: TextDirection.ltr,
  )..layout()).paint(canvas, at);

  @override
  bool shouldRepaint(_CurvePainter old) =>
      old.decibels != decibels || old.theme != theme;
}
