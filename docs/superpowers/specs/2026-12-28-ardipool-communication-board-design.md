# Carte fille de communication ArduiPool

Date : 2026-12-28
Statut : architecture validée, en attente de revue avant planification d’implémentation

## 1. Objectif et périmètre

Concevoir **une unique carte fille de communication** pour Domopool, destinée à être utilisée avec :

1. la carte ArduiTouch existante ou un module ESP32 équivalent compatible ;
2. le module **DIYmalls/Guition JC2432W328C**.

La carte fille doit regrouper les périphériques externes suivants :

- sondes de température DS18B20 déjà disponibles chez l’utilisateur ;
- module ADS1115 pour la pression et les futures entrées analogiques ;
- module DS3231 pour l’horloge temps réel ;
- quatre commandes pour le **module 4 relais existant, sans modification**.

La carte principale ArduiTouch, le contrôleur et le module 4 relais ne sont pas redessinés dans cette étape. Le firmware devra être adapté pour piloter les relais par expandeur I²C et pour gérer les deux profils de contrôleur.

## 2. Analyse des sources existantes

### 2.1 Firmware actuel

Les valeurs suivantes sont issues de `src/main.cpp`, `platformio.ini` et des bibliothèques du projet :

| Fonction | Affectation actuelle |
|---|---|
| Bus OneWire DS18B20 | GPIO25 |
| I²C ADS1115 + DS3231 | SDA GPIO26, SCL GPIO27 |
| ADS1115 | adresse 7 bits `0x48`, pression sur canal ADC 3 |
| Relais filtration | GPIO13, actif LOW |
| Relais pH | GPIO32, actif LOW |
| Relais CH | GPIO33, actif LOW |
| Relais lumière | GPIO16, actif LOW |
| Afficheur ArduiTouch | ILI9341, SPI GPIO18/19/23, CS 5, DC 4, RST 22 |
| Tactile ArduiTouch | XPT2046, CS 14, IRQ 2 |
| Rétroéclairage ArduiTouch | GPIO15, actif LOW |
| Buzzer ArduiTouch | GPIO21 |

Les relais sont initialisés à l’état HIGH/off et activés avec LOW. Cette convention doit être conservée.

### 2.2 Schémas KiCad existants

- `wiring/ardipool/ardipool.kicad_sch` reprend globalement les GPIO du firmware, mais constitue une carte monolithique retirée de l’architecture. Sa sous-feuille `extensionBoard.kicad_sch` est supprimée pour éviter les instances incompatibles ; le fichier reste accessible dans l’historique Git.
- `wiring/ardipool/extensionBoard.kicad_sch` est incomplet : il ne contient ni ESP32, ni DS18B20, ni DS3231 ; l’alimentation de l’ADS1115, son ADDR, le OE du TXS0108E et plusieurs broches ne sont pas correctement raccordés.
- Le ERC de `extensionBoard.kicad_sch` signale 17 violations, dont des pins non connectées et des labels isolés.
- Le fichier legacy `ardipool.net` n’est pas une source de référence pour le pinout : il est incohérent avec le schéma KiCad actuel et le firmware.

### 2.3 ArduiTouch

Le schéma `ArduiTouch ESP schematic V01-03-00.pdf` n’expose pas tous les GPIO nécessaires sur K3/K4. Les signaux disponibles sur ce connecteur ancien ne suffisent pas pour le bus OneWire, l’I²C et les relais.

L’adaptateur ArduiTouch devra donc utiliser les **GPIO marqués et la zone de prototypage**, et non K3/K4 seul. Cette contrainte est explicitement acceptée dans le choix d’architecture.

### 2.4 JC2432W328C

Le JC2432W328C utilise un ESP32 WROOM-32, un afficheur ST7789 et un tactile capacitif CST820/CST816 selon la révision. Ses affectations diffèrent de l’ArduiTouch :

- afficheur ST7789 : SCK 14, MOSI 13, MISO 12, CS 15, DC 2, rétroéclairage généralement GPIO27 ;
- tactile capacitif : SDA 33, SCL 32, reset 25, adresse I²C `0x15` ;
- connecteurs d’extension documentés pour les révisions concernées :
  - CON1 : GND, IO16, IO4, IO17 ;
  - CON2 : GND, IO22, IO21, VCC ;
  - CON3 : GND, IO32, IO22, IO21.

