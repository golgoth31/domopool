# Carte fille de communication ArduiPool

> **ÉTAT : DOCUMENTATION DE TRAVAIL — NE PAS FABRIQUER NI COMMANDER.**
> La fabrication et la commande du PCB et des composants restent bloquées tant que
> tous les gates différés listés ci-dessous ne sont pas fermés et documentés. Les
> fichiers de fabrication sont des exports de travail, pas une autorisation de production.

## Objet

Cette carte fille unique de communication pour Domopool regroupe les périphériques
externes sans redessiner le contrôleur ni le module de relais :

- les sondes de température **DS18B20** existantes, sur un bus OneWire commun ;
- un module **ADS1115** pour la pression d’eau et les futures entrées analogiques ;
- un module **DS3231** pour l’horloge temps réel ;
- quatre commandes pour le **module 4 relais existant, sans modification**.

Les relais sont pilotés par un expandeur GPIO I²C, ce qui évite de mobiliser quatre
GPIO dédiés sur le contrôleur. La carte principale ArduiTouch, le contrôleur et le
module 4 relais ne sont pas redessinés dans cette étape.

## Contrôleurs supportés

1. la carte **ArduiTouch** existante, ou un module ESP32 équivalent compatible ;
2. le module **DIYmalls/Guition JC2432W328C**.

Les deux contrôleurs utilisent des adaptateurs de câbles distincts vers la même
interface universelle à cinq broches. **Un seul adaptateur contrôleur est connecté à la
fois.** Ne jamais brancher les deux adaptateurs simultanément.

Pour le JC2432W328C, la révision physique doit être vérifiée avant câblage : le profil
retenu suppose que CON2 expose bien IO21/IO22 et que GPIO16 est disponible sur CON1.
Certaines révisions utilisent GPIO21 pour le rétroéclairage ou ont des connecteurs
différents.

## Module relais inchangé

Le module **4 relais AZ-Delivery** existant conserve ses entrées `IN1` à `IN4` et ses
contacts `NO/NC/COM`. Seules les six connexions DC sont reprises sur le bornier J12 de
la carte fille ; les contacts de puissance ne sont pas routés sur celle-ci. La logique
reste **active LOW**, avec l’état inactif **HIGH/off**.

Le jumper `JD-VCC` du module relais est documenté dans
[assembly.md](assembly.md) : VCC et JD-VCC reliés par le jumper existant, ou alimentation
externe sur JD-VCC après retrait du jumper. Dans les deux cas, le module relais lui-même
n’est pas modifié.

## Modules et fonctions

| Bloc | Module / composant retenu | Rôle |
|---|---|---|
| Relais | breakout Adafruit MCP23017 STEMMA QT/Qwiic `5346`, adresse `0x20` | Quatre sorties GPA0 à GPA3 pour les relais ; GPA4 à GPA7 et GPB0 à GPB7 disponibles |
| Pilotage relais | buffer **74HCT125 DIP-14**, TI `SN74HCT125N`, monté dans un support DIP-14 | Buffer non inverseur entre GPA0–GPA3 et J12 pour les entrées actives LOW des relais |
| Pression / analogique | module **ADS1115 Qoroos 10 broches**, adresse par défaut `0x48` | Quatre entrées analogiques ; pression sur A3 |
| Horloge | breakout **Adafruit DS3231 Precision RTC `3013` avec CR1220** | RTC I²C, adresse `0x68` ; seule cette version est supportée par cette révision de PCB |
| Température | sondes **DS18B20** existantes | Bus OneWire commun, pull-up unique de 2,7 kΩ vers 3V3 |
| Alimentation logique | module régulateur LDO **TPS76933EVM-127**, condensateurs inclus | Rail logique **3V3** depuis le 5 V disponible, 100 mA maximum |
| Relais existants | module **4 relais AZ-Delivery** | Contacts NO/NC/COM et entrées IN1 à IN4 inchangés |

