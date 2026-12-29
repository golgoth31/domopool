# Câblage — Carte fille de communication ArduiPool

Ce document décrit les connexions de la carte fille `extensionBoard`. Les repères J1 à
J12 sont ceux du schéma et du PCB KiCad. Les numéros de broches priment sur les couleurs
de fils et sur les repères éventuellement différents des modules.

> **Une seule interface contrôleur est connectée à la fois.** Utiliser soit l’adaptateur
> ArduiTouch, soit l’adaptateur JC2432W328C ; ne jamais connecter les deux adaptateurs
> simultanément sur J1.

## 1. Alimentation

| Net | Emplacement et fonction |
|---|---|
| `VIN_5V_IN` | Entrée brute : broche 2 de J1 (nommée `VIN_5V` sur le connecteur) jusqu’au fusible F1 |
| `VIN_5V` | Rail protégé, après F1 et la diode D1 : module régulateur, buffer 74HCT125 et VCC relais |
| `3V3` | Sortie régulée du TPS76933EVM-127 (100 mA max.) : borne `J3 OUT` du module, soit J2 broche 3 du schéma |

Ne pas alimenter une charge depuis `VIN_5V_IN` : elle contournerait le fusible et la diode.
Le 5 V de l’adaptateur contrôleur alimente le module LDO TPS76933EVM-127 et le buffer U1.
Le rail régulé `3V3` alimente les modules de la carte fille. Le rail d’alimentation des relais
reste connecté à `VIN_5V`, après la protection F1/D1.

Attention aux homonymes : `J1`, `J2` et `J3` peuvent désigner les bornes du module
régulateur dans sa documentation TI, tandis que J1, J2 et J3 sont aussi des repères de la
carte fille. Pour le régulateur, voir le tableau d’assemblage dans
[assembly.md](assembly.md).

## 2. Interface universelle contrôleur — J1

Le connecteur universel de la carte fille est une barrette 1×5 au pas de 2,54 mm.

| Broche J1 | Signal carte fille | Destination |
|---:|---|---|
| 1 | `GND` | Masse commune |
| 2 | `VIN_5V` sur le connecteur ; net `VIN_5V_IN` sur le schéma | Entrée 5 V brute vers F1 puis D1 |
| 3 | `SDA` | Bus I²C 3V3 |
| 4 | `SCL` | Bus I²C 3V3 |
| 5 | `DQ` | Bus OneWire DS18B20 |

Une entrée 5 V est obligatoire sur l’adaptateur contrôleur. Les masses du contrôleur, des
modules et du côté logique du module relais sont communes.

### 2.1 Adaptateur ArduiTouch

L’adaptateur ArduiTouch utilise les **GPIO marqués et la zone de prototypage**, et non K3/K4
seul : les signaux disponibles sur ce connecteur ancien ne suffisent pas pour OneWire, I²C
et les relais.

| Signal carte fille | Broche J1 | Connexion ArduiTouch |
|---|---:|---|
| `GND` | 1 | GND de la zone de prototypage |
| `VIN_5V` | 2 | 5 V de la zone de prototypage |
| `SDA` | 3 | GPIO26 |
| `SCL` | 4 | GPIO27 |
| `DQ` | 5 | GPIO25 |

### 2.2 Adaptateur JC2432W328C

Le profil retenu utilise CON2 pour I²C et CON1 pour OneWire.

| Signal carte fille | Broche J1 | Connexion JC2432W328C |
|---|---:|---|
| `GND` | 1 | GND de CON2 |
| `VIN_5V` | 2 | 5 V USB ou connecteur d’alimentation de la carte |
| `SDA` | 3 | IO21 de CON2 |
| `SCL` | 4 | IO22 de CON2 |
| `DQ` | 5 | IO16 de CON1 |

Ne pas présumer que la broche `VCC` de CON2 fournit le 5 V requis : utiliser l’alimentation
5 V USB ou le connecteur d’alimentation approprié à la révision physique. Avant le premier
câblage, vérifier que CON2 expose bien IO21/IO22 et que GPIO16 est disponible sur CON1.
Les connecteurs documentés pour les révisions concernées sont :

