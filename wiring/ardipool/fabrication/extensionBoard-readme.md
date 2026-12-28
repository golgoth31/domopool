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
| `extensionBoard-bom.csv` | Nomenclature exportée depuis `wiring/ardipool/extensionBoard.kicad_sch` avec `kicad-cli sch export bom --format-preset CSV`. |
| `extensionBoard-readme.md` | Ce document : paramètres PCB, rapprochement de la nomenclature et conditions préalables à la fabrication. |

Les fichiers source sont `wiring/ardipool/extensionBoard.kicad_sch` et
`wiring/ardipool/extensionBoard.kicad_pcb`. La référence de commande des modules est
`docs/hardware/ardipool-communication-board/bom.md`.

## Paramètres PCB à commander

| Paramètre | Valeur |
|---|---|
| Dimensions du contour | 150 × 100 mm (`Edge.Cuts`) |
| Épaisseur de carte | 1,6 mm |
| Nombre de couches | 2 couches cuivre : `F.Cu` (dessus) et `B.Cu` (dessous) |
| Pile (stackup) | Deux couches signal de 35 µm (1 oz) de cuivre, substrat FR-4 standard ; aucune contrainte d'impédance contrôlée |
| Masques et sérigraphie | Masque de soudure et sérigraphie sur les deux faces ; vias tentés côté avant et arrière (réglage KiCad) |
| Finition de surface | Finition standard sans plomb (ex. HASL sans plomb) au choix du fabricant ; le fichier de job KiCad n'impose pas de finition |
| Trous de fixation | 4 × M3 : perçage non métallisé (NPTH) de 3,2 mm sans bague d'annulaire, aux coins (5, 5), (145, 5), (5, 95) et (145, 95) mm |
| Perçages traversants | Trous PTH de composants et de modules ; voir `extensionBoard.drl` (outils de 0,4 à 2,5 mm) |
| Finition / taux de remplissage | Zone de masse `B.Cu` remplie ; aucune carte à découper, pas de panélisation demandée |

Remarque : le fichier `.kicad_pcb` ne contient pas de bloc `stackup` détaillé. Les valeurs
ci-dessus (1,6 mm, FR-4, 1 oz par face) constituent donc l'instruction de fabrication à
transmettre au fabricant.

## Rapprochement de la nomenclature

`extensionBoard-bom.csv` contient 29 lignes de composants (29 unités, aucune ligne DNP).
Les colonnes sont `Refs`, `Value`, `Footprint`, `Qty` et `DNP`. Le rapprochement avec
`docs/hardware/ardipool-communication-board/bom.md` est le suivant :

