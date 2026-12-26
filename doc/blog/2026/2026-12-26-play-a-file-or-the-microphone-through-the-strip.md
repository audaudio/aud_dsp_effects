<!--
@license
Copyright (c) Audanika. All Rights Reserved.

Use of this source code is governed by terms that can be
found in the LICENSE file in the root of this package.
-->

# Play a file or the microphone through the strip

## Motivation

- The effects of a channel strip are made for voices and instruments. The
  example played a chord of eight saws through them, which tells little about a
  gate or a compressor.
- Whether a strip sounds right is for a person to hear, with material they know,
  and a level is easier to judge with a meter next to it.

## Strategy

- Give the Strip page three sources - the chord, an audio file, the microphone -
  and let one sound at a time.
- Keep a new source silent until it is switched on: a microphone next to a
  loudspeaker howls.
- Put a meter behind the limiter, where the signal leaves the strip.

## The sources

- They meet in a mixer whose inputs open and close over a short ramp, so the
  strip behind it stays as it is when the source changes.
- The sampler plays the file, over and over: the engine has no player for files
  yet. It reads WAV, AIFF, FLAC, OGG and MP3.
- The sampler plays a region 11.5 dB below its sample. The example takes that
  back, since the thresholds of the gate and the compressor are levels.
- A file is copied under a plain name first. A name may hold what means
  something in an SFZ text, such as `volume=-60`.
- The input is open only while the microphone is chosen, and closes with the
  page. The page asks for headphones.

## The meter

- A tap behind the limiter reads the average, the peak, the held peak and the
  clipped samples of each channel.
- A button clears the held peak and the count.

## Dependency updates

- `aud_audio` 1.2.0 opens an input next to the running output.
- `aud_audio_graph` 1.2.0 brings the tap for the meter.
- `aud_dsp_sampler` 1.1.0 is new in the example and plays the file;
  `file_selector` asks for it.

## Proof

- `strip_test.dart` runs on the null device, silent: the chord moves the meter,
  a sine from a file arrives at its own level within 0.01, a file that is no
  audio is refused with its name, and the input closes with every way out of the
  page.
- It passes on a Mac and on the iPad simulator.

## Open Points

- No real microphone was tried yet.
- Nothing suppresses feedback; without headphones the microphone hears the
  loudspeaker.