| Connecteur | Broches documentées |
|---|---|
| CON1 | GND, IO16, IO4, IO17 |
| CON2 | GND, IO22, IO21, VCC |
| CON3 | GND, IO32, IO22, IO21 |

La LED RGB verte sur GPIO16 peut clignoter avec le bus OneWire ; elle peut être déconnectée
si cette indication n’est pas souhaitée. Le tactile capacitif du JC2432W328C utilise son
propre bus I²C sur GPIO32/33 ; il ne doit pas être connecté au bus I²C de la carte fille.

> **Avertissement batterie JC2432W328C :** le bouton d’alimentation batterie ne doit pas
> être actionné lorsqu’une batterie n’est pas utilisée, conformément à l’avertissement du
> fabricant.

## 3. Bus I²C de la carte fille

Le bus fonctionne en **3V3**, sans translation de niveau sur SDA/SCL, à **100 kHz**. Des
pull-ups R2/R3 de **4,7 kΩ vers 3V3** sont prévus sur la carte. Les pull-ups déjà présents
sur les modules ADS1115/DS3231 sont conservés ; la résistance équivalente et la vitesse du
bus doivent être vérifiées sur le prototype.

| Périphérique | Adresse 7 bits | Configuration |
|---|---:|---|
| MCP23017 Adafruit `5346` | `0x20` | A0/A1/A2 laissés ouverts |
| ADS1115 Qoroos | `0x48` | ADDR laissé ouvert, sous réserve de vérifier son pull-down physique |
| DS3231 Adafruit `3013` | `0x68` | Adresse fixe du DS3231 |

Le module DS3231 peut également contenir une EEPROM AT24C32 ; elle n’est pas utilisée par le
firmware actuel. Le tactile CST820/CST816 du JC2432W328C, à l’adresse `0x15`, est sur un bus
séparé et ne fait pas partie de cette table.

### 3.1 MCP23017 `5346` — I²C uniquement par JP5

L’expandeur retenu est le breakout Adafruit MCP23017 STEMMA QT/Qwiic `5346`. Sa documentation
indique : « 3 V or 5 V power and logic; I²C levels follow VCC, so power from 3V3 ».

| Broche JP5 du module | Signal carte fille | Instruction |
|---:|---|---|
| 1 | `VCC` | Relier au **3V3 régulé**, jamais au 5 V |
| 2 | `GND` | Masse commune |
| 3 | `SCL` | SCL du bus I²C 3V3 |
| 4 | `SDA` | SDA du bus I²C 3V3 |
| 5 | `RESET` | Non connecté sur la carte fille ; le pull-up du module doit être vérifié |

**L’I²C se connecte uniquement par JP5.** Les connecteurs STEMMA QT/Qwiic présents sur le
module ne sont pas des pads de la carte fille et ne doivent pas être utilisés comme interface
de câblage de cette carte. Les broches A0, A1 et A2 (repères logiques 8, 9 et 10) restent
ouvertes, sans jumper soudé, pour conserver l’adresse par défaut **`0x20`**. INTA/INTB sont
inutilisés ; GPA4–GPA7 et GPB0–GPB7 restent disponibles.

### 3.2 ADS1115 et DS3231

- **ADS1115 Qoroos 10 broches (J6)** : VDD sur `3V3`, GND, SCL et SDA sur le bus ; A0–A3
  vont au bornier J11. La broche ADDR (repère logique 5) est laissée ouverte pour conserver
  `0x48` ; cette configuration n’est valide qu’après vérification du pull-down ADDR du module
  physique. ALERT (repère logique 6) est inutilisé.
- **DS3231 Adafruit `3013` (J7)** : VCC sur `3V3`, GND, SCL et SDA sur le bus. Seul ce
  breakout avec pile CR1220 est supporté par cette révision de PCB ; le module ZS-042
  générique n’est pas compatible avec J7. Les broches BAT, 32K, SQW et RST ne sont pas
  câblées sur la carte fille.

La résistance équivalente de pull-up attendue est d’environ **1,95 kΩ** avec R2/R3 et les
pull-ups des modules. Cette valeur est une estimation à vérifier, pas une mesure acquise ;
la capacité de ligne, le temps de montée à 100 kHz et le retour de masse font partie des
gates de test.

