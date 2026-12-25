<!--
@license
Copyright (c) Audanika. All Rights Reserved.

Use of this source code is governed by terms that can be
found in the LICENSE file in the root of this package.
-->

# Equalizer, Dynamik, Sättigung, Chorus und Bypass ergänzen

## Motivation

- Das Paket hatte die Effekte einer Master-Kette, aber nicht die eines Kanals:
  keinen Equalizer, kein Gate, keinen Kompressor, keinen Phasendreher.
- Kein Effekt ließ sich abschalten. Nimmt man einen Node aus dem Graphen,
  ändert sich die Latenz des Ausgangs, und der Schnitt kann knacken.
- Eine App, die die Kurve eines Equalizers zeichnet, musste sie ein zweites Mal
  rechnen; Bild und Klang konnten auseinanderlaufen.

## Strategie

- Den Bypass in die Klasse legen, auf der jeder Node aufbaut, damit alle
  denselben haben.
- Die Nodes eines Kanalzugs nach veröffentlichten Arbeiten und Formeln schreiben,
  ohne fremden Code, und sie in den Tests gegen diese Formeln prüfen.
- Den Chorus aus DunneAudioKit übernehmen, dessen Delay das Paket schon enthält.
- Die Bibliothek selbst beantworten lassen, was eine App zeigen will: die Kurve
  und die Absenkung.

## Der Bypass

- `bypass` ist der letzte Parameter jedes Nodes. Er reicht den Eingang durch, um
  die Latenz des Nodes verzögert.
- Der Schalter blendet über 5 ms entlang eines angehobenen Kosinus. Ein
  umgangener Node vergisst seinen Zustand und kostet weniger als ein Zehntel
  eines arbeitenden.
- Ein Node mit Latenz füllt bei der Rückkehr erst unhörbar seine Verzögerung,
  dann blendet er ein.

## Die Nodes eines Kanalzugs

- `aud.effects.utility`: Pegel, Polarität je Seite, Stereobreite, Low Cut und
  High Cut mit 12 oder 24 dB je Oktave.
- `aud.effects.eq`: acht Bänder, jedes ein Low Cut, Low Shelf, Peak, Notch, High
  Shelf oder High Cut. Ein ausgeschaltetes Band kostet nichts.
- `aud.effects.gate`: öffnet an der Schwelle, schließt nach einer Haltezeit 4 dB
  darunter.
- `aud.effects.compressor`: weiches Knie, beide Seiten gekoppelt, keine Latenz.
- `aud.effects.saturation`: der Tangens hyperbolicus bei vierfacher Abtastrate,
  mit einer Latenz von 30 Frames, die der Node meldet.

## Der Chorus

- `aud.effects.chorus`: eine Verzögerung je Seite, die um 14 ms schwingt, die
  Seiten eine Viertelperiode versetzt; ein Mono-Eingang wird dadurch breit.
- Es ist das modulierte Delay von DunneAudioKit unter der MIT-Lizenz, mit seinen
  Bereichen und Vorgaben.
- Drei Fehler des Originals sind behoben: Langsame Raten liefen bei hohen
  Abtastraten ungenau, die längste Verzögerung war um einen Frame gekürzt, und
  eine vor dem Start gesetzte Rate ging verloren.

## Was eine App zeigen kann

- `AudEqualizerResponse.decibels` rechnet die Kurve einer Einstellung ohne
  Graphen. Es nutzt die Rechnung des Nodes, und ein Test hält beide zusammen.
- Gate und Kompressor senden `/reduction`, wenn `interval` über 0 liegt;
  `AudGainReduction` liest die Nachricht.

## Nachweis

- Jeder Filtertyp liegt bei 44,1, 48 und 96 kHz höchstens 0,1 dB neben den
  veröffentlichten Formeln und höchstens 0,01 dB neben der Kurve, die das Paket
  ausgibt.
- Die statische Kurve des Kompressors stimmt auf 0,01 dB, seine Zeiten auf 5 %.
- Bei einem Sinus mit 5 kHz und höchstem Drive bleiben die Falschtöne der
  Sättigung mehr als 60 dB darunter.
- Impulse finden beide Enden der Schwingung des Chorus, 4 und 24 ms, auf einen
  halben Frame genau.
- Die vorhandenen Goldens haben sich nicht geändert.
- Ein Kanalzug aus Utility, Equalizer, Gate und Kompressor braucht auf einem
  Apple M5 etwa 0,5 % eines Blocks von 256 Frames.

## Offene Punkte

- Ein Graph-Dokument mit einem der neuen Parameter lädt nicht mit einer älteren
  Version des Pakets.
- Die Vorgaben folgen der üblichen Praxis; wie sie klingen, muss noch das Ohr
  beurteilen.
- Die Renderzeit auf einem Android-Tablet ist noch nicht gemessen.