| Réf. | Valeur (CSV) | Empreinte | Qté | Ligne / référence de `bom.md` |
|---|---|---|---:|---|
| C1 | 100nF | `Capacitor_THT:C_Disc_D5.0mm_W2.5mm_P5.00mm` | 1 | Condensateur C1, 100 nF 50 V X7R disque P5,00 |
| C2 | 10uF | `Capacitor_THT:CP_Radial_D5.0mm_P2.00mm` | 1 | Condensateur C2, 10 µF 25 V électrolytique radial D5 P2,00 |
| C3 | 100nF | `Capacitor_THT:C_Disc_D5.0mm_W2.5mm_P5.00mm` | 1 | Condensateur C3, 100 nF 50 V X7R disque P5,00 |
| D1 | 1N5817G | `Diode_THT:D_DO-41_SOD81_P10.16mm_Horizontal` | 1 | Diode anti-inversion onsemi 1N5817G, DO-41 |
| F1 | 0217001.MXP | `Fuse:Fuseholder_Clip-5x20mm_Littelfuse_111_Inline_P20.00x5.00mm_D1.05mm_Horizontal` | 1 | Fusible Littelfuse 0217001.MXP 1 A 5×20 mm ; l'empreinte intègre les deux clips 111501 |
| J1 | Controller | `communicationModules:Controller_1x05` | 1 | Interface universelle 5 broches ; câbles Dupont Adafruit 1954 (1 jeu) |
| J2 | TPS76933EVM-127 | `communicationModules:TPS76933EVM_127` | 1 | Régulateur 3,3 V TI TPS76933EVM-127 |
| J3 | MCP23017 5346 | `communicationModules:MCP23017_5346` | 1 | Expandeur Adafruit MCP23017 5346 |
| J4 | TXS0108E_A_1x11 | `communicationModules:TXS0108E_A_1x11` | 1 | Translation de niveau SparkFun BOB-19626 TXS0108E (rangée A, avec J5) |
| J5 | TXS0108E_B_1x10 | `communicationModules:TXS0108E_B_1x10` | 1 | Translation de niveau SparkFun BOB-19626 TXS0108E (rangée B, avec J4) |
| J6 | ADS1115_1x10 | `communicationModules:ADS1115_1x10` | 1 | Module ADS1115 Qoroos 10 broches |
| J7 | DS3231_1x08 | `communicationModules:DS3231_1x08` | 1 | Breakout Adafruit DS3231 Precision RTC 3013 |
| J8 | DS18B20 | `communicationModules:Probe_1x03` | 1 | Connecteur sonde Adafruit 2136 (GND/DQ/VDD) |
| J9 | DS18B20 | `communicationModules:Probe_1x03` | 1 | Connecteur sonde Adafruit 2136 (GND/DQ/VDD) |
| J10 | DS18B20 | `communicationModules:Probe_1x03` | 1 | Connecteur sonde Adafruit 2136 (GND/DQ/VDD) |
| J11 | Analog | `communicationModules:Analog_1x05` | 1 | Bornier analogique Adafruit 2139 (A0–A3, GND) |
| J12 | Relay | `communicationModules:Relay_1x06` | 1 | Bornier relais Adafruit 2135 (GND, IN1–IN4, VCC) |
| R1 | 2,7k | `Resistor_THT:R_Axial_DIN0207_L6.3mm_D2.5mm_P10.16mm_Horizontal` | 1 | Résistance 2,7 kΩ axial 1/4 W (pull-up OneWire) |
| R2 | 4,7k | `Resistor_THT:R_Axial_DIN0207_L6.3mm_D2.5mm_P10.16mm_Horizontal` | 1 | Résistance 4,7 kΩ axial 1/4 W (pull-up I²C SDA) |
| R3 | 4,7k | `Resistor_THT:R_Axial_DIN0207_L6.3mm_D2.5mm_P10.16mm_Horizontal` | 1 | Résistance 4,7 kΩ axial 1/4 W (pull-up I²C SCL) |
| R4 | 10k | `Resistor_THT:R_Axial_DIN0207_L6.3mm_D2.5mm_P10.16mm_Horizontal` | 1 | Résistance 10 kΩ axial 1/4 W (pull-up sortie relais IN1) |
| R5 | 10k | `Resistor_THT:R_Axial_DIN0207_L6.3mm_D2.5mm_P10.16mm_Horizontal` | 1 | Résistance 10 kΩ axial 1/4 W (pull-up sortie relais IN2) |
| R6 | 10k | `Resistor_THT:R_Axial_DIN0207_L6.3mm_D2.5mm_P10.16mm_Horizontal` | 1 | Résistance 10 kΩ axial 1/4 W (pull-up sortie relais IN3) |
| R7 | 10k | `Resistor_THT:R_Axial_DIN0207_L6.3mm_D2.5mm_P10.16mm_Horizontal` | 1 | Résistance 10 kΩ axial 1/4 W (pull-up sortie relais IN4) |
| R8 | 10k | `Resistor_THT:R_Axial_DIN0207_L6.3mm_D2.5mm_P10.16mm_Horizontal` | 1 | Résistance 10 kΩ axial 1/4 W (pull-up entrée buffer BUF_A1) |
| R9 | 10k | `Resistor_THT:R_Axial_DIN0207_L6.3mm_D2.5mm_P10.16mm_Horizontal` | 1 | Résistance 10 kΩ axial 1/4 W (pull-up entrée buffer BUF_A2) |
| R10 | 10k | `Resistor_THT:R_Axial_DIN0207_L6.3mm_D2.5mm_P10.16mm_Horizontal` | 1 | Résistance 10 kΩ axial 1/4 W (pull-up entrée buffer BUF_A3) |
| R11 | 10k | `Resistor_THT:R_Axial_DIN0207_L6.3mm_D2.5mm_P10.16mm_Horizontal` | 1 | Résistance 10 kΩ axial 1/4 W (pull-up entrée buffer BUF_A4) |
| U1 | SN74HC125N | `Package_DIP:DIP-14_W7.62mm` | 1 | Buffer TI SN74HC125N DIP-14 |

