# Câblage — Carte fille de communication ArduiPool

## Alimentation

| Net | Emplacement |
|---|---|
| `VIN_5V_IN` | Entrée brute : broche 2 de J1 (nommée `VIN_5V` sur le connecteur) jusqu’au fusible F1 |
| `VIN_5V` | Rail protégé, après F1 et la diode D1 : module régulateur, TXS0108E VCCB, buffer 74AHCT125 et VCC relais |
| `3V3` | Sortie du TPS76933EVM-127 (100 mA max.) : borne `J3 OUT` du module, soit J2 broche 3 du schéma |

Ne pas alimenter une charge depuis `VIN_5V_IN` : elle contournerait le fusible et la diode.

## Chaîne de relais

| Relais | MCP23017 | TXS0108E | 74AHCT125 (U1) | J12 |
|---|---|---|---|---|
| Filtration | GPA0 | A1 → B1 | 1A (2) → 1Y (3) | IN1 (2) |
| pH | GPA1 | A2 → B2 | 2A (5) → 2Y (6) | IN2 (3) |
| CH | GPA2 | A3 → B3 | 3A (9) → 3Y (8) | IN3 (4) |
| Lumière | GPA3 | A4 → B4 | 4A (12) → 4Y (11) | IN4 (5) |

Les relais sont actifs à LOW ; le buffer n’inverse pas. J12 broche 1 est GND et la broche 6 VCC (`VIN_5V`). Aucun contact NO/NC/COM n’est présent sur la carte fille.

- TXS0108E : VCCA = `3V3`, VCCB = `VIN_5V`, OE sur `3V3` ; A5 à A8 et B5 à B8 à GND.
- Pull-ups 10 kΩ vers `VIN_5V` : R8 à R11 sur les entrées A du buffer, R4 à R7 sur ses sorties Y.
- U1 : VCC (14) sur `VIN_5V`, GND (7), C3 = 100 nF au plus près.
- `BUF_EN` relie les quatre OE (1, 4, 10, 13), actifs à LOW : R12 = 10 kΩ vers GND, C4 = 100 nF vers `VIN_5V`. À la mise sous tension, les sorties restent en haute impédance le temps que C4 se charge (constante de temps 1 ms). Un reset du contrôleur seul ne réarme pas cette temporisation.
- Le firmware écrit GPA0 à GPA3 à HIGH dans le latch du MCP23017 avant de les configurer en sorties.

## Ancien schéma monolithique

`wiring/ardipool/ardipool.kicad_sch` est retiré et ne doit plus servir de référence. La carte fille est décrite uniquement par `wiring/ardipool/extensionBoard.kicad_sch`.
