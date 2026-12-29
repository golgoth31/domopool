# Fichiers de fabrication — Carte fille de communication ArduiPool

> **ÉTAT : NE PAS FABRIQUER NI COMMANDER CE PCB.**
> Plusieurs points de vérification physique et de mesure sur prototype restent ouverts
> (voir la section « Conditions préalables à la fabrication »). Les fichiers présents
> dans ce dossier sont des exports de travail destinés à être régénérés une fois ces
> conditions levées.

## Contenu du dossier

| Fichier | Description |
|---|---|
| `extensionBoard-gerbers.zip` | Archive des Gerbers (`extensionBoard-gerbers/`) et du fichier de perçage Excellon (`extensionBoard-drill/extensionBoard.drl`). |
| `extensionBoard-bom.csv` | **SCHEMATIC EXPORT ONLY — NOT FOR ORDERING OR ASSEMBLY.** Export brut et non modifié de `wiring/ardipool/extensionBoard.kicad_sch` par `kicad-cli sch export bom --format-preset CSV`. À utiliser uniquement pour le contrôle croisé du schéma. |
| `extensionBoard-order-bom.csv` | **Nomenclature de commande et d'assemblage de référence (contrôlante).** Contient les valeurs commandables des connecteurs, les quantités correctes et les articles hors schéma (pile, support, câblage Dupont, barrettes de modules, visserie M3). |
| `extensionBoard-readme.md` | Ce document : paramètres PCB, rapprochement des nomenclatures et conditions préalables à la fabrication. |

Les fichiers source sont `wiring/ardipool/extensionBoard.kicad_sch` et
`wiring/ardipool/extensionBoard.kicad_pcb`. La référence de commande des modules est
`docs/hardware/ardipool-communication-board/bom.md`.

## Paramètres PCB à commander

| Paramètre | Valeur |
|---|---|
| Dimensions du contour | 150 × 100 mm (`Edge.Cuts`) |
| Épaisseur de carte | 1,6 mm (valeur portée par le PCB, à confirmer explicitement) |
| Nombre de couches | 2 couches cuivre : `F.Cu` (dessus) et `B.Cu` (dessous) |
| Pile (stackup) | **Hypothèse à confirmer :** deux couches signal de 35 µm (1 oz) de cuivre, substrat FR-4 standard ; aucune contrainte d'impédance contrôlée |
| Masques et sérigraphie | Masque de soudure et sérigraphie sur les deux faces ; vias tentés côté avant et arrière (réglage KiCad) |
| Finition de surface | Finition standard sans plomb (ex. HASL sans plomb) au choix du fabricant ; le fichier de job KiCad n'impose pas de finition |
| Trous de fixation | 4 × M3 : perçage non métallisé (NPTH) de 3,2 mm sans bague d'annulaire, aux coins (5, 5), (145, 5), (5, 95) et (145, 95) mm |
| Perçages traversants | Trous PTH de composants et de modules ; voir `extensionBoard.drl` (outils de 0,4 à 2,5 mm) |
| Finition / taux de remplissage | Zone de masse `B.Cu` remplie ; aucune carte à découper, pas de panélisation demandée |

**Hypothèse de pile et de poids cuivre.** Le fichier `.kicad_pcb` ne contient pas de bloc
`stackup` détaillé, et le fichier `extensionBoard-job.gbrjob` généré par KiCad ne définit
que des valeurs par défaut (`BoardThickness 1.6`, `Finish None`). Ces fichiers
n'établissent donc pas une intention de production. Le poids de cuivre de 1 oz (35 µm) par
face est une **hypothèse de travail à confirmer explicitement** avec le fabricant et le
donneur d'ordre ; la confirmation du stackup et du poids cuivre est une condition
préalable à la libération (voir gate 7).

## Nomenclatures et rapprochement avec `bom.md`

### Export schématique brut — ne pas commander

`extensionBoard-bom.csv` est l'export KiCad brut, conservé **inchangé** :