Les circuits intégrés des modules ne sont pas soudés directement sur la carte fille.
La chaîne de commande est **MCP23017 → 74HCT125 → J12**. Le buffer U1 `SN74HCT125N`,
alimenté en **4.5–5.5 V**, est inséré dans son support DIP-14 plutôt que soudé directement
sur le PCB. R8–R11 sont les seuls pull-ups du pilotage des relais et C3 est conservé.

## Documentation et fichiers sources

| Livrable | Lien |
|---|---|
| Câblage, connecteurs et profils de pins | [wiring.md](wiring.md) |
| Assemblage et précautions | [assembly.md](assembly.md) |
| Procédures de test et mesures | [testing.md](testing.md) |
| Nomenclature des modules et connecteurs | [bom.md](bom.md) |
| Schéma KiCad validé | [`wiring/ardipool/extensionBoard.kicad_sch`](../../../wiring/ardipool/extensionBoard.kicad_sch) |
| PCB KiCad deux couches | [`wiring/ardipool/extensionBoard.kicad_pcb`](../../../wiring/ardipool/extensionBoard.kicad_pcb) |
| Nomenclature de commande et d’assemblage contrôlante | [`extensionBoard-order-bom.csv`](../../../wiring/ardipool/fabrication/extensionBoard-order-bom.csv) |
| Export schématique brut — ne pas commander | [`extensionBoard-bom.csv`](../../../wiring/ardipool/fabrication/extensionBoard-bom.csv) |
| Notes et fichiers de fabrication | [`extensionBoard-readme.md`](../../../wiring/ardipool/fabrication/extensionBoard-readme.md) |
| Archive Gerbers et perçage | [`extensionBoard-gerbers.zip`](../../../wiring/ardipool/fabrication/extensionBoard-gerbers.zip) |
| Fichier Excellon de perçage | [`extensionBoard.drl`](../../../wiring/ardipool/fabrication/extensionBoard-drill/extensionBoard.drl) |
| Spécification de conception | [design.md](../../superpowers/specs/2026-12-28-ardipool-communication-board-design.md) |

`extensionBoard-bom.csv` est uniquement un export du schéma
(**SCHEMATIC EXPORT ONLY — NOT FOR ORDERING OR ASSEMBLY**). Pour commander ou assembler,
la référence est `extensionBoard-order-bom.csv`, après levée de tous les gates.

## Exigences firmware — plan séparé

Les profils de pins requis sont détaillés dans [wiring.md](wiring.md) :

- **ArduiTouch** : OneWire GPIO25, SDA GPIO26, SCL GPIO27 ;
- **JC2432W328C** : OneWire GPIO16, SDA GPIO21, SCL GPIO22.

Le JC2432W328C utilise un afficheur **ST7789** et un tactile capacitif
**CST820/CST816 selon la révision**, au lieu de l’ILI9341/XPT2046 de l’ArduiTouch. Le
tactile capacitif utilise son propre bus I²C sur GPIO32/33, à l’adresse `0x15`, et ne
doit pas être connecté au bus I²C de la carte fille.

Les modifications de firmware — driver MCP23017, initialisation des relais, deux profils
de pins et adaptation ST7789/CST820 — sont traitées dans un **plan firmware séparé**.
Elles ne sont **pas silencieusement supposées fonctionner** : tant que ce plan et ses
tests ne sont pas validés, les profils ci-dessus sont des exigences de câblage et de
test, pas une déclaration de compatibilité logicielle acquise.

## Gates différés et blocage de fabrication

Tous les points suivants sont **ouverts** tant qu’une vérification ou une mesure n’a pas
été enregistrée. Aucun ne doit être présumé fermé. La liste complète et les critères de
libération sont également repris dans le
[readme de fabrication](../../../wiring/ardipool/fabrication/extensionBoard-readme.md).