## 4. Sondes DS18B20 — J8, J9 et J10

Les sondes DS18B20 sont montées en multidrop sur un bus commun. Chaque connecteur de sonde
est numéroté ainsi :

| Broche | Signal DS18B20 | Connexion carte |
|---:|---|---|
| 1 | `GND` | Masse commune |
| 2 | `DQ` | Bus OneWire commun, J1 broche 5 |
| 3 | `VDD` | `3V3` |

Un seul pull-up de **2,7 kΩ vers 3V3** (R1) est prévu sur DQ, pour rester cohérent avec le
schéma ArduiPool existant. Les fils des sondes seront câblés selon cette numérotation,
**indépendamment de leurs couleurs**. Ne pas ajouter un second pull-up sur chaque sonde.

## 5. Bornier analogique — J11

Le bornier d’entrées analogiques expose A0 à A3 et GND :

| Broche J11 | Entrée ADS1115 | Usage |
|---:|---|---|
| 1 | A0 / AIN0 | Réserve |
| 2 | A1 / AIN1 | Future acquisition CH |
| 3 | A2 / AIN2 | Future acquisition pH |
| 4 | A3 / AIN3 | Pression d’eau, canal actuellement utilisé par le firmware |
| 5 | `GND` | Retour de mesure |

L’acquisition analogique pH/CH n’est pas implémentée dans le firmware actuel et ne fait pas
partie de cette étape matérielle. Pour le test de pression, utiliser A3 (J11 broche 4) et GND
(J11 broche 5), avec l’ADS1115 à `0x48`.

## 6. Module relais et bornier six broches — J12

Le connecteur vers le module relais existant reproduit ses six connexions DC :

| Broche J12 | Signal | Relais / fonction |
|---:|---|---|
| 1 | `GND` | Masse logique commune |
| 2 | `IN1` | Filtration |
| 3 | `IN2` | pH |
| 4 | `IN3` | CH |
| 5 | `IN4` | Lumière |
| 6 | `VCC` | `VIN_5V` protégé |

Les relais sont actifs à **LOW** ; l’état inactif est **HIGH/off**. Les contacts NO/NC/COM ne
sont pas routés sur la carte fille. Le module 4 relais AZ-Delivery reste inchangé ; les deux
configurations possibles du jumper JD-VCC sont décrites dans [assembly.md](assembly.md).

### 6.1 Chaîne de commande des relais

La chaîne est **MCP23017 → 74HCT125 → J12**.

| Relais | MCP23017 | 74HCT125 (U1) | J12 |
|---|---|---|---|
| Filtration | GPA0 | `GPA0` : 1A (2) → 1Y (3) | IN1 (2) |
| pH | GPA1 | `GPA1` : 2A (5) → 2Y (6) | IN2 (3) |
| CH | GPA2 | `GPA2` : 3A (9) → 3Y (8) | IN3 (4) |
| Lumière | GPA3 | `GPA3` : 4A (12) → 4Y (11) | IN4 (5) |

Chemin électrique :

```text
MCP23017 GPA0..GPA3
    -> 74HCT125 A1..A4 (entrées avec pull-ups R8–R11 de 10 kΩ vers VIN_5V)
    -> 74HCT125 Y1..Y4
    -> J12 IN1..IN4
```

- Pull-ups **10 kΩ vers `VIN_5V`** : R8–R11 sur GPA0–GPA3 et les entrées 2, 5, 9 et 12 de U1.
  Ce sont les seuls pull-ups du pilotage des relais ; les sorties `IN1`–`IN4` n’ont pas de
  pull-up.
- U1 `SN74HCT125N` : alimentation **4.5–5.5 V**, VCC (broche 14) sur `VIN_5V`, GND (broche 7),
  C3 = **100 nF** conservé au plus près entre `VIN_5V` et GND. Datasheet :
  https://www.ti.com/lit/ds/symlink/sn74hct125.pdf.
- Les quatre OE (broches 1, 4, 10 et 13), actifs à LOW, sont reliés directement à GND : le
  buffer est toujours actif. Pendant un reset ou une haute impédance du MCP23017, R8–R11
  maintiennent les entrées de U1 à l’état haut et les sorties maintiennent les relais actifs
  LOW à l’état off. L’absence de commutation pendant les resets et transitions d’alimentation
  reste à prouver expérimentalement selon [testing.md](testing.md).
