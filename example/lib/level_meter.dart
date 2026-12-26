// @license
// Copyright (c) Audanika. All Rights Reserved.
//
// Use of this source code is governed by terms that can be
// found in the LICENSE file in the root of this package.

import 'dart:async';
import 'dart:math';

import 'package:aud_audio/aud_audio.dart';
import 'package:material_ui/material_ui.dart';

// #############################################################################
/// The levels of [tap] in [graph], a bar per channel from -60 to 0 dBFS: the
/// average filled, the peak lighter behind it, and a line at the held peak,
/// which stays and then falls as the tap lets it. The only reader of the tap.
class LevelMeter extends StatefulWidget {
  /// Creates the meter.
  const LevelMeter({super.key, required this.graph, required this.tap});

  /// The graph of the tap.
  final AudGraph graph;

  /// The tap, a node of the type [AudTap.typeId].
  final AudNode tap;

  /// The lowest level the meter shows in dBFS.
  static const double floor = -60;

  /// The linear [level] in dBFS, not below [floor].
  static double decibels(double level) =>
      level > 0 ? max(floor, 20 * log(level) / ln10) : floor;

  @override
  State<LevelMeter> createState() => LevelMeterState();
}

// #############################################################################
/// The state of [LevelMeter]; public for tests.
class LevelMeterState extends State<LevelMeter> {
  /// The levels read last, one entry per channel.
  List<AudTapLevels> levels = const [];

  @override
  void initState() {
    super.initState();
    _refresh = Timer.periodic(_interval, (_) => _read());
  }

  @override
  void dispose() {
    _refresh.cancel();
    super.dispose();
  }

  /// Drops the held peaks and the count of the clipped samples.
  void clear() => widget.graph.sendMessage(widget.tap, AudTap.clear);

  @override
  Widget build(BuildContext context) => Column(
    crossAxisAlignment: CrossAxisAlignment.stretch,
    children: [
      for (final level in levels) ...[
        Text(
          '${_names[level.channel]}: held ${_text(level.held)}, '
          'average ${_text(level.rms)} dBFS, ${level.clipped} clipped',
        ),
        const SizedBox(height: 4),
        SizedBox(
          height: 20,
          child: CustomPaint(
            painter: _MeterPainter(level, Theme.of(context).colorScheme),
          ),
        ),
        const SizedBox(height: 8),
      ],
      OutlinedButton(
        key: const Key('meter-clear'),
        onPressed: clear,
        child: const Text('Clear the meter'),
      ),
    ],
  );

  // ######################
  // Private
  // ######################

  // The bars move with every other frame of the display.
  static const Duration _interval = Duration(milliseconds: 33);

  static const List<String> _names = ['Left', 'Right'];

  late final Timer _refresh;

  static String _text(double level) {
    final decibels = LevelMeter.decibels(level);
    return decibels > LevelMeter.floor ? decibels.toStringAsFixed(1) : '-∞';
  }

  void _read() {
    if (widget.graph.isDisposed) return;
    final read = widget.graph.tapLevels(widget.tap);
    setState(() => levels = read);
  }
}

// #############################################################################
class _MeterPainter extends CustomPainter {
  const _MeterPainter(this.level, this.colors);

  final AudTapLevels level;
  final ColorScheme colors;

  @override
  void paint(Canvas canvas, Size size) {
    double x(double decibels) => size.width * (1 - decibels / LevelMeter.floor);
    void bar(double to, Color color) => canvas.drawRect(
      Rect.fromLTRB(0, 0, to, size.height),
      Paint()..color = color,
    );
    bar(size.width, colors.surfaceContainerHighest);
    bar(x(LevelMeter.decibels(min(level.peak, 1))), colors.primaryContainer);
    bar(x(LevelMeter.decibels(min(level.rms, 1))), colors.primary);
    final grid = Paint()..color = colors.outline;
    for (var decibels = LevelMeter.floor + 10; decibels < 0; decibels += 10) {
      canvas.drawLine(
        Offset(x(decibels), size.height * 0.7),
        Offset(x(decibels), size.height),
        grid,
      );
    }
    final held = LevelMeter.decibels(min(level.held, 1));
    if (held <= LevelMeter.floor) return;
    canvas.drawRect(
      Rect.fromLTWH(min(x(held), size.width - 3), 0, 3, size.height),
      Paint()..color = level.isClipped ? colors.error : colors.onSurface,
    );
  }

  @override
  bool shouldRepaint(_MeterPainter old) =>
      old.level != level || old.colors != colors;
}