1. **Pinouts, corps et perçages physiques des modules** : comparer les empreintes KiCad
   aux pièces réelles pour le Qoroos ADS1115, le MCP23017 Adafruit `5346`, le DS3231 Adafruit
   `3013`, le TPS76933EVM-127, les clips Littelfuse `111501`, le support DIP-14 U1, D1,
   C1/C2/C3 et les borniers. Vérifier aussi le style et la longueur exacts des barrettes de
   modules et la révision physique du JC2432W328C.
2. **ADS1115 ADDR** : vérifier le pull-down physique de la broche ADDR du module Qoroos ;
   l’adresse `0x48` avec ADDR laissé ouvert n’est pas acquise sans ce contrôle.
3. **MCP23017 RESET** : vérifier le pull-up RESET du module Adafruit `5346` ; RESET est
   laissé non connecté sur la carte fille et doit rester à l’état haut par le réseau du
   module.
4. **Niveaux d’entrée U1 et pull-ups** : vérifier **R8–R11 = 10 kΩ** comme seuls pull-ups du
   pilotage, les niveaux sur GPA0–GPA3 aux broches 2, 5, 9 et 12 (**LOW ≤ 0.8 V** et
   **HIGH ≥ 2.0 V**), et l’absence de pull-up sur les sorties `IN1`–`IN4`.
5. **Régulateur et protection** : vérifier l’orientation et le corps du
   TPS76933EVM-127, la stabilité de sa capacité de sortie, le courant 3V3 avec les modules
   réels, et le perçage des clips `111501` (1,05 mm actuel contre environ 1,17 mm recommandé).
6. **Bornier relais J12** : vérifier la géométrie mécanique d’entrée des câbles et les
   keep-outs par rapport au bornier Adafruit `2135` réel.
7. **Symbole 74HCT125** : si le symbole est rafraîchi, préserver la surcharge
   `Value = SN74HCT125N` et le datasheet
   `https://www.ti.com/lit/ds/symlink/sn74hct125.pdf`, puis revérifier ERC et nomenclature.
8. **Mesures d’alimentation** : mesurer `VIN_5V` à **U1 broche 14 sous charge des relais** et
   vérifier qu’il reste dans la plage **4.5–5.5 V**, ainsi que VCC du module relais sur J12.6
   après D1.
9. **Courant des relais** : mesurer chaque canal au nœud sortie U1/J12 sur `IN1`–`IN4`, sans
   branche de pull-up de sortie, au pire cas de `VIN_5V`, confirmer **≤ 6 mA par entrée** et
   enregistrer la marge mesurée.
10. **Transitions d’alimentation et reset** : prouver sur prototype qu’**aucun relais ne
    commute** à la mise sous tension, à la coupure d’alimentation ou au reset du contrôleur
    ou du MCP23017.
11. **Bus I²C** : vérifier la capacité de ligne, le temps de montée à **100 kHz**, le retour
    de masse et l’absence de conflit d’adresses `0x20`, `0x48` et `0x68`. La résistance
    équivalente attendue est d’environ **1,95 kΩ** avec R2/R3 et les pull-ups des modules ;
    elle reste à mesurer/vérifier.
12. **Annotations des connecteurs** : vérifier les étiquettes de fonctions des broches de
    J1, J8–J12 et des interfaces modules ; reporter toute correction de sérigraphie et
    régénérer les Gerbers si nécessaire.
13. **Annotation du support U1** : identifier clairement le support DIP-14, son repère
    broche 1 et le sens de montage de U1.
14. **Stackup / poids de cuivre** : faire confirmer par écrit l’épaisseur 1,6 mm, le
    stratifié deux couches FR-4, le poids de cuivre de **1 oz (35 µm) par face** et la
    finition de surface. Ces valeurs sont des hypothèses de travail, pas des intentions de
    production établies par le `.kicad_pcb` ou le `.gbrjob`.

**Tant que chaque gate n’est pas fermé avec une preuve, la fabrication et la commande
restent bloquées.**