Le profil retenu pour la carte fille utilise CON2 pour I²C et CON1 pour OneWire. La LED RGB verte sur GPIO16 peut clignoter avec le bus OneWire ; elle peut être déconnectée si cette indication n’est pas souhaitée.

**Condition de compatibilité :** la révision physique de la carte JC2432W328C doit être vérifiée avant câblage. Certaines révisions utilisent GPIO21 pour le rétroéclairage ou ont des connecteurs différents. Le profil ne doit être utilisé que si CON2 expose bien IO21/IO22 et si GPIO16 est disponible.

## 3. Architecture retenue

### 3.1 Principe

La carte fille utilise un **expandeur GPIO I²C pour les relais**. Les contrôleurs n’ont ainsi plus besoin de quatre GPIO dédiés aux relais.

Les deux contrôleurs sont reliés à une interface universelle de la carte fille au moyen d’adaptateurs de câbles distincts. Une seule interface contrôleur est connectée à la fois.

### 3.2 Modules retenus

Les fonctions sont réalisées avec des modules prêts à l’emploi ou des connecteurs standard, afin de limiter l’assemblage CMS :

| Bloc | Module / composant | Rôle |
|---|---|---|
| Relais | breakout Adafruit MCP23017 STEMMA QT/Qwiic `5346`, adresse `0x20` | Quatre sorties GPA0 à GPA3 pour les relais ; GPA4 à GPA7 et GPB0 à GPB7 disponibles |
| Adaptation logique | breakout TXS0108E | Conversion 3,3 V vers 5 V pour les entrées du module relais |
| Pilotage relais | buffer 74AHCT125 DIP-14 | Buffer non inverseur pour les entrées actives LOW des relais |
| Pression/analogique | module ADS1115 Qoroos 10 broches | Quatre entrées analogiques, adresse par défaut `0x48` |
| Horloge | breakout Adafruit DS3231 Precision RTC `3013` avec CR1220 | RTC I²C, adresse `0x68` ; seule cette version est supportée par cette revision de PCB |
| Température | sondes DS18B20 existantes | Bus OneWire commun |
| Alimentation logique | module régulateur LDO TPS76933EVM-127 avec condensateurs inclus | Alimenter le rail logique 3,3 V depuis le 5 V disponible |
| Relais existants | module 4 relais AZ-Delivery | Contacts NO/NC/COM et entrées IN1 à IN4 inchangés |

Les empreintes PCB seront des connecteurs/modules à pas de 2,54 mm ou des borniers. Les circuits intégrés ne seront pas soudés directement sur la carte fille.

L'expandeur retenu est le breakout Adafruit MCP23017 STEMMA QT/Qwiic `5346`, avec adresse I²C par défaut `0x20` : « 3 V or 5 V power and logic; I²C levels follow VCC, so power from 3V3 ». L'I²C se connecte uniquement par JP5 (1 VCC, 2 GND, 3 SCL, 4 SDA, 5 RESET) ; les connecteurs présents sur le module ne sont pas des pads de la carte fille. Cette référence remplace le module BitWizard pour supprimer l'ambiguïté d'alimentation et conserver un bus I²C 3,3 V.

## 4. Interfaces électriques

### 4.1 Interface universelle vers le contrôleur

Le connecteur universel de la carte fille expose :

| Broche | Signal |
|---:|---|
| 1 | GND |
| 2 | VIN_5V |
| 3 | SDA |
| 4 | SCL |
| 5 | DQ OneWire |

Le 5 V alimente le module LDO TPS76933EVM-127 et le côté 5 V du TXS0108E. Le 3,3 V régulé alimente les modules de la carte fille. Le rail d’alimentation des relais reste connecté directement à VIN_5V.

#### Adaptateur ArduiTouch

| Signal carte fille | Connexion ArduiTouch |
|---|---|
| GND | GND de la zone de prototypage |
| VIN_5V | 5 V de la zone de prototypage |
| SDA | GPIO26 |
| SCL | GPIO27 |
| DQ | GPIO25 |

#### Adaptateur JC2432W328C

| Signal carte fille | Connexion JC2432W328C |
|---|---|
| GND | GND de CON2 |
| VIN_5V | 5 V USB ou connecteur d’alimentation de la carte |
| SDA | IO21 de CON2 |
| SCL | IO22 de CON2 |
| DQ | IO16 de CON1 |

