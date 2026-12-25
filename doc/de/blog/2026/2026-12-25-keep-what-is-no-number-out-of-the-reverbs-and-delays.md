<!--
@license
Copyright (c) Audanika. All Rights Reserved.

Use of this source code is governed by terms that can be
found in the LICENSE file in the root of this package.
-->

# Was keine Zahl ist, bleibt aus Hall und Delays heraus

## Motivation

- Ein Effekt bekommt seinen Eingang von außen. Ein kaputtes Sample - keine
  Zahl (NaN) oder unendlich - darf nicht mehr kosten als dieses eine Sample.
- Vier Nodes hielten das seit Version 1.0.0 nicht ein: Freeverb, die Platte,
  das Stereo-Delay und das Tempo-Delay. Sie führen ihren Ausgang auf den
  Eingang zurück, und ein NaN bleibt ein NaN, womit man es auch
  multipliziert oder addiert.
- Nach einem einzigen solchen Sample gaben die Hall-Nodes in jedem Frame NaN
  aus, die Delays mit jedem Echo. Erst ein Reset oder ein neues Prepare
  beendete das.

## Strategie

- Das Sample am Eingang abfangen, bevor es einen Puffer erreicht. Dahinter
  bräuchte jedes Filter und jede Verzögerung eine eigene Prüfung.
- Es so machen wie Chorus und Sättigung, damit die Nodes mit Gedächtnis ein
  solches Sample gleich behandeln.
- Die Nodes mit einem Test über alle Node-Typen finden, nicht mit einem je
  Node; ein neuer Node ist damit geprüft, sobald er in der Liste steht.

## Die Nodes

- Jede Seite des Eingangs wird für sich geprüft: Ein Sample, das nicht endlich
  ist, zählt als 0, die andere Seite bleibt, wie sie ist.
- Das trockene Signal nimmt denselben Wert, der Ausgang dieser Nodes bleibt
  also auch in diesem Frame endlich.
- Die beiden Delays teilen sich eine Klasse; drei Stellen decken vier Nodes ab.
- Ein endliches Sample geht unverändert durch, die Nodes klingen wie zuvor.

## Der Test

- Er rechnet einen Akkord mit einem NaN auf der einen und einem unendlichen
  Sample auf der anderen Seite, danach zwei Sekunden eines sauberen Akkords.
- Alles nach dem kaputten Teil muss endlich sein und auf beiden Seiten von
  Anfang bis Ende hörbar.
- Ein zweiter Lauf vertauscht die Seiten, damit sich kein Wert hinter dem
  anderen versteckt.

## Nachweis

- Vor der Änderung fiel der Test bei genau den vier Nodes durch und bestand bei
  den anderen acht; jetzt besteht er bei allen zwölf.
- Die nativen Tests laufen unter den Sanitizern für Adressen, undefiniertes
  Verhalten, Echtzeit und Threads durch.
- Kein Golden hat sich geändert.

## Offene Punkte

- Das Tremolo merkt sich nichts und braucht keine Prüfung: Es reicht ein
  solches Sample in dessen Frame durch, wie jeder umgangene Node.
