# Klangbild Ducker

Sidechain-Absenker: senkt eine Spur ab, sobald eine andere spielt – Musik unter die Stimme, Bass unter die Kick,
Gitarren-Mitten unter den Gesang, Hall weg, solange gesungen wird. Audio Unit für Logic Pro (außerdem VST3 und Standalone),
gebaut mit [JUCE](https://juce.com).

![Klangbild Ducker](docs/screenshot.png)

## Bedienung

| Regler | Wirkung |
|---|---|
| **Quelle** | *SIDECHAIN*: eine andere Spur löst aus (in Logic oben rechts im Plugin-Fenster unter **Side Chain** wählen) · *EIGENES*: das eigene Signal |
| **Filter** | was am Auslöser zählt: *VOLL* · *KICK* (nur Tiefen) · *STIMME* (250 Hz – 4 kHz) |
| **Schwelle** | ab welchem Auslöser-Pegel abgesenkt wird (weiche Kennlinie über 6 dB) |
| **Attack / Halten / Release** | wie schnell es runtergeht, wie lange es unten bleibt, wie schnell es zurückkommt |
| **Tiefe** | wie weit abgesenkt wird (0 – 40 dB) |
| **Absenken** | *GANZ* · *TIEFEN* (Kuhschwanz unter 220 Hz – z. B. Bass unter der Kick) · *MITTEN* (Glocke um 1,8 kHz – Platz für den Gesang, ohne dass die Gitarre leiser wirkt) |
| **Ausgang** | ±12 dB |

Die Anzeige zeigt die letzten 6 Sekunden: Auslöser (gold) mit Schwelle und die Absenkung (blau). Kommt am Sidechain
länger nichts an, erscheint der Hinweis **KEIN SIDECHAIN-SIGNAL**. Keine Latenz.

### Presets
Standard · Musik unter die Stimme (Podcast, Moderation) · Bass unter die Kick · Gitarre macht Platz für Gesang (Mitten) ·
Hall und Echo weichen dem Gesang · Pumpen – Disco & Dance · Sanft – kaum hörbar · Stimme über Bandprobe (eigenes Signal)

## Installation in Logic Pro

Am einfachsten über den [Klangbild-Installer](https://github.com/Guitoli1/KlangbildInstaller):

```bash
curl -fsSL https://raw.githubusercontent.com/Guitoli1/KlangbildInstaller/main/install.sh | bash
```

## Selbst bauen

```bash
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```
