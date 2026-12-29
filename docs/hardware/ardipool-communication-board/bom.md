# Nomenclature — Carte fille de communication ArduiPool

| Bloc | Quantité | Référence recommandée | Lien | Note d’assemblage |
|---|---:|---|---|---|
| ADS1115 | 1 | Qoroos ADS1115 4 canaux, ASIN `B0DP43DDZG` | https://www.amazon.com/dp/B0DP43DDZG | Module 10 broches ; laisser ADDR pour `0x48`. |
| Expandeur relais | 1 | Adafruit MCP23017 I2C GPIO Expander Breakout STEMMA QT/Qwiic `5346` | https://www.adafruit.com/product/5346 | « 3 V or 5 V power and logic; I²C levels follow VCC, so power from 3V3 » ; adresse par défaut `0x20` ; I²C uniquement via JP5 (1 VCC, 2 GND, 3 SCL, 4 SDA, 5 RESET) ; laisser A0/A1/A2 ouverts. |
| Buffer relais | 1 | TI `SN74HCT125N`, 74HCT125 non inverseur, DIP-14 (U1) | https://www.ti.com/lit/ds/symlink/sn74hct125.pdf | Alimenté par VIN_5V (4.5–5.5 V) ; les quatre OE sur GND. Relais active LOW ; valider ≤ 6 mA par canal et l’absence de commutation aux resets et transitions d’alimentation avant libération. |
| RTC | 1 | Adafruit DS3231 Precision RTC Breakout `3013` | https://www.adafruit.com/product/3013 | Module DS3231 prêt à l’emploi ; pile CR1220 requise pour la sauvegarde. Seul ce module est supporté par cette revision de PCB. |
| Régulateur 3,3 V | 1 | TI `TPS76933EVM-127`, module LDO 3,3 V / 100 mA, condensateurs inclus | https://www.ti.com/lit/pdf/slvu024 | Bornes du module (distinctes des repères du schéma) : J1 IN (3–6 V) sur VIN_5V, J2 GND, J3 OUT vers 3V3 ; EN déjà activé, pas de J4 ni de JP1 (SLVU024). |
| Connecteur sondes | 3 | Bornier à vis 3 broches pas 2,54 mm, Adafruit `2136` | https://www.adafruit.com/product/2136 | Un bornier par sonde ; pinout GND/DQ/VDD. |
| Connecteur relais | 1 | Bornier à vis 6 broches pas 2,54 mm, Adafruit `2135` | https://www.adafruit.com/product/2135 | GND, IN1, IN2, IN3, IN4, VCC. |
| Connecteur analogique | 1 | Bornier à vis 5 broches pas 2,54 mm, Adafruit `2139` | https://www.adafruit.com/product/2139 | A0, A1, A2, A3, GND. |
| Pile RTC | 1 | CR1220 3 V | https://www.adafruit.com/product/380 | Nécessaire avec le breakout Adafruit 3013. |
| Fusible | 1 | Littelfuse `0217001.MXP`, 1 A rapide, 5×20 mm | https://www.littelfuse.com/products/fuses-overcurrent-protection/fuses/cartridge-fuses/5x20mm-fuses-cartridge-fuses/217/0217001 | Protection de VIN_5V ; prévoir le support de fusible associé. |
| Porte-fusible | 2 | Littelfuse série 111, clip `111501` | https://m.littelfuse.com/~/media/electronics/datasheets/fuse_clips/littelfuse_fuse_clip_111_519_datasheet.pdf.pdf | Deux clips pour F1 (une seule empreinte, une seule référence) ; vérifier l’empreinte avant la Task 7. |
| Diode anti-inversion | 1 | onsemi `1N5817G`, Schottky 1 A traversant DO-41 | https://www.onsemi.com/products/discrete-power-modules/schottky-diodes-schottky-rectifiers/1n5817 | Montée en série entre le fusible et VIN_5V ; vérifier l’empreinte avant la Task 7. |
| Condensateur C1 | 1 | 100 nF, 50 V, X7R, céramique disque, pas 5,00 mm | Composant passif standard | Sur le rail 3V3 ; vérifier l’empreinte avant la Task 7. |
| Condensateur C2 | 1 | 10 µF, 25 V, électrolytique radial, D5 mm, pas 2,00 mm | Composant passif standard | Sur le rail 3V3, respecter la polarité ; vérifier l’empreinte avant la Task 7. |
| Condensateur C3 | 1 | 100 nF, 50 V, X7R, céramique disque, pas 5,00 mm | Composant passif standard | Découplage de U1 (VIN_5V/GND) ; vérifier l’empreinte avant la Task 7. |
| Résistances | 1 × 2,7 kΩ, 2 × 4,7 kΩ, 4 × 10 kΩ | Résistances axiales 1/4 W, 5 % : 2,7 kΩ, 4,7 kΩ, 10 kΩ | Composants passifs standard | Un 2,7 kΩ (R1), deux 4,7 kΩ (R2, R3) et quatre 10 kΩ (R8–R11), seuls pull-ups des entrées GPA0–GPA3 du pilotage relais. |
| Connecteurs Dupont | 1 jeu | Adafruit `1954`, câbles femelle/mâle pas 2,54 mm | https://www.adafruit.com/product/1954 | Pour l’interface universelle et les adaptateurs de câbles électriques. |
| Support U1 | 1 | Support DIP-14 pour le buffer 74HCT125 | Composant standard | Permet de monter U1 sans souder le circuit intégré directement sur la carte fille. |

## Compatibilité du module RTC

Seul le breakout Adafruit 3013 avec pile CR1220 est supporté par cette revision de PCB. Le module ZS-042 générique n’est pas compatible avec le connecteur J7 et ne doit pas être substitué sans redessiner l’empreinte.

## Adresses I²C

- Expandeur relais Adafruit MCP23017 `5346` : `0x20` (adresse par défaut)
- ADS1115 : `0x48`
- DS3231 : `0x68`
