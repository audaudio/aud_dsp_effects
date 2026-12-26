<!--
@license
Copyright (c) Audanika. All Rights Reserved.

Use of this source code is governed by terms that can be
found in the LICENSE file in the root of this package.
-->

# Eine Datei oder das Mikrofon durch den Kanalzug spielen

## Motivation

- Die Effekte eines Kanalzugs sind für Stimmen und Instrumente gemacht. Das
  Beispiel spielte einen Akkord aus acht Sägezähnen hindurch, der über ein Gate
  oder einen Kompressor wenig sagt.
- Ob ein Kanalzug gut klingt, muss ein Mensch hören, mit Material, das er kennt,
  und ein Pegel lässt sich mit einer Anzeige daneben leichter beurteilen.

## Strategie

- Der Seite Strip drei Quellen geben - den Akkord, eine Audiodatei, das
  Mikrofon - und immer nur eine klingen lassen.
- Eine neue Quelle stumm lassen, bis sie eingeschaltet wird: Ein Mikrofon neben
  einem Lautsprecher pfeift.
- Eine Pegelanzeige hinter den Limiter setzen, wo das Signal den Kanalzug
  verlässt.

## Die Quellen

- Sie treffen sich in einem Mixer, dessen Eingänge über eine kurze Rampe auf-
  und zugehen; der Kanalzug dahinter bleibt beim Wechsel der Quelle, wie er ist.
- Der Sampler spielt die Datei, immer wieder: Die Engine hat noch keinen Player
  für Dateien. Er liest WAV, AIFF, FLAC, OGG und MP3.
- Der Sampler spielt eine Region 11,5 dB leiser als ihr Sample. Das Beispiel
  nimmt das zurück, denn die Schwellen von Gate und Kompressor sind Pegel.
- Eine Datei wird zuerst unter einem schlichten Namen kopiert. Ein Name kann
  enthalten, was in einem SFZ-Text etwas bedeutet, etwa `volume=-60`.
- Der Eingang ist nur offen, solange das Mikrofon gewählt ist, und schließt mit
  der Seite. Die Seite bittet um Kopfhörer.

## Die Pegelanzeige

- Ein Abgriff hinter dem Limiter liest Mittelwert, Spitze, gehaltene Spitze und
  übersteuerte Samples jedes Kanals.
- Ein Knopf löscht die gehaltene Spitze und die Zählung.

## Aktualisierte Abhängigkeiten

- `aud_audio` 1.2.0 öffnet einen Eingang neben dem laufenden Ausgang.
- `aud_audio_graph` 1.2.0 bringt den Abgriff für die Pegelanzeige.
- `aud_dsp_sampler` 1.1.0 ist neu im Beispiel und spielt die Datei;
  `file_selector` fragt nach ihr.

## Nachweis

- `strip_test.dart` läuft stumm auf dem Null-Gerät: Der Akkord bewegt die
  Anzeige, ein Sinus aus einer Datei kommt bis auf 0,01 mit seinem eigenen Pegel
  an, eine Datei ohne Audio wird mit ihrem Namen abgelehnt, und der Eingang
  schließt auf jedem Weg aus der Seite.
- Er besteht auf einem Mac und im iPad-Simulator.

## Offene Punkte

- Ein echtes Mikrofon wurde noch nicht probiert.
- Nichts unterdrückt Rückkopplung; ohne Kopfhörer hört das Mikrofon den
  Lautsprecher.