- il contient 29 lignes de symboles (29 unités, aucune ligne DNP) avec les colonnes
  `Refs`, `Value`, `Footprint`, `Qty`, `DNP` ;
- ses valeurs sont des valeurs de symboles, pas des références de commande : par exemple
  J8–J10 valent `DS18B20` (et non des borniers Adafruit 2136), J11 vaut `Analog` (et non
  un bornier Adafruit 2139), J12 vaut `Relay` (et non un bornier Adafruit 2135), et F1
  porte une seule ligne pour le fusible et ses deux clips ;
- il omet les articles qui ne sont pas des symboles du schéma (pile CR1220, support DIP-14,
  câbles Dupont, barrettes/supports de modules, visserie M3).

**Cet export est marqué `SCHEMATIC EXPORT ONLY — NOT FOR ORDERING OR ASSEMBLY`. Il ne doit
servir ni à commander ni à assembler la carte.**

### Nomenclature de commande contrôlante

`extensionBoard-order-bom.csv` est la **nomenclature de référence pour la commande et
l'assemblage**. Ses colonnes sont `Item`, `Category`, `Refs`, `Qty`,
`Orderable part / value`, `Footprint`, `Link`, `Order / assembly notes`. Elle réconcilie
toutes les lignes de `docs/hardware/ardipool-communication-board/bom.md` :

