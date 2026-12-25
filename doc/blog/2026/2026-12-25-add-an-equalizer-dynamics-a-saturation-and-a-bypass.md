<!--
@license
Copyright (c) Audanika. All Rights Reserved.

Use of this source code is governed by terms that can be
found in the LICENSE file in the root of this package.
-->

# Add an equalizer, dynamics, a saturation and a bypass

## Motivation

- The package had the effects of a master chain, but not those of a channel:
  no equalizer, no gate, no compressor, no way to turn a phase.
- No effect could be switched off. Taking a node out of the graph changes the
  latency of the output, and the cut can click.
- An app that draws the curve of an equalizer had to compute it a second time,
  with the risk that the picture and the sound differ.

## Strategy

- Put the bypass into the class every node builds on, so all have the same.
- Write the new nodes from published papers and formulas, with no code of
  others, and check them against those formulas in the tests.
- Let the library itself answer what an app wants to show: the curve and the
  reduction of the gain.

## The bypass

- `bypass` is the last parameter of every node. It hands the input through,
  later by the latency of the node.
- The switch fades over 5 ms along a raised cosine. A bypassed node forgets its
  state and costs less than a tenth of a working one.
- A node with a latency first fills its delay unheard when it returns, then it
  fades in.

## The nodes of a channel strip

- `aud.effects.utility`: gain, polarity of each side, stereo width, low cut and
  high cut with 12 or 24 dB per octave.
- `aud.effects.eq`: eight bands, each a low cut, low shelf, peak, notch, high
  shelf or high cut. A band that is off costs nothing.
- `aud.effects.gate`: opens at the threshold, closes 4 dB below it after a hold.
- `aud.effects.compressor`: soft knee, both sides linked, no latency.
- `aud.effects.saturation`: the hyperbolic tangent at four times the sample
  rate, with a latency of 30 frames, which it reports.

## What an app can show

- `AudEqualizerResponse.decibels` calculates the curve of a setting without a
  graph. It uses the calculation of the node, and a test holds both together.
- The gate and the compressor send `/reduction` when `interval` is above 0;
  `AudGainReduction` reads it.

## Proof

- Every filter type lies within 0.1 dB of the published formulas at 44.1, 48
  and 96 kHz, and within 0.01 dB of the curve the package hands out.
- The static curve of the compressor is within 0.01 dB, its times within 5 %.
- A sine of 5 kHz at the highest drive keeps the false tones of the saturation
  more than 60 dB below it.
- The goldens that were there did not change.
- A strip of utility, equalizer, gate and compressor takes about 0.5 % of a
  block of 256 frames on an Apple M5.

## Open Points

- A graph document with one of the new parameters does not load with an older
  version of the package.
- The defaults follow common practice; how they sound is still to be judged by
  ear.
- The render time on an Android tablet is not measured yet.
