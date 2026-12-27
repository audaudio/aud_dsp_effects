<!--
@license
Copyright (c) Audanika. All Rights Reserved.

Use of this source code is governed by terms that can be
found in the LICENSE file in the root of this package.
-->

# Das Ping-Pong bekommt eine Breite

## Motivation

- Das Ping-Pong der Delays kannte zwei Zustände: aus, oder Echos, die ganz nach
  links und ganz nach rechts gehen. Harte Seiten ermüden das Ohr im Kopfhörer,
  und neben einem breiten Klang reißen sie ihn auseinander.
- Das Delay hinter dem Node schmaler zu machen, hilft nicht: Eine Stereobreite
  dort macht auch das trockene Signal schmaler.

## Strategie

- Das Stereo-Delay und das Tempo-Delay bekommen einen Parameter `width` von 0
  bis 1. Bei 1, der Vorgabe, gehen die Echos wie bisher an die Seiten; bei 0
  bleiben sie in der Mitte.
- Die Echos nur dort anfassen, wo sie die Verzögerungsleitungen verlassen. Was
  zurückgeführt wird, bleibt, wie es war; kein Echo kommt also früher, später
  oder in der Summe mit einem anderen Pegel.
- Keinen vorhandenen Klang ändern: Ein Node, dem niemand eine Breite nennt,
  rechnet die Samples der Version 1.1.

## Die Breite

- Ein Echo, das nur auf einer Seite klang, bekommt einen Anteil auf der anderen.
  Dazwischen folgt der Anteil einer Geraden, wie bei der Breite von Freeverb und
  des Utility.
- Die Summe beider Seiten ist bei jeder Breite gleich, mit einem einzigen
  Lautsprecher hört man also keinen Unterschied. Mit zweien hat ein Echo in der
  Mitte 3 dB weniger Leistung als eines an der Seite.
- Bei genau 1 überspringt der Node die Rechnung, damit nicht einmal eine Rundung
  abweicht.
- Ohne Ping-Pong tut die Breite nichts.

## Ein Sprung knackt nicht

- Die Breite folgt ihrem Parameter über zwei Gleitvorgänge hintereinander, je
  10 ms. Einer allein beginnt mit einer Ecke, und die hebt ein ganzer Sprung
  unter einem lauten Echo über die -80 dBFS, die dieses Paket einem Schalter
  erlaubt.
- Beim Einschalten beginnt das Ping-Pong ohne Gleiten bei seiner Breite.

## Die Reihenfolge der Parameter

- `bypass` ist der letzte Parameter jedes Nodes. `width` steht also davor, und
  der Index von `bypass` rückt in beiden Delays von 4 auf 5.
- Dokumente und die Dart-API nennen Parameter bei ihren Ids und merken nichts
  davon. C-Code, der die Konstanten des Headers nutzt, muss neu übersetzt werden.

## Nachweis

- Ein Test rechnet den ursprünglichen Algorithmus neben dem Node: Bei voller
  Breite sind alle Samples gleich. Vor dem Merge waren 384 Renderings der Version
  davor und dieser Byte für Byte gleich - drei Abtastraten, mono und stereo, mit
  und ohne Ping-Pong, mit Rampen, Schaltern und einem Bypass unterwegs.
- Bei 0 sind beide Seiten bitgenau gleich, bei 0,5 teilt sich ein Echo in 0,75
  und 0,25, und das trockene Signal geht unverändert durch.
- Ein Sprung an zwölf Stellen eines Sinus, der die Seiten auf den Kopf gestellt
  erreicht, hinterlässt keinen Knick über -80 dBFS. Ohne das Gleiten fällt
  derselbe Test durch.
- Jeder Test läuft für beide Delays, unter den Sanitizern für Adressen,
  undefiniertes Verhalten, Echtzeit und Threads. Kein Golden hat sich geändert.
- Das Ping-Pong kostet etwa 0,4 µs mehr je Block von 256 Frames.

## Offene Punkte

- Angehört hat es noch niemand; die Zahlen kommen vom Offline-Renderer.
