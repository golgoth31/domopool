# Assemblage — Carte fille de communication ArduiPool

> **ÉTAT : NE PAS FABRIQUER NI COMMANDER** tant que tous les gates différés du
> [README](README.md) ne sont pas fermés. Ces instructions décrivent l’assemblage du
> prototype une fois les vérifications physiques préalables effectuées ; elles ne libèrent
> pas les exports de fabrication.

> **DANGER — tension secteur (mains voltage) :** les contacts `NO/NC/COM` du module relais
> peuvent être soumis à la **tension secteur**. Ils ne sont pas routés sur la carte fille. Toute
> intervention sur ces contacts doit être hors tension, par une personne qualifiée, dans un
> boîtier et selon les règles de sécurité électrique applicables. Ne jamais utiliser la
> carte fille comme support de câblage secteur.

> **Avertissement JC2432W328C :** ne pas actionner le bouton d’alimentation batterie lorsque
> aucune batterie n’est utilisée, conformément à l’avertissement du fabricant. Vérifier la
> révision de la carte et ses connecteurs avant de brancher l’adaptateur.

## 1. Avant de souder

1. Utiliser la nomenclature contrôlante
   [`extensionBoard-order-bom.csv`](../../../wiring/ardipool/fabrication/extensionBoard-order-bom.csv)
   et [bom.md](bom.md). Ne pas utiliser l’export brut `extensionBoard-bom.csv` pour commander
   ou assembler : il est marqué **SCHEMATIC EXPORT ONLY — NOT FOR ORDERING OR ASSEMBLY**.
2. Vérifier les pinouts, corps, perçages, orientations et keep-outs des modules physiques
   contre les empreintes KiCad. Cette vérification comprend notamment le Qoroos ADS1115, le
   MCP23017 Adafruit `5346`, le DS3231 Adafruit `3013`, le TPS76933EVM-127, les clips de
   fusible Littelfuse `111501`, le support DIP-14 et les borniers. Vérifier également le style
   et la longueur exacts des barrettes.
3. Pour le JC2432W328C, confirmer que CON2 expose IO21/IO22 et que GPIO16 est disponible sur
   CON1. Ne brancher qu’**un seul adaptateur contrôleur à la fois**.
4. Identifier les repères broche 1 sur le PCB, les modules et les connecteurs. Travailler hors
   tension et décharger les condensateurs avant toute reprise de soudure.

## 2. Soudure des barrettes et connecteurs

Souder les connecteurs sur la carte avec les modules débranchés, en respectant le pas de
2,54 mm, le repère broche 1 et l’orientation de la sérigraphie. Contrôler l’absence de ponts
de soudure et la continuité de chaque broche avant d’insérer les modules.

| Repère carte | Connecteur / module | Instruction d’assemblage |
|---|---|---|
| J1 | Interface universelle contrôleur, 1×5 | Barrette mâle 1×5 pas 2,54 mm ; broches 1–5 = GND, VIN_5V, SDA, SCL, DQ. Confirmer le type avec le jeu Dupont Adafruit `1954`. |
| J2 | Régulateur TPS76933EVM-127, 1×3 | Barrette 1×3 ; broches carte 1 = VIN_5V, 2 = GND, 3 = 3V3. Ne pas confondre avec les bornes J1/J2/J3 du module TI. |
| J3 | MCP23017 Adafruit `5346` | Barrettes du module selon la nomenclature contrôlante (26 broches logiques ; pads JP7/JP8 optionnels). Vérifier le nombre et la position contre le module réel. I²C uniquement par JP5. |
| J6 | ADS1115 Qoroos 10 broches | Barrette 1×10 ; vérifier l’ordre physique des broches et le corps du module avant insertion. |
| J7 | DS3231 Adafruit `3013`, 1×8 | Barrette 1×8 ; vérifier la position du connecteur et l’encombrement du support de pile. Aucun module ZS-042 de substitution. |
| J8–J10 | Trois borniers sondes Adafruit `2136`, 3 broches | Un bornier par sonde ; broches 1–3 = GND, DQ, VDD. |
| J11 | Bornier analogique Adafruit `2139`, 5 broches | Broches 1–5 = A0, A1, A2, A3, GND. |
| J12 | Bornier relais Adafruit `2135`, 6 broches | Broches 1–6 = GND, IN1, IN2, IN3, IN4, VCC. Vérifier l’entrée des câbles et les keep-outs mécaniques. |

Les circuits intégrés des modules prêts à l’emploi ne sont pas soudés directement sur la carte
fille. Les barrettes et supports sont soudés sur le PCB ou sur le module selon le montage
retenu dans la nomenclature contrôlante, sans modifier le câblage électrique défini par le
schéma.

## 3. Composants passifs, fusible et diode

- Installer **R1 = 2.7 kΩ** (pull-up OneWire DQ vers 3V3), **R2/R3 = 4.7 kΩ** (pull-ups
  SDA/SCL vers 3V3) et **R8–R11 = 10 kΩ** (quatre résistances vers VIN_5V, seuls pull-ups des
  entrées GPA0–GPA3 du pilotage des relais).