Le tactile capacitif du JC2432W328C utilise son propre bus I²C sur GPIO32/33 ; il ne doit pas être connecté au bus I²C de la carte fille.

### 4.2 Bus I²C de la carte fille

Adresses attendues :

| Périphérique | Adresse 7 bits |
|---|---:|
| MCP23017 | `0x20` |
| ADS1115 | `0x48` |
| DS3231 | `0x68` |

L’ADS1115 Qoroos est laissé dans sa configuration par défaut pour conserver `0x48`. Le module DS3231 peut également contenir une EEPROM AT24C32 ; elle n’est pas utilisée par le firmware actuel.

La référence de commande pour le RTC est le breakout Adafruit 3013, qui utilise une pile CR1220. Le module ZS-042 générique n’est pas supporté par cette revision de PCB, car son connecteur diffère de celui du breakout Adafruit 3013.

Le bus fonctionne en 3,3 V, sans translation de niveau sur SDA/SCL. Des pull-ups I²C de 4,7 kΩ vers le 3,3 V régulé sont prévus sur la carte. Les pull-ups déjà présents sur les modules ADS1115/DS3231 sont conservés ; la résistance équivalente et la vitesse du bus seront vérifiées à 100 kHz.

### 4.3 Bus OneWire

Les sondes DS18B20 sont montées en multidrop sur un bus commun.

Chaque connecteur de sonde est numéroté :

| Broche | Signal DS18B20 |
|---:|---|
| 1 | GND |
| 2 | DQ |
| 3 | VDD |

Un seul pull-up de **2,7 kΩ vers 3,3 V** est prévu sur DQ, pour rester cohérent avec le schéma ArduiPool existant. Les fils des sondes seront câblés selon cette numérotation, indépendamment de leurs couleurs.

### 4.4 Relais

Affectation des sorties du MCP23017 :

| Sortie MCP23017 | Relais | État inactif |
|---|---|---|
| GPA0 | Filtration | HIGH/off |
| GPA1 | pH | HIGH/off |
| GPA2 | CH | HIGH/off |
| GPA3 | Lumière | HIGH/off |

Chemin électrique :

```text
MCP23017 GPA0..GPA3
    -> TXS0108E A1..A4 (3,3 V)
    -> TXS0108E B1..B4 (VIN_5V)
    -> 74AHCT125 A1..A4 (entrées avec pull-ups 10 kΩ vers VIN_5V)
    -> 74AHCT125 Y1..Y4
    -> module relais IN1..IN4
```

Le TXS0108E est alimenté avec VCCA = 3,3 V, VCCB = VIN_5V et OE relié à VCCA. Les canaux inutilisés A5 à A8 et B5 à B8 sont reliés à GND.

Le 74AHCT125 est alimenté en VIN_5V. Ses quatre entrées OE sont reliées à un nœud `BUF_EN`, avec R12 = 10 kΩ vers GND et C4 = 100 nF vers VIN_5V, pour une temporisation de power-on qui maintient les sorties en haute impédance au reset. Les entrées A1 à A4 ont chacune un pull-up de 10 kΩ vers VIN_5V (R8 à R11). Les sorties Y1 à Y4 ont chacune un pull-up de 10 kΩ vers VIN_5V (R4 à R7), afin que les relais restent à l’état off pendant le reset ou l’initialisation de l’expandeur. Un condensateur C3 = 100 nF est placé entre VIN_5V et GND près du buffer.

Le connecteur vers le module relais existant reproduit ses six connexions DC :

| Broche | Signal |
|---:|---|
| 1 | GND |
| 2 | IN1 |
| 3 | IN2 |
| 4 | IN3 |
| 5 | IN4 |
| 6 | VCC |

Le jumper JD-VCC du module relais reste inchangé. La documentation distinguera :

- utilisation avec VCC et JD-VCC reliés par le jumper existant ;
- utilisation avec une alimentation externe connectée à JD-VCC après retrait du jumper.

Les contacts NO/NC/COM ne sont pas routés sur la carte fille.

### 4.5 Entrées analogiques

Un bornier d’entrées analogiques expose A0 à A3 et GND.