- Le firmware doit écrire GPA0 à GPA3 à **HIGH dans le latch du MCP23017 avant de les
  configurer en sorties**, car le latch reset à 0. Cette exigence appartient au plan firmware
  séparé et ne doit pas être présumée implémentée.

### 6.2 Contrôles électriques sur la carte assemblée

- Mesurer `VIN_5V` sur **U1 broche 14 avec les relais en charge** et vérifier la plage
  **4.5–5.5 V**, ainsi que VCC du module relais sur J12.6 après la chute de D1.
- Mesurer les niveaux sur **GPA0–GPA3** aux entrées 2, 5, 9 et 12 de U1 : **LOW ≤ 0.8 V** et
  **HIGH ≥ 2.0 V**, conformément à la fiche du SN74HCT125. Vérifier **R8–R11 = 10 kΩ** comme
  seuls pull-ups du pilotage.
- Mesurer le **courant total de sortie U1** de chaque canal au nœud U1/J12, sans branche de
  pull-up de sortie : **≤ 6 mA par entrée** au pire cas de `VIN_5V`, avec la marge mesurée
  enregistrée. Insérer l’ampèremètre en série aux points exacts **`U1.3`/IN1/J12.2**,
  **`U1.6`/IN2/J12.3**, **`U1.8`/IN3/J12.4** et **`U1.11`/IN4/J12.5**, conformément à
  [testing.md](testing.md).
- Vérifier qu’**aucun relais ne commute** à la mise sous tension, à la coupure d’alimentation
  ni au reset du contrôleur ou du MCP23017.

## 7. Profils firmware requis — ne pas confondre avec le câblage

La carte fille ne contient pas les GPIO du contrôleur : les numéros de GPIO sont sélectionnés
par l’adaptateur et doivent être repris dans le firmware.

| Fonction | Profil ArduiTouch requis | Profil JC2432W328C requis |
|---|---|---|
| OneWire DS18B20 / DQ | GPIO25 | GPIO16 (CON1) |
| I²C SDA | GPIO26 | GPIO21 (CON2) |
| I²C SCL | GPIO27 | GPIO22 (CON2) |
| Relais | MCP23017 GPA0–GPA3 ; les anciens GPIO13/32/33/16 ne pilotent plus les relais | MCP23017 GPA0–GPA3, pas de GPIO relais dédiés |
| Afficheur | ILI9341, SPI GPIO18/19/23, CS 5, DC 4, RST 22 | **ST7789** : SCK 14, MOSI 13, MISO 12, CS 15, DC 2 ; rétroéclairage généralement GPIO27 |
| Tactile | XPT2046, CS 14, IRQ 2 | **CST820/CST816 selon révision** : SDA 33, SCL 32, reset 25, adresse I²C `0x15` |
| Rétroéclairage / buzzer | Rétroéclairage GPIO15 actif LOW ; buzzer GPIO21 | À définir dans le profil firmware de la révision ; certaines révisions utilisent GPIO21 pour le rétroéclairage |

Le couple afficheur/tactile à documenter est donc **ST7789/CST820** pour le profil
JC2432W328C, avec la variante CST816 à vérifier sur la carte réelle. Le bus tactile
GPIO32/33 reste séparé du bus I²C de la carte fille.

Les modifications de firmware sont traitées dans un **plan séparé** : ajout du driver
MCP23017 et de l’abstraction des quatre relais, initialisation du latch à HIGH avant le
passage en sorties, conservation de la correspondance filtration/pH/CH/lumière et de la
logique active LOW, deux profils de pins, et adaptation afficheur/tactile. **Ces changements
ne sont pas silencieusement supposés fonctionner** ; les tests logiciels et matériels du plan
firmware séparé sont requis avant de déclarer un contrôleur compatible.

## 8. Ancien schéma monolithique

`wiring/ardipool/ardipool.kicad_sch` est retiré de l’architecture et ne doit plus servir de
référence. La carte fille est décrite uniquement par
`wiring/ardipool/extensionBoard.kicad_sch` et `wiring/ardipool/extensionBoard.kicad_pcb`.