| Ligne de `bom.md` | Réf. | Qté | Valeur / référence commandable | Empreinte(s) PCB |
|---|---|---:|---|---|
| ADS1115 | J6 | 1 | Qoroos ADS1115 4 canaux 10 broches (ASIN `B0DP43DDZG`) | `communicationModules:ADS1115_1x10` |
| Expandeur relais | J3 | 1 | Adafruit MCP23017 5346 | `communicationModules:MCP23017_5346` |
| Translation de niveau | J4, J5 | 1 | SparkFun BOB-19626 TXS0108E (un seul module, deux rangées) | `communicationModules:TXS0108E_A_1x11` + `communicationModules:TXS0108E_B_1x10` |
| Buffer relais | U1 | 1 | TI SN74HC125N, 74HC125 non inverseur, DIP-14 | `Package_DIP:DIP-14_W7.62mm` |
| RTC | J7 | 1 | Adafruit DS3231 Precision RTC Breakout 3013 | `communicationModules:DS3231_1x08` |
| Régulateur 3,3 V | J2 | 1 | TI TPS76933EVM-127, module LDO 3,3 V / 100 mA | `communicationModules:TPS76933EVM_127` |
| Connecteur sondes | J8, J9, J10 | 3 | Adafruit 2136, bornier à vis 3 broches pas 2,54 mm | `communicationModules:Probe_1x03` |
| Connecteur relais | J12 | 1 | Adafruit 2135, bornier à vis 6 broches pas 2,54 mm | `communicationModules:Relay_1x06` |
| Connecteur analogique | J11 | 1 | Adafruit 2139, bornier à vis 5 broches pas 2,54 mm | `communicationModules:Analog_1x05` |
| Pile RTC | J7 | 1 | CR1220 3 V (Adafruit 380), article hors PCB | `N/A` |
| Fusible | F1 | 1 | Littelfuse 0217001.MXP, 1 A rapide, 5×20 mm | `Fuse:Fuseholder_Clip-5x20mm_Littelfuse_111_Inline_P20.00x5.00mm_D1.05mm_Horizontal` |
| Porte-fusible | F1 | 2 | Littelfuse 111501, clip 5×20 mm série 111 | même empreinte F1 (les deux clips y sont représentés) |
| Diode anti-inversion | D1 | 1 | onsemi 1N5817G, Schottky 1 A DO-41 traversante | `Diode_THT:D_DO-41_SOD81_P10.16mm_Horizontal` |
| Condensateurs C1 et C3 | C1, C3 | 2 | 100 nF, 50 V, X7R, céramique disque, pas 5,00 mm | `Capacitor_THT:C_Disc_D5.0mm_W2.5mm_P5.00mm` |
| Condensateur C2 | C2 | 1 | 10 µF, 25 V, électrolytique radial, D5 mm, pas 2,00 mm | `Capacitor_THT:CP_Radial_D5.0mm_P2.00mm` |
| Résistance 2,7 kΩ | R1 | 1 | 2,7 kΩ, 1/4 W, 5 %, axiale | `Resistor_THT:R_Axial_DIN0207_L6.3mm_D2.5mm_P10.16mm_Horizontal` |
| Résistances 4,7 kΩ | R2, R3 | 2 | 4,7 kΩ, 1/4 W, 5 %, axiale | même empreinte axiale |
| Résistances 10 kΩ | R4, R5, R6, R7, R8, R9, R10, R11 | 8 | 10 kΩ, 1/4 W, 5 %, axiale | même empreinte axiale |
| Connecteurs Dupont | J1 (câblage) | 1 jeu | Adafruit 1954, câbles Dupont femelle/mâle pas 2,54 mm | `N/A` (câblage) |
| Support U1 | U1 | 1 | Support DIP-14, pas 2,54 mm, largeur 7,62 mm | `Package_DIP:DIP-14_W7.62mm` (support soudé sur le PCB à l'emplacement U1, hors nomenclature schéma) |

Articles supplémentaires de la nomenclature de commande, nécessaires à l'assemblage mais
absents du schéma :

| Article | Réf. | Qté | Valeur / référence commandable | Note |
|---|---|---:|---|---|
| Interface contrôleur | J1 | 1 | Barrette mâle 1×5 pas 2,54 mm | Interface universelle GND/VIN_5V/SDA/SCL/DQ ; type à confirmer avec le jeu Dupont. |
| Barrette module régulateur | J2 | 1 | Barrette mâle 1×3 pas 2,54 mm | Pour le TPS76933EVM-127. |
| Barrettes module MCP23017 | J3 | 1 jeu | Barrettes mâles 2,54 mm : 2×1×5 + 2×1×8 (26 broches ; 16 pads GND optionnels JP7/JP8) | Vérifier le nombre et la position exacts contre le module physique. |
| Barrettes module TXS0108E | J4, J5 | 1 jeu | Barrettes mâles 2,54 mm : 1×11 + 1×10 (21 broches) | Deux rangées du même breakout. |
| Barrette module ADS1115 | J6 | 1 | Barrette mâle 1×10 pas 2,54 mm | Pour le module Qoroos. |
| Barrette module DS3231 | J7 | 1 | Barrette mâle 1×8 pas 2,54 mm | Pour le breakout Adafruit 3013. |
| Visserie M3 | MH1, MH2, MH3, MH4 | 4 | Vis + écrou ou entretoise M3 | Pour les 4 trous NPTH de 3,2 mm (`MountingHole_3.2mm_M3`), exclus de la nomenclature schéma. |

Notes de rapprochement :

- Le breakout TXS0108E unique (1 module SparkFun BOB-19626) est représenté sur le PCB par
  deux empreintes de connecteur, J4 (rangée A, 11 broches) et J5 (rangée B, 10 broches).
- F1 correspond à **1 fusible Littelfuse 0217001.MXP + 2 clips Littelfuse 111501** pour une
  seule empreinte PCB ; la nomenclature de commande sépare ces deux lignes (quantités 1
  et 2).
- J8–J10 sont trois borniers Adafruit 2136 distincts (un par sonde) ; J11 est un bornier
  Adafruit 2139 ; J12 est un bornier Adafruit 2135.
- Le support DIP-14 est soudé sur le PCB à l'emplacement U1, puis U1 (SN74HC125N) est
  inséré dans ce support ; le support est une ligne `Order-only` de la nomenclature de
  commande. U1 ne doit jamais être soudé directement sur la carte.
- Les quantités de résistances et condensateurs de `bom.md` sont respectées : 1 × 2,7 kΩ
  (R1), 2 × 4,7 kΩ (R2–R3), 8 × 10 kΩ (R4–R11), 2 × 100 nF (C1, C3), 1 × 10 µF (C2).
- La pile CR1220, le support DIP-14, le jeu Dupont Adafruit 1954, les barrettes de modules
  et la visserie M3 sont des lignes `Order-only` de `extensionBoard-order-bom.csv`.

## Conditions préalables à la fabrication (gates différées)

**La fabrication et la commande du PCB et des composants doivent attendre que toutes les
conditions ci-dessous soient fermées et documentées.** Chaque point est considéré comme
ouvert tant qu'une vérification ou mesure n'a pas été enregistrée ; aucun point ne doit être
présumé fermé. Les fichiers exportés ici ne sont pas libérés pour production.

1. **Vérification physique des modules, empreintes et perçages avant commande** :
   - **MCP23017 Adafruit 5346 (J3)** : vérifier le pinout physique, le corps
     43,18 × 17,78 mm, les 42 trous d'en-tête (perçages 1,0 mm / pads 1,778 mm), les
     4 trous de montage de 2,5 mm, l'absence des connecteurs STEMMA QT sur l'empreinte
     carte fille, l'I²C uniquement par JP5 et laisser A0/A1/A2 ouverts (`0x20`).
     **Vérifier également le pull-up RESET du module physique** (RESET est laissé non
     connecté sur la carte fille et doit rester haut via le réseau du module).
   - **ADS1115 Qoroos** : pinout physique des 10 broches, ordre, profondeur/corps du module
     (non vérifiés), perçage, et confirmation du pull-down de la broche ADDR pour l'adresse
     `0x48`.
   - **TXS0108E SparkFun BOB-19626** : dimensions du corps 27,94 × 12,70 mm, entraxe des
     deux rangées 10,16 mm, décalage de 2,54 mm de la broche 1 côté B, perçages de 1,016 mm
     et sens de montage.
   - **DS3231 Adafruit 3013** : encombrement du support de pile/corps 23 × 17,6 mm et
     position du connecteur ; aucun substitut ZS-042 sans redessiner l'empreinte J7.
   - **TPS76933EVM-127** : pinout et repères physiques J1 IN / J2 GND / J3 OUT, épaisseur,
     orientation, stabilité de la capacité de sortie et courant disponible sur 3V3 avec les
     modules réels.
   - **Clips porte-fusible Littelfuse 111501** : perçage actuel de l'empreinte à 1,05 mm à
     comparer au diamètre recommandé par Littelfuse (environ 1,17 mm) et à l'ajustement
     réel des clips ; ajuster l'empreinte et régénérer les Gerbers si nécessaire.
   - **Support DIP-14 U1** et condensateur C3 : empreinte, orientation et perçage à vérifier
     contre les pièces achetées ; le support DIP-14 est soudé sur le PCB à l'emplacement U1,
     puis U1 (SN74HC125N) est inséré dans ce support, jamais soudé directement sur la carte.
   - **Bornier relais J12 — géométrie mécanique d'entrée des câbles et keep-out** :
     vérifier que les zones d'exclusion (bandes entrée de câble, haut et bas) et le corridor
     de pads correspondent au bornier Adafruit 2135 physique et au passage des câbles ;
     confirmer l'orientation et ajuster l'empreinte/les keep-outs puis régénérer les
     Gerbers si nécessaire.
   - Vérifier également les autres empreintes : diode D1, condensateurs C1/C2, borniers
     sondes/analogique/relais (orientation et profondeur), et la révision physique de la
     carte **JC2432W328C** (CON2 doit exposer IO21/IO22, GPIO16 disponible sur CON1).
2. **Mesures sur carte assemblée** : mesurer `VIN_5V` à U1 (broche 14) sous charge des
   relais, et vérifier le niveau bas sur `BUF_A1` à `BUF_A4` (≤ 0,8 V, marge retenue ;
   V_IL max du SN74HC125 = 1,35 V à 4,5 V). Vérifier aussi `VIN_5V` au VCC du module relais
   et VCCB du TXS0108E après la chute de la diode D1.
3. **Courant d'entrée des relais** : mesurer le courant sur `IN1` à `IN4` (optocoupleur et
   pull-ups inclus) au pire cas de `VIN_5V` et confirmer qu'il reste **≤ 6 mA** par entrée.
