# Wie aus C++ ein Triebwerk wird

Drück **F2** und dann **C**. Dreh den Fan mit der Maus so, dass du von vorn hineinschaust. Mit der **Leertaste** startest du das Triebwerk. Die vordere Schaufelreihe dreht sich, die Leitschaufeln dahinter bleiben stehen.

## Eine Zahl ändern

| 22 Schaufeln · Original | 16 Schaufeln · Versuch |
| --- | --- |
| ![Fan mit 22 schmalen Abständen](docs/fan22.png) | ![Derselbe Fan mit 16 Schaufeln und größeren Abständen](docs/fan16.png) |

Beide Bilder stammen aus demselben C++-Modell. Für das rechte Bild hat sich in `buildFan()` in [engine.cpp](src/engine.cpp) genau eine Zahl geändert.

```cpp
constexpr int fanBlades = 22;
```

Setze die Zahl auf `16` und [baue die Anwendung neu](README.md#build-on-windows). Die zweite 22 in der nächsten Schaufelreihe gehört zu den feststehenden Leitschaufeln. Lass sie stehen.

**Warum ändert sich der Abstand?** Ein Kreis hat 360 Grad. Bei 22 Schaufeln sind das rund 16,4 Grad von einer Schaufel zur nächsten. Bei 16 sind es 22,5 Grad. In [geometry.cpp](src/geometry.cpp) steht die Rechnung in `bladeRow()`.

```cpp
float angle = fullTurn * i / count;
Matrix rotation = MatrixRotateX(angle);
Blade blade = rotateBlade(original, rotation);
```

- `fullTurn` ist eine volle Umdrehung. raylib rechnet im Bogenmaß, deshalb steht im Code `2 * PI`
- `i` zählt ab null. Bei 16 Schaufeln sitzt die erste bei 0 Grad, die zweite bei 22,5 Grad und die fünfte bei 90 Grad
- `rotation` beschreibt die Drehung um die Welle. Jede Kopie startet mit derselben ursprünglichen Schaufel

## Was passiert beim Start?

In [main.cpp](src/main.cpp) liest `runSimulation()` für jedes Bild die Eingaben und die Zeit seit dem letzten Bild. Dann ruft es `Panel::frame()` in [panel.cpp](src/panel.cpp) auf. Folge dort diesen vier Stellen.

| Aufruf | Was du siehst |
| --- | --- |
| `toolbar(input)` | Ein Druck auf die Leertaste schaltet zwischen Start und Stopp um |
| `engine.advance(...)` | Die Drehzahl steigt. Ab 34 Prozent beginnt die Zündung |
| `model.draw(...)` | Fan und Verdichter drehen sich unterschiedlich schnell |
| `stations(...)` | Die Messpunkte und das Diagramm zeigen die aktuellen Werte |

Das Modell entsteht einmal beim Öffnen des Fensters. Danach reicht es, den Drehwinkel pro Bild zu ändern. Bei 60 Bildern pro Sekunde ist der Zeitschritt etwa 1/60 Sekunde. Bei 30 Bildern ist er doppelt so groß. So läuft die Animation in beiden Fällen gleich schnell.

## Woher kommen die Zahlen?

Drück **2**, warte auf **Running** und klicke unten auf **Combustor** im Balkendiagramm. Mit **3** wechselst du zum Druck. Die Markierung bleibt an derselben Stelle.

![Messpunkt am Ausgang der Brennkammer mit 1550 Kelvin und 24,32 bar](preview.png)

In [cycle.cpp](src/cycle.cpp) legt `designPoint()` die Werte bei voller Leistung fest. Die Rechnung für den Druck kannst du direkt nachprüfen.

1. Am Einlass sind es **1,01325 bar**
2. Fan und Verdichter erhöhen den Druck zusammen um den Faktor 25. Das ergibt **25,33 bar**
3. In der Brennkammer gehen vier Prozent verloren. Übrig bleiben **25,33 × 0,96 ≈ 24,32 bar**. Gleichzeitig steigt die Temperatur des Gases von **776 auf 1.550 Kelvin**

Beim Abschalten sinkt der Druck schneller als die Temperatur. `advance()` führt deshalb Drehzahl und Wärme getrennt. `readings()` berechnet daraus die momentanen Werte an sechs Stellen.

**Warum bleiben die Werte bei 16 Schaufeln gleich?** Die Zahl verändert nur die Form. Die Druckverhältnisse sind im Rechenmodell vorgegeben. [flow.cpp](src/flow.cpp) zeichnet die Luftwege und [shaders.h](src/shaders.h) färbt die Bereiche zwischen den Messstellen ein. Die Linien zeigen den Verlauf näherungsweise. Das Programm berechnet keine Strömung um einzelne Schaufeln.

## Wie entstehen die Oberflächen?

- **Gehäuse** · `shell()` legt Ringe entlang der Welle fest. `revolve()` verbindet benachbarte Ringe. Je zwei Dreiecke ergeben ein Stück der Wand
- **Schaufel** · `makeBlade()` legt mehrere Querschnitte vom Fuß bis zur Spitze übereinander. `bladePoint()` verdreht sie leicht. `addSides()` verbindet ihre Ränder
- **Licht** · Eine Normale ist ein kleiner Pfeil senkrecht zur Oberfläche. `calculateNormals()` bestimmt seine Richtung aus benachbarten Punkten. Damit berechnet die Grafikkarte, wo das Metall hell glänzt

Das kannst du am Modell zeigen. Drück **1** für die Luftwege, **F3** für den Verdichter und **F5** für die Turbine. Mit **F1** siehst du wieder das ganze Triebwerk.

## Warum stehen an der Brennkammer zwei Temperaturen?

Drück **2** und starte das Triebwerk. Der Punkt in der Brennkammer zeigt bei voller Drehzahl etwa **1.404 K**. Der Balken zeigt **1.550 K**. Er gehört zum Austritt, wo die Verbrennung im Modell abgeschlossen ist.

Bewege die Maus im Schnitt vom Verdichter durch die Brennkammer. Mit einem Klick hältst du den Punkt fest. Dreh das Modell. Der Punkt bleibt an derselben Stelle im Luftkanal, weil [probe.h](src/probe.h) die Position im Modell bestimmt. Erst beim Zeichnen rechnet das Programm sie in Bildschirmkoordinaten um.

## Wie viel Kraft braucht es, um eine Fläche festzuhalten?

Drück **4** für die Kräfteansicht. Klicke den Messpunkt am Verdichter an und warte, bis das Triebwerk mit voller Drehzahl läuft. Mit **A** wechselst du zwischen 1, 5 und 10 cm². Bei zehnfacher Fläche steigt die Kraft von rund 0,077 auf 0,771 Newton.

![Kraft und Gegenkraft an der Messfläche im Verdichter](docs/forces.png)

Orange zeigt, wie die Luft gegen die Fläche drückt. Blau zeigt, wie stark du gegenhalten musst. Die Pfeile drehen sich mit dem Modell. Ihre Länge ist logarithmisch skaliert, damit du auch kleine Kräfte siehst.

In [measure.cpp](src/measure.cpp) rechnet `loadForce` die Fläche von Quadratzentimetern in Quadratmeter um und multipliziert sie mit dem Staudruck. Wir nehmen einen Widerstandsbeiwert von 1 an. Die Rechnung gilt für die Messfläche. Für die Belastung einer echten Schaufel bräuchten wir die Druckverteilung auf beiden Seiten.

## Was bedeutet die Staubmenge?

Bei voller Drehzahl zieht das Triebwerk im Beispiel pro Sekunde 200 kg Luft ein. Bei einer Luftdichte von 1,225 kg/m³ sind das rund 163 m³. Stell den Staubregler auf **50 mg/m³**. In zehn Minuten strömen ungefähr 4,9 kg Staub ein. Wenn sich der Staub wie die Luft aufteilt, gelangen davon rund 490 g in den Kern. Wie viel davon die Schaufeln trifft, ist eine eigene Frage. Dafür müsste man einzelne Körner verfolgen.

## Wo steckt die Webversion?

Der Browser lädt das C++-Programm als WebAssembly. In [web.cpp](src/web.cpp) findest du denselben Aufruf von `engine.advance()` wie in der Windows-App. Die Schaufeln entstehen in beiden Fassungen in [engine.cpp](src/engine.cpp). Änderst du die Zahl der Schaufeln, baust du beide Fassungen mit den Befehlen in der [README](README.md) neu.