- Installer C1 = **100 nF** et C3 = **100 nF** ; C3 doit être placé au plus près de U1 entre
  VIN_5V et GND. Installer C2 = **10 µF** sur 3V3 en respectant sa polarité d’électrolytique.
- F1 reçoit **un fusible Littelfuse `0217001.MXP`, 1 A rapide, 5×20 mm**, maintenu par
  **deux clips Littelfuse `111501`** sur la seule empreinte F1. Le fusible n’a pas de polarité ;
  vérifier néanmoins le bon ajustement des clips et le perçage avant assemblage.
- D1 est une diode Schottky **onsemi `1N5817G`**, DO-41, montée en série entre F1 et le rail
  protégé. Respecter impérativement la polarité : **anode (broche 2 du symbole) vers F1** ;
  **cathode (broche 1 du symbole, repère/bande du boîtier) vers `VIN_5V`**. Une diode inversée
  empêche le fonctionnement normal et doit être corrigée avant toute mise sous tension.

## 4. Régulateur TPS76933EVM-127 — orientation

Le module LDO fournit le rail logique **3V3, 100 mA maximum**, avec ses condensateurs inclus.
L’orientation se fait par les fonctions des bornes, pas par la seule position du module :

| Borne du module TI | Fonction module | Connexion sur la carte fille |
|---|---|---|
| `J1 IN` | Entrée 3–6 V | `VIN_5V` protégé, broche 1 de J2 carte |
| `J2 GND` | Masse | `GND`, broche 2 de J2 carte |
| `J3 OUT` | Sortie 3,3 V | `3V3`, broche 3 de J2 carte |

Ne pas inverser IN, GND et OUT. Le montage vertical est l’hypothèse d’empreinte ; vérifier le
corps, l’épaisseur, les clips et le sens réel du module avant soudure. EN est déjà activé sur
le module ; la documentation SLVU024 ne prévoit pas de J4 ni de JP1 à câbler ici. Conserver C1
et C2 sur 3V3 et faire vérifier la stabilité de l’ensemble ainsi que le courant de charge avec
les modules réels.

## 5. ADS1115 — ADDR et entrées analogiques

1. Insérer le module Qoroos ADS1115 10 broches sur J6 dans le sens validé lors de la
   vérification physique.
2. Relier VDD au **3V3 régulé**, GND à la masse, et SCL/SDA au bus I²C 3V3. A0–A3 sont reliés
   au bornier J11 selon [wiring.md](wiring.md).
3. Laisser **ADDR ouvert**, sans fil ni jumper ajouté, pour conserver l’adresse par défaut
   **`0x48`**. Cette instruction suppose que le module possède bien son pull-down ADDR :
   **vérifier ce pull-down sur le module physique avant la mise sous tension**. Ne pas
   conclure que l’adresse est `0x48` sur la seule base du schéma.
4. Laisser ALERT non connecté. Ne pas modifier ADDR pour « essayer » une autre adresse sans
   révision du schéma, de la nomenclature et des tests.

## 6. MCP23017 Adafruit `5346` — alimentation, JP5 et adresse

1. Insérer le breakout Adafruit MCP23017 STEMMA QT/Qwiic **`5346`** sur J3 dans le sens
   validé. Alimenter sa broche **VCC par le 3V3 régulé**, et non par VIN_5V : les niveaux I²C
   suivent VCC.
2. Câbler **uniquement JP5** pour l’interface I²C de la carte fille :

   | JP5 | Connexion |
   |---:|---|
   | 1 | VCC → **3V3 régulé** |
   | 2 | GND → GND |
   | 3 | SCL → SCL |
   | 4 | SDA → SDA |
   | 5 | RESET → non connecté sur la carte fille |

   Ne pas utiliser les connecteurs STEMMA QT/Qwiic du module comme pads de la carte fille.
3. RESET est laissé non connecté côté carte ; **vérifier que le pull-up RESET du module
   physique le maintient à l’état haut**. Ne pas le relier au reset du contrôleur sans
   modification conçue et validée.
4. Laisser les jumpers d’adresse **A0, A1 et A2 ouverts** (broches logiques 8, 9 et 10), sans
   soudure de jumper, pour conserver l’adresse par défaut **`0x20`**. INTA/INTB sont inutilisés ;
   GPA4–GPA7 et GPB0–GPB7 restent disponibles.

## 7. DS3231 et pile

- Utiliser uniquement le breakout **Adafruit DS3231 Precision RTC `3013`** sur J7, alimenté en
  **3V3**, avec SCL/SDA sur le bus I²C. Son adresse est **`0x68`**.
- Installer une pile **CR1220 3 V** dans le support déjà présent sur le module Adafruit `3013`,
  hors tension et en respectant la polarité indiquée par le fabricant. Ne pas utiliser une
  CR2032 à la place. Ne pas ajouter un second porte-pile sur la carte fille et ne pas câbler une
  seconde pile en parallèle sur BAT ; J7 broche 5 (BAT) reste non connecté sur le PCB.