4. **Absence de commutation au démarrage** : confirmer sur prototype qu'aucun relais ne
   commute à la mise sous tension, à la coupure d'alimentation, ni au reset du contrôleur.
5. **Bus I²C** : vérifier la capacité de ligne, le temps de montée à 100 kHz (pull-up
   total attendu ≈ 1,95 kΩ avec R2/R3 et les pull-ups des modules), le retour de masse, et
   l'absence de conflit d'adresses `0x20` (MCP23017), `0x48` (ADS1115), `0x68` (DS3231).
6. **Annotations des connecteurs et du support U1** : annoter les fonctions des broches des
   connecteurs (J1, J8–J12 et interfaces modules) et identifier clairement le support U1
   (DIP-14, repère broche 1 et sens de montage). Si cette annotation nécessite une
   modification du PCB ou de la sérigraphie, la reporter puis régénérer les Gerbers.
7. **Confirmation explicite du stackup et du poids cuivre** : faire confirmer par écrit
   par le fabricant / donneur d'ordre l'épaisseur 1,6 mm, le stratifié 2 couches FR-4, le
   poids cuivre de 1 oz (35 µm) par face et la finition de surface. Ces valeurs sont une
   hypothèse de travail ; ni le `.kicad_pcb` ni le `.gbrjob` ne les imposent comme intention
   de production. Fermer cette confirmation avant toute commande.