| Entrée ADS1115 | Usage |
|---|---|
| A0 | Réserve |
| A1 | Future acquisition CH |
| A2 | Future acquisition pH |
| A3 | Pression d’eau, canal actuellement utilisé par le firmware |

L’acquisition analogique pH/CH n’est pas implémentée dans le firmware actuel et ne fait pas partie de cette étape matérielle.

## 5. Alimentation et sécurité

- Une entrée 5 V est obligatoire sur l’adaptateur contrôleur.
- Un module régulateur LDO TPS76933EVM-127 fournit le rail logique 3,3 V de la carte fille (100 mA), avec condensateurs d’entrée et de sortie inclus. Le rail d’alimentation des relais reste connecté directement à VIN_5V.
- Une protection contre l’inversion de polarité et un fusible sont prévus sur VIN_5V.
- Le buffer 74AHCT125 utilise VIN_5V avec un découplage C3 = 100 nF vers GND. Son réseau `BUF_EN` utilise R12 = 10 kΩ vers GND et C4 = 100 nF vers VIN_5V pour temporiser l’enable au power-on.
- Les masses des modules et du module relais côté logique sont communes.
- Le module relais reste isolé par ses optocoupleurs lorsque son jumper d’alimentation externe est configuré comme prévu.
- Les tensions secteur connectées aux contacts des relais ne sont pas routées sur la carte fille. Leur installation doit respecter les règles de sécurité électrique applicables.
- Sur le JC2432W328C, le bouton d’alimentation batterie ne doit pas être actionné lorsqu’une batterie n’est pas utilisée, conformément à l’avertissement du fabricant.

## 6. Impact firmware

La compatibilité matérielle ne dispense pas des adaptations suivantes :

1. ajouter un driver MCP23017 et une abstraction des quatre relais ;
2. écrire GPA0 à GPA3 à l’état HIGH dans le latch MCP23017 avant de configurer ces pins en sorties, car le latch resets à 0 ; cela évite d’activer accidentellement les relais au démarrage ;
3. conserver la correspondance filtration/pH/CH/lumière et la logique active LOW du module relais ;
4. ajouter deux profils de pins :
   - ArduiTouch : OneWire 25, SDA 26, SCL 27 ;
   - JC2432W328C : OneWire 16, SDA 21, SCL 22 ;
5. adapter l’afficheur et le tactile au JC2432W328C : ST7789 et tactile capacitif I²C, au lieu d’ILI9341/XPT2046 ;
6. conserver les fonctions métier et les API existantes autant que possible.

Les modifications de firmware seront planifiées et testées séparément après validation du spec.

## 7. Exigences PCB et documentation

Les livrables attendus sont :

- schéma KiCad complet de la carte fille unique ;
- PCB KiCad 2 couches avec empreintes de modules et connecteurs vérifiées ;
- nomenclature des modules et connecteurs ;
- documentation des deux adaptateurs de câbles ;
- documentation du pinout des sondes, de l’ADS1115, du DS3231 et du module relais ;
- procédure de test avant mise sous tension et après assemblage ;
- documentation des profils firmware ArduiTouch et JC2432W328C.

Avant fabrication du PCB, les dimensions et les pinouts des modules physiques choisis seront comparés aux empreintes KiCad. Les révisions du JC2432W328C seront également vérifiées sur la carte réelle.

## 8. Critères de validation

- ERC KiCad sans erreur bloquante sur la nouvelle carte fille.
- DRC KiCad sans erreur bloquante sur le PCB.
- Vérification des adresses I²C `0x20`, `0x48` et `0x68` sans conflit.
- Vérification que tous les relais restent off au reset et au démarrage.
- Lecture des sondes DS18B20 sur le bus OneWire avec les deux profils de pins.
- Lecture de la pression via ADS1115 canal A3.
- Lecture de l’horloge DS3231.
- Commande des quatre relais via le MCP23017, le TXS0108E et le buffer 74AHCT125, sans modification du module relais.
- Mesure du niveau bas et du courant d’entrée des relais avec le buffer 74AHCT125 connecté, et vérification qu’aucun relais ne commute au power-on, au power-down ou au reset du contrôleur.
- Tests séparés sur ArduiTouch et JC2432W328C, avec vérification physique des connecteurs avant chaque première mise sous tension.
