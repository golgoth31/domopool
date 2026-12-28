# Câblage — Carte fille de communication ArduiPool

## Alimentation

| Net | Emplacement |
|---|---|
| `VIN_5V_IN` | Entrée brute : broche 2 de J1 (nommée `VIN_5V` sur le connecteur) jusqu’au fusible F1 |
| `VIN_5V` | Rail protégé, après F1 et la diode D1 : module régulateur, TXS0108E VCCB, buffer 74HC125 et VCC relais |
| `3V3` | Sortie du TPS76933EVM-127 (100 mA max.) : borne `J3 OUT` du module, soit J2 broche 3 du schéma |

Ne pas alimenter une charge depuis `VIN_5V_IN` : elle contournerait le fusible et la diode.

## Chaîne de relais

| Relais | MCP23017 | TXS0108E | 74HC125 (U1) | J12 |
|---|---|---|---|---|
| Filtration | GPA0 | A1 → B1 | 1A (2) → 1Y (3) | IN1 (2) |
| pH | GPA1 | A2 → B2 | 2A (5) → 2Y (6) | IN2 (3) |
| CH | GPA2 | A3 → B3 | 3A (9) → 3Y (8) | IN3 (4) |
| Lumière | GPA3 | A4 → B4 | 4A (12) → 4Y (11) | IN4 (5) |

Les relais sont actifs à LOW ; le buffer n’inverse pas. J12 broche 1 est GND et la broche 6 VCC (`VIN_5V`). Aucun contact NO/NC/COM n’est présent sur la carte fille.

- TXS0108E : VCCA = `3V3`, VCCB = `VIN_5V`, OE sur `3V3` ; A5 à A8 et B5 à B8 à GND.
- Pull-ups 10 kΩ vers `VIN_5V` : R8 à R11 sur les entrées A du buffer, R4 à R7 sur ses sorties Y.
- U1 : VCC (14) sur `VIN_5V`, GND (7), C3 = 100 nF au plus près.
- Les quatre OE (1, 4, 10, 13), actifs à LOW, sont reliés directement à GND : le buffer est toujours actif. Les pull-ups maintiennent les relais à l’état off au reset.
- Le firmware écrit GPA0 à GPA3 à HIGH dans le latch du MCP23017 avant de les configurer en sorties.

### Contrôles sur la carte assemblée

- Mesurer `VIN_5V` sur U1 (broche 14) avec les relais en charge.
- Mesurer le niveau bas sur `BUF_A1` à `BUF_A4` : 0,8 V maximum (marge retenue ; la fiche TI du SN74HC125 donne V_IL max = 1,35 V à 4,5 V).
- Vérifier qu’aucun relais ne commute à la mise sous tension, à la coupure ni au reset du contrôleur.

## Ancien schéma monolithique

`wiring/ardipool/ardipool.kicad_sch` est retiré et ne doit plus servir de référence. La carte fille est décrite uniquement par `wiring/ardipool/extensionBoard.kicad_sch`.
