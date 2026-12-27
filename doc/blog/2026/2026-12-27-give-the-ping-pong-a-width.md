<!--
@license
Copyright (c) Audanika. All Rights Reserved.

Use of this source code is governed by terms that can be
found in the LICENSE file in the root of this package.
-->

# Give the ping-pong a width

## Motivation

- The ping-pong of the delays knew two states: off, or echoes that go all the
  way to the left and to the right. Hard sides tire the ear on headphones, and
  next to a wide sound they pull it apart.
- Narrowing the delay behind the node does not help: a stereo width there
  narrows the dry signal too.

## Strategy

- Give the stereo and the tempo delay a parameter `width` from 0 to 1. At 1,
  the default, the echoes go to the sides as before; at 0 they stay in the
  middle.
- Touch the echoes only where they leave the delay lines. What feeds back stays
  as it was, so no echo comes earlier, later or with another level in the sum.
- Change no sound that exists: a node that nobody tells a width renders the
  samples of version 1.1.

## The width

- An echo that sounded on one side only gets a share of the other. In between
  the share follows a straight line, like the width of Freeverb and of the
  utility.
- The sum of both sides is the same at every width, so nothing changes for a
  listener with one loudspeaker. With two, an echo in the middle has 3 dB less
  power than one at the side.
- At exactly 1 the node skips the calculation, so not even a rounding differs.
- Without ping-pong the width does nothing.

## A jump does not click

- The width follows its parameter through two glides in a row, 10 ms each. One
  alone starts with a corner, which a full jump under a loud echo lifts above
  the -80 dBFS this package allows a switch.
- When ping-pong is switched on, it starts at its width without a glide.

## The order of the parameters

- `bypass` is the last parameter of every node, so `width` comes before it, and
  the index of `bypass` moves from 4 to 5 in both delays.
- Documents and the Dart API name parameters by their ids and do not notice. C
  code that uses the constants of the header has to be compiled again.

## Proof

- A test runs the original algorithm next to the node: at full width all
  samples are equal. Before the merge, 384 renders of the version before and
  this one - three sample rates, mono and stereo, with and without ping-pong,
  with ramps, switches and a bypass on the way - were equal byte by byte.
- At 0 both sides are equal to the bit, at 0.5 an echo splits into 0.75 and
  0.25, and the dry signal passes unchanged.
- A jump at twelve places of a sine that reaches the sides upside down leaves no
  bend above -80 dBFS. Without the glides the same test fails.
- Every test runs for both delays, under the sanitizers for addresses, undefined
  behaviour, realtime and threads. No golden changed.
- The ping-pong costs about 0.4 µs more per block of 256 frames.

## Open Points

- Nobody listened to it yet; the numbers come from the offline renderer.
