<!--
@license
Copyright (c) Audanika. All Rights Reserved.

Use of this source code is governed by terms that can be
found in the LICENSE file in the root of this package.
-->

# Keep what is no number out of the reverbs and delays

## Motivation

- An effect gets its input from outside. One broken sample - no number (NaN)
  or infinite - must not cost more than that one sample.
- Four nodes broke this rule since version 1.0.0: Freeverb, the plate, the
  stereo delay and the tempo delay. They feed their output back into their
  input, and a NaN stays a NaN whatever it is multiplied with or added to.
- After a single such sample the reverbs rendered NaN on every frame, the
  delays with every echo. Only a reset or a new prepare ended it.

## Strategy

- Stop the sample at the input, before it reaches a buffer. Behind the input
  every filter and every delay line would need a check of its own.
- Do it as the chorus and the saturation do already, so that the nodes with a
  memory treat such a sample alike.
- Find the nodes with a test over all node types, not one per node, so that
  a new node is covered as soon as it is in the list.

## The nodes

- Each side of the input is checked on its own: a sample that is not finite
  counts as 0, the other side stays as it is.
- The dry signal takes the same value, so the output of these nodes stays
  finite in that frame too.
- The two delays share one class, so three places cover four nodes.
- A finite sample passes unchanged; the sound of the nodes is the same.

## The test

- It renders a chord with a NaN on one side and an infinite sample on the
  other, then two seconds of a clean chord.
- Everything after the broken part must be finite, and audible from the
  beginning to the end on both sides.
- A second run swaps the sides, so that neither value hides behind the other.

## Proof

- Before the change the test failed for exactly the four nodes and passed for
  the other eight; now it passes for all twelve.
- The native tests pass under the address, undefined behaviour, realtime and
  thread sanitizers.
- No golden changed.

## Open Points

- The tremolo keeps nothing, so it needs no check: it hands such a sample
  through in its frame, as every bypassed node does.