### Correspondance des quantités et éléments hors nomenclature KiCad

- Quantités `bom.md` : 3 connecteurs de sonde = J8, J9, J10 ; 11 résistances = R1 (1 × 2,7 kΩ),
  R2–R3 (2 × 4,7 kΩ), R4–R11 (8 × 10 kΩ) ; 3 condensateurs = C1, C2, C3.
- Le breakout TXS0108E unique (1 module SparkFun BOB-19626) est représenté par deux
  empreintes de connecteur, J4 (rangée A) et J5 (rangée B), sur la même carte.
- F1 est une seule référence de fusible + porte-fusible : l'empreinte
  `Fuseholder_Clip-5x20mm_Littelfuse_111_Inline...` porte les deux clips 111501 et le
  fusible 0217001.MXP. La ligne « Porte-fusible 2 × 111501 » de `bom.md` correspond donc
  à un seul symbole F1 (quantité 1 dans le CSV).
- Les éléments de `bom.md` qui ne sont pas des symboles du schéma et n'apparaissent donc pas
  dans `extensionBoard-bom.csv` sont à commander séparément : pile CR1220 (pour le breakout
  DS3231 3013), support DIP-14 pour U1 (U1 doit être monté dans un support, pas soudé
  directement), jeu de connecteurs Dupont Adafruit 1954, ainsi que les barrettes/supports
  de raccordement 2,54 mm nécessaires aux modules (J1 à J7). Les 4 trous de fixation M3
  sont exclus de la nomenclature (`exclude_from_bom`).
- Aucune ligne du CSV n'est marquée DNP : les 29 composants du schéma sont tous montés.

## Conditions préalables à la fabrication (gates différées)

**La fabrication et la commande du PCB doivent attendre que toutes les conditions
ci-dessous soient fermées et documentées.** Les fichiers exportés ici ne sont pas
libérés pour production.

1. **Vérification physique des modules, empreintes et perçages** avant commande :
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
     contre les pièces achetées ; U1 (SN74HC125N) est monté dans un support DIP-14, jamais
     soudé directement.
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

## Régénération des fichiers

Depuis la racine du dépôt, avec KiCad 10.x (`kicad-cli`) :

```bash
mkdir -p wiring/ardipool/fabrication/extensionBoard-gerbers wiring/ardipool/fabrication/extensionBoard-drill
kicad-cli pcb export gerbers --output wiring/ardipool/fabrication/extensionBoard-gerbers wiring/ardipool/extensionBoard.kicad_pcb
kicad-cli pcb export drill --output wiring/ardipool/fabrication/extensionBoard-drill wiring/ardipool/extensionBoard.kicad_pcb
zip -r wiring/ardipool/fabrication/extensionBoard-gerbers.zip wiring/ardipool/fabrication/extensionBoard-gerbers wiring/ardipool/fabrication/extensionBoard-drill
kicad-cli sch export bom --format-preset CSV --output wiring/ardipool/fabrication/extensionBoard-bom.csv wiring/ardipool/extensionBoard.kicad_sch
```

Le PCB doit d'abord passer le DRC KiCad sans violation bloquante et le schéma l'ERC sans
violation bloquante avant toute régénération destinée à la fabrication.

## Adresses I²C attendues

| Périphérique | Adresse 7 bits |
|---|---:|
| MCP23017 5346 | `0x20` |
| ADS1115 Qoroos | `0x48` |
| DS3231 | `0x68` |
