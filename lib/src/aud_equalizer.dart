// @license
// Copyright (c) Audanika. All Rights Reserved.
//
// Use of this source code is governed by terms that can be
// found in the LICENSE file in the root of this package.

import 'package:aud_audio_core/aud_audio_core.dart';

// #############################################################################
/// What a band of [AudEqualizer] does, in the order of the values of its
/// type parameter.
enum AudEqBandType {
  /// Takes away what lies below the frequency, 12 dB per octave.
  lowCut,

  /// Raises or lowers what lies below the frequency.
  lowShelf,

  /// Raises or lowers what lies around the frequency.
  peak,

  /// Takes the frequency out.
  notch,

  /// Raises or lowers what lies above the frequency.
  highShelf,

  /// Takes away what lies above the frequency, 12 dB per octave.
  highCut,
}

// #############################################################################
/// The setting of one band of [AudEqualizer].
class AudEqBand {
  /// Creates a band that is on.
  const AudEqBand({
    required this.type,
    required this.frequency,
    this.gain = 0,
    this.quality = AudEqualizer.defaultQuality,
    this.isOn = true,
  });

  /// An example band for tests and docs.
  factory AudEqBand.example({
    AudEqBandType? type,
    double? frequency,
    double? gain,
    double? quality,
    bool? isOn,
  }) => AudEqBand(
    type: type ?? AudEqBandType.peak,
    frequency: frequency ?? 1000,
    gain: gain ?? 6,
    quality: quality ?? 1,
    isOn: isOn ?? true,
  );

  // ...........................................................................
  /// What the band does.
  final AudEqBandType type;

  /// The frequency in Hz, 20 to 20000.
  final double frequency;

  /// The gain in dB, -18 to 18; the cuts and the notch ignore it.
  final double gain;

  /// How narrow the band is, 0.1 to 10.
  final double quality;

  /// Whether the band works.
  final bool isOn;

  // ...........................................................................
  @override
  bool operator ==(Object other) =>
      other is AudEqBand &&
      other.type == type &&
      other.frequency == frequency &&
      other.gain == gain &&
      other.quality == quality &&
      other.isOn == isOn;

  @override
  int get hashCode => Object.hash(type, frequency, gain, quality, isOn);

  @override
  String toString() =>
      'AudEqBand(${type.name}, $frequency Hz, $gain dB, quality $quality, '
      '${isOn ? 'on' : 'off'})';
}

// #############################################################################
/// The node `aud.effects.eq`: an equalizer of eight bands in a row. A mono
/// input feeds both sides; the output is stereo.
///
/// The ids of the parameters end with the number of the band, from 0:
/// [on], [type], [frequency], [gain] and [quality] name them. A band that is
/// off costs nothing, and all are off by default. The frequency, the gain and
/// the quality ramp; a switch and a new type fade over 5 ms.
/// `AudEqualizerResponse` calculates the curve of a setting.
///
/// ```dart
/// AudEqualizer.paramsOf([
///   const AudEqBand(type: AudEqBandType.lowCut, frequency: 80),
///   const AudEqBand(type: AudEqBandType.peak, frequency: 2500, gain: 3),
/// ]).forEach((id, value) => graph.setParam(node, id, value));
/// ```
abstract final class AudEqualizer {
  // ...........................................................................
  /// The type id of the node.
  static const String typeId = 'aud.effects.eq';

  /// The version of the node type.
  static const int version = 1;

  /// The number of bands.
  static const int numBands = 8;

  /// The quality of a band without one of its own: a cut or a shelf without
  /// a bump.
  static const double defaultQuality = 0.7071;

  /// The bands by default, all off.
  static const List<AudEqBand> defaultBands = [
    AudEqBand(type: AudEqBandType.lowCut, frequency: 40, isOn: false),
    AudEqBand(type: AudEqBandType.lowShelf, frequency: 120, isOn: false),
    AudEqBand(type: AudEqBandType.peak, frequency: 300, isOn: false),
    AudEqBand(type: AudEqBandType.peak, frequency: 800, isOn: false),
    AudEqBand(type: AudEqBandType.peak, frequency: 2000, isOn: false),
    AudEqBand(type: AudEqBandType.peak, frequency: 5000, isOn: false),
    AudEqBand(type: AudEqBandType.highShelf, frequency: 8000, isOn: false),
    AudEqBand(type: AudEqBandType.highCut, frequency: 18000, isOn: false),
  ];

  // ...........................................................................
  // Parameters

  /// Whether [band] works, 0 or 1; default 0.
  static String on(int band) => _id('on', band);

  /// The type of [band]: the index of an [AudEqBandType].
  static String type(int band) => _id('type', band);

  /// The frequency of [band] in Hz, 20 to 20000.
  static String frequency(int band) => _id('frequency', band);

  /// The gain of [band] in dB, -18 to 18; default 0. The cuts and the notch
  /// ignore it.
  static String gain(int band) => _id('gain', band);

  /// The quality of [band], 0.1 to 10; default [defaultQuality].
  static String quality(int band) => _id('quality', band);

  /// Whether the node hands its input through, 0 or 1; default 0. The switch
  /// fades over 5 ms and keeps the latency; a bypassed node forgets its state.
  static const String bypass = 'bypass';

  /// The parameter ids in the order of their indices.
  static final List<String> params = List.unmodifiable([
    for (final param in paramDescriptors) param.id,
  ]);

  /// The parameters as the node declares them, in the order of their
  /// indices: ranges, defaults and flags.
  static final List<AudParamDescriptor> paramDescriptors = List.unmodifiable([
    for (final (index, band) in defaultBands.indexed) ..._band(index, band),
    const AudParamDescriptor(id: bypass, name: 'Bypass', boolean: true),
  ]);

  /// The values that set the first bands to [bands] and switch the others
  /// off; at most [numBands] bands.
  static Map<String, double> paramsOf(List<AudEqBand> bands) {
    if (bands.length > numBands) {
      throw ArgumentError.value(
        bands.length,
        'bands',
        'the equalizer has $numBands bands',
      );
    }
    return {
      for (final (index, band) in bands.indexed) ...{
        on(index): band.isOn ? 1 : 0,
        type(index): band.type.index.toDouble(),
        frequency(index): band.frequency,
        gain(index): band.gain,
        quality(index): band.quality,
      },
      for (var index = bands.length; index < numBands; index++) on(index): 0,
    };
  }

  // ...........................................................................
  static String _id(String name, int band) =>
      '$name${RangeError.checkValueInInterval(band, 0, numBands - 1, 'band')}';

  static List<AudParamDescriptor> _band(int index, AudEqBand band) => [
    AudParamDescriptor(id: on(index), name: 'On ${index + 1}', boolean: true),
    AudParamDescriptor(
      id: type(index),
      name: 'Type ${index + 1}',
      max: AudEqBandType.values.length - 1,
      defaultValue: band.type.index.toDouble(),
      stepped: true,
      steps: AudEqBandType.values.length,
    ),
    AudParamDescriptor(
      id: frequency(index),
      name: 'Frequency ${index + 1}',
      unit: 'Hz',
      min: 20,
      max: 20000,
      defaultValue: band.frequency,
      ramped: true,
    ),
    AudParamDescriptor(
      id: gain(index),
      name: 'Gain ${index + 1}',
      unit: 'dB',
      min: -18,
      max: 18,
      ramped: true,
    ),
    AudParamDescriptor(
      id: quality(index),
      name: 'Quality ${index + 1}',
      min: 0.1,
      max: 10,
      defaultValue: defaultQuality,
      ramped: true,
    ),
  ];
}