8. **Préservation de la surcharge du symbole 74HC125** : si le symbole 74HC125 (U1) est
   rafraîchi ou mis à jour dans KiCad, préserver la surcharge `Value = SN74HC125N` et
   `Datasheet = https://www.ti.com/lit/ds/symlink/sn74hc125.pdf` (ne pas revenir au
   symbole générique 74LS125), puis revérifier l'ERC et la nomenclature.

## Régénération des fichiers

Depuis la racine du dépôt, avec KiCad 10.x (`kicad-cli`) :

```bash
mkdir -p wiring/ardipool/fabrication/extensionBoard-gerbers wiring/ardipool/fabrication/extensionBoard-drill
kicad-cli pcb export gerbers --output wiring/ardipool/fabrication/extensionBoard-gerbers wiring/ardipool/extensionBoard.kicad_pcb
kicad-cli pcb export drill --output wiring/ardipool/fabrication/extensionBoard-drill wiring/ardipool/extensionBoard.kicad_pcb
zip -r wiring/ardipool/fabrication/extensionBoard-gerbers.zip wiring/ardipool/fabrication/extensionBoard-gerbers wiring/ardipool/fabrication/extensionBoard-drill
kicad-cli sch export bom --format-preset CSV --output wiring/ardipool/fabrication/extensionBoard-bom.csv wiring/ardipool/extensionBoard.kicad_sch
```

La commande `kicad-cli` ci-dessus régénère **uniquement l'export schématique brut**
`extensionBoard-bom.csv`, qui reste marqué `SCHEMATIC EXPORT ONLY — NOT FOR ORDERING OR
ASSEMBLY`. La nomenclature de commande `extensionBoard-order-bom.csv` est éditée
manuellement et doit être revérifiée contre le schéma et `bom.md` à chaque modification du
PCB ou des modules ; elle n'est jamais écrasée par `kicad-cli`.

Le PCB doit d'abord passer le DRC KiCad sans violation bloquante et le schéma l'ERC sans
violation bloquante avant toute régénération destinée à la fabrication.

## Adresses I²C attendues

| Périphérique | Adresse 7 bits |
|---|---:|
| MCP23017 5346 | `0x20` |
| ADS1115 Qoroos | `0x48` |
| DS3231 | `0x68` |
