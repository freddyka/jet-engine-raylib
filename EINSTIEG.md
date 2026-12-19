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