- Le module **ZS-042 générique n’est pas supporté** par cette révision de PCB : son connecteur
  diffère de J7. Ne pas le substituer sans redessiner l’empreinte et refaire les validations.
- Les broches 32K, SQW et RST restent inutilisées. L’EEPROM AT24C32 éventuellement présente sur
  le module n’est pas utilisée par le firmware actuel.

## 8. Buffer U1 dans son support DIP-14

### U1 — support d’abord, circuit intégré ensuite

1. **Souder le support DIP-14 sur le PCB à l’emplacement U1**, en alignant son repère broche 1
   avec celui du PCB.
2. Insérer ensuite le **TI `SN74HCT125N`** dans ce support, hors tension, en alignant l’encoche
   et le repère broche 1 du boîtier avec ceux du support. **Ne jamais souder U1 directement sur
   la carte fille.**
3. Vérifier que VCC (broche 14) est sur `VIN_5V` dans la plage **4.5–5.5 V**, GND (broche 7)
   sur la masse, et que les quatre OE (broches 1, 4, 10 et 13) sont reliés directement à GND.
   Installer C3 = 100 nF au plus près de U1. Les entrées sont GPA0–GPA3 sur les broches 2, 5,
   9 et 12, avec **R8–R11 = 10 kΩ** vers `VIN_5V` comme seuls pull-ups du pilotage. Les sorties
   sont IN1–IN4 sur les broches 3, 6, 8 et 11, reliées directement à J12 sans pull-up de sortie.
4. Vérifier l’annotation du support et du repère broche 1 sur le PCB. Si le symbole KiCad est
   rafraîchi, préserver `Value = SN74HCT125N` et le datasheet
   `https://www.ti.com/lit/ds/symlink/sn74hct125.pdf`, puis revérifier l’ERC et la nomenclature.

Les relais restent **active LOW**, avec l’état inactif HIGH/off. R8–R11 maintiennent les entrées
de U1 à l’état haut pendant un reset ou une haute impédance du MCP23017 ; cela ne dispense pas
des mesures **≤ 6 mA par canal** ni des preuves d’absence de commutation aux resets et
transitions d’alimentation exigées par [testing.md](testing.md).

## 9. Module relais existant et configuration JD-VCC

Le module **4 relais AZ-Delivery** n’est pas modifié. Relier son interface DC à J12 selon le
tableau GND/IN1/IN2/IN3/IN4/VCC de [wiring.md](wiring.md). Les contacts NO/NC/COM restent sur
le module relais et ne sont pas reportés sur la carte fille.

Configurer le jumper `JD-VCC` hors tension selon l’un des deux cas suivants :

1. **Jumper existant en place :** VCC et JD-VCC sont reliés par le jumper du module ; le module
   relais utilise l’alimentation fournie par J12 broche 6 (`VIN_5V`) selon sa configuration
   d’origine.
2. **Alimentation externe sur JD-VCC :** retirer le jumper, puis connecter une alimentation
   externe appropriée au module relais sur JD-VCC. Conserver les connexions logiques requises
   par le module et respecter ses règles de masse/isolation ; ne pas improviser une commune de
   masse ou une tension. Le module reste isolé par ses optocoupleurs lorsque cette configuration
   externe est mise en œuvre comme prévu.

Ne pas déplacer le jumper sous tension. Quelle que soit la configuration, **la tension secteur
présente aux contacts des relais n’est pas routée sur la carte fille** et doit être traitée
selon les règles de sécurité applicables.

## 10. Contrôle final avant mise sous tension

- [ ] Un seul adaptateur contrôleur est branché, et sa révision/connexion a été vérifiée.
- [ ] Tous les repères broche 1, orientations de modules et soudures ont été inspectés.
- [ ] D1, C2 et la pile CR1220 respectent leur polarité ; F1 et ses deux clips sont corrects.
- [ ] Le régulateur est orienté IN/GND/OUT selon le tableau ci-dessus.
- [ ] MCP23017 VCC est sur 3V3 régulé, I²C uniquement sur JP5, A0/A1/A2 ouverts (`0x20`).
- [ ] ADS1115 ADDR est ouvert (`0x48`) et son pull-down physique a été vérifié.
- [ ] U1 est un `SN74HCT125N` inséré dans le support DIP-14 soudé sur le PCB, jamais soudé
   directement ; les quatre OE sont à GND, C3 est présent et R8–R11 sont les seuls pull-ups
   du pilotage des relais.
- [ ] Le module relais et JD-VCC sont configurés hors tension ; les contacts secteur sont hors
   tension et sécurisés.
- [ ] Les mesures et contrôles de [testing.md](testing.md) peuvent être réalisés ; aucun gate
   de fabrication n’est considéré fermé sans preuve enregistrée.
