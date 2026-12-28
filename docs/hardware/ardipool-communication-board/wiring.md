# Câblage — Carte fille de communication ArduiPool

## Alimentation

| Net | Emplacement |
|---|---|
| `VIN_5V_IN` | Entrée brute : broche 2 de J1 (nommée `VIN_5V` sur le connecteur) jusqu’au fusible F1 |
| `VIN_5V` | Rail protégé, après F1 et la diode D1 : module régulateur, TXS0108E VCCB et VCC relais |
| `3V3` | Sortie du TPS76933EVM-127 (100 mA max.) : borne `J3 OUT` du module, soit J2 broche 3 du schéma |

Ne pas alimenter une charge depuis `VIN_5V_IN` : elle contournerait le fusible et la diode.

## Ancien schéma monolithique

`wiring/ardipool/ardipool.kicad_sch` est retiré et ne doit plus servir de référence. La carte fille est décrite uniquement par `wiring/ardipool/extensionBoard.kicad_sch`.
