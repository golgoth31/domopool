# Carte fille de communication ArduiPool — Plan d’implémentation hardware

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Produire le schéma KiCad complet, le PCB 2 couches et la documentation de la carte fille de communication, avec une nomenclature de pièces commandables.

**Architecture:** Une carte fille unique utilise des modules prêts à l’emploi et un expandeur MCP23017 pour les quatre relais. Deux adaptateurs de câbles permettent d’utiliser l’ArduiTouch ou le JC2432W328C sans modifier le module 4 relais.

**Tech Stack:** KiCad 10.0.9, modules ADS1115/DS3231/MCP23017/TXS0108E, buffer 74HC125, connecteurs 2,54 mm, documentation Markdown.

**Spec:** `docs/superpowers/specs/2026-12-28-ardipool-communication-board-design.md`

## Global Constraints

- Une seule carte fille de communication est produite ; le module 4 relais existant reste inchangé.
- Les relais sont commandés par MCP23017 à l’adresse I²C `0x20`.
- ADS1115 reste à l’adresse `0x48` et la pression utilise A3.
- DS3231 utilise l’adresse `0x68`.
- ArduiTouch utilise OneWire GPIO25, SDA GPIO26 et SCL GPIO27.
- JC2432W328C utilise OneWire GPIO16, SDA GPIO21 et SCL GPIO22, après vérification de la révision physique.
- Les relais restent à l’état HIGH/off au reset et sont activés avec LOW.
- Les sondes DS18B20 utilisent le pinout GND/DQ/VDD et un pull-up unique de 2,7 kΩ vers 3,3 V.
- Les modules sont montés via des connecteurs ou borniers ; aucun circuit intégré n’est soudé directement sur la carte fille.
- Les contacts NO/NC/COM des relais ne sont pas routés sur la carte fille.

## Review Focus

- **Relais activé au reset :** les sorties GPA0 à GPA3 et les pull-ups 5 V doivent maintenir tous les relais off ; tester avec le firmware et à l’oscilloscope/multimètre.
- **Conflit d’adresses I²C :** le scan doit trouver `0x20`, `0x48` et `0x68` sans autre périphérique inattendu sur le bus de la carte fille.
- **Révision JC2432W328C incompatible :** CON2 doit exposer IO21/IO22 et CON1 doit exposer IO16 avant toute connexion ; documenter le résultat de la vérification physique.
- **Sonde câblée à l’envers :** chaque connecteur 3 points doit être testé avec GND/DQ/VDD avant d’alimenter les sondes.
- **Alimentation inversée ou backfeed :** VIN_5V doit être protégé par fusible et diode, et les deux adaptateurs ne doivent pas être connectés simultanément.

---

## Décisions issues de la revue de la Task 3

- **Schéma monolithique retiré :** `wiring/ardipool/ardipool.kicad_sch` ne fait plus partie de l’architecture. Sa sous-feuille `extensionBoard.kicad_sch` est supprimée ; l’ancien état reste dans l’historique Git.
- **Nets d’alimentation :** la broche 1x05 n° 2 de J1 (nommée `VIN_5V`) porte le net `VIN_5V_IN`. `VIN_5V` est le rail protégé, après F1 et D1 ; toutes les charges, dont VCC relais, l’utilisent.
- **Connecteurs déjà placés :** les Tasks 4 et 5 câblent J3 à J12 existants sans en ajouter de doublons.

---

## Task 1: Références de commande et nomenclature

**Files:**
- Create: `docs/hardware/ardipool-communication-board/bom.md`
- Modify: `docs/superpowers/plans/2026-12-28-ardipool-communication-board-hardware.md`

**Interfaces:**
- Produces: the ordered bill of materials used by the schematic and PCB tasks.

- [x] **Step 1: Create the BOM with the following references**

| Bloc | Quantité | Référence recommandée | Lien | Note d’assemblage |
|---|---:|---|---|---|
| ADS1115 | 1 | Qoroos ADS1115 4 canaux, ASIN `B0DP43DDZG` | https://www.amazon.com/dp/B0DP43DDZG | Module 10 broches ; laisser ADDR pour `0x48`. |
| Expandeur relais | 1 | Adafruit MCP23017 I2C GPIO Expander Breakout STEMMA QT/Qwiic `5346` | https://www.adafruit.com/product/5346 | « 3 V or 5 V power and logic; I²C levels follow VCC, so power from 3V3 » ; adresse par défaut `0x20` ; I²C uniquement via JP5 (1 VCC, 2 GND, 3 SCL, 4 SDA, 5 RESET) ; laisser A0/A1/A2 ouverts. |
| Translation de niveau | 1 | SparkFun BOB-19626 TXS0108E | https://www.sparkfun.com/products/19626 | Breakout avec deux rangées de broches 0,1 pouce. |
| Buffer relais | 1 | TI `SN74HC125N`, 74HC125 non inverseur, DIP-14 (U1) | https://www.ti.com/lit/ds/symlink/sn74hc125.pdf | Alimenté par VIN_5V (2 à 6 V) ; les quatre OE sur GND. |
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
| Résistances | 1 × 2,7 kΩ, 2 × 4,7 kΩ, 8 × 10 kΩ | Résistances axiales 1/4 W, 5 % : 2,7 kΩ, 4,7 kΩ, 10 kΩ | Composants passifs standard | Un 2,7 kΩ (R1), deux 4,7 kΩ (R2, R3) et huit 10 kΩ (R4 à R11). |
| Connecteurs Dupont | 1 jeu | Adafruit `1954`, câbles femelle/mâle pas 2,54 mm | https://www.adafruit.com/product/1954 | Pour l’interface universelle et les adaptateurs de câbles électriques. |
| Support U1 | 1 | Support DIP-14 pour le buffer 74HC125 | Composant standard | Permet de monter U1 sans souder le circuit intégré directement sur la carte fille. |

- [x] **Step 2: Record the module substitution rule**

Add a note stating that only the Adafruit 3013 with CR1220 is supported by this PCB revision. The generic ZS-042 is not footprint-compatible and must not be substituted without redesigning connector J7.

- [x] **Step 3: Validate the BOM against the spec**

Run: `grep -E "MCP23017|ADS1115|DS3231|TXS0108E|0x20|0x48|0x68" docs/hardware/ardipool-communication-board/bom.md`
Expected: all required modules and addresses are present, with no bare IC listed as a ready-made module.

- [x] **Step 4: Commit**

```bash
git add docs/hardware/ardipool-communication-board/bom.md docs/superpowers/plans/2026-12-28-ardipool-communication-board-hardware.md
git commit -m "docs: add ardipool communication board bill of materials"
```

## Task 2: Préparer le projet KiCad et les bibliothèques de modules

**Files:**
- Create: `wiring/ardipool/extensionBoard.kicad_pro`
- Create: `wiring/ardipool/symbols/communicationModules.kicad_sym`
- Create: `wiring/ardipool/footprints/communicationModules.pretty/` with one modern `.kicad_mod` file per footprint
- Modify: `wiring/ardipool/sym-lib-table`
- Modify: `wiring/ardipool/fp-lib-table`
- Modify: `docs/superpowers/plans/2026-12-28-ardipool-communication-board-hardware.md`
- Modify: `docs/hardware/ardipool-communication-board/bom.md`
- Modify: `docs/superpowers/specs/2026-12-28-ardipool-communication-board-design.md` for the GPA/GPB naming consistency correction only

**Interfaces:**
- Consumes: the module references and pinouts from Task 1.
- Produces: a project that KiCad can open and validate without legacy `ardipool.net` dependencies.

- [x] **Step 1: Create the project file**

Copy the structure of `ardipool.kicad_pro` to `extensionBoard.kicad_pro`, change the project name to `extensionBoard`, and remove board-specific net classes that are not used by the daughter board. Set `missing_courtyard` to `error` so Task 7 checks keep-out geometry.

- [x] **Step 2: Add the local symbol and footprint libraries**

Create the symbol library and the modern `communicationModules.pretty/` footprint directory, with one `.kicad_mod` file per footprint, and register them in `sym-lib-table` and `fp-lib-table` using `${KIPRJMOD}` paths and KiCad library types. Do not use a legacy single-file footprint library. Define connector symbols for the universal controller header, three-pin probe headers, five-pin analog header, six-pin relay header, and module breakout headers, with courtyard geometry in every footprint.

Review requirements:
- Use Adafruit MCP23017 `5346` with default address `0x20`: « 3 V or 5 V power and logic; I²C levels follow VCC, so power from 3V3 ». Connect I²C only through JP5 (1 VCC, 2 GND, 3 SCL, 4 SDA, 5 RESET); the module's onboard connectors are not daughter-board pads. Use the manufacturer PCB files for the single-unit symbol's 26 logical header pins and the combined through-hole footprint geometry, including pin labels and pin-1 markers. Route GPA0–GPA3 to the relays and leave GPA4–GPA7 and GPB0–GPB7 available. Use VCC and these manufacturer port names consistently throughout the plan, BOM, specification, and KiCad libraries.
- Use Adafruit outline depths of 8 mm (3-pin), 8.5 mm (5-pin), and 9 mm (6-pin), with suitable courtyards. Verify terminal orientation and drills against the physical revision.
- Before Task 7, verify module body sizes, header row spacing, pin order, and drill sizes against manufacturer drawings and physical parts; add any required module-body keep-outs beyond the header courtyards.

- [x] **Step 3: Validate library loading**

Run: `kicad-cli sch erc --format json --severity-all --output /private/var/folders/_5/_r9v01ms4pb889vtgz3gb6800000gn/T/opencode/extensionBoard-project-erc.json wiring/ardipool/extensionBoard.kicad_sch`
Expected: KiCad loads the project and libraries; any remaining ERC findings are reviewed in Task 6.

- [x] **Step 4: Commit**

```bash
git add docs/superpowers/plans/2026-12-28-ardipool-communication-board-hardware.md docs/superpowers/specs/2026-12-28-ardipool-communication-board-design.md docs/hardware/ardipool-communication-board/bom.md wiring/ardipool/extensionBoard.kicad_pro wiring/ardipool/symbols wiring/ardipool/footprints/communicationModules.pretty wiring/ardipool/sym-lib-table wiring/ardipool/fp-lib-table
git commit -m "chore(wiring): prepare communication board KiCad project"
```

## Task 3: Implémenter l’alimentation et l’interface contrôleur

**Files:**
- Modify: `wiring/ardipool/extensionBoard.kicad_sch`

**Interfaces:**
- Produces: `VIN_5V`, regulated `3V3`, `GND`, `SDA`, `SCL`, and `DQ` nets used by all later tasks.

**Task 2 follow-up:** The existing schematic contains legacy `(project "ardipool")` instance records. Task 3 must update these records to `extensionBoard` while editing the schematic; Task 2 must not edit the schematic.

- [x] **Step 1: Draw the universal controller connector**

Create a five-pin connector with pin 1 GND, pin 2 VIN_5V, pin 3 SDA, pin 4 SCL, and pin 5 DQ. Label the pin 2 net `VIN_5V_IN`; `VIN_5V` is the protected rail after F1 and D1. Other labels match the spec.

- [x] **Step 2: Add input protection and the regulator module connector**

Place a Littelfuse 0217001.MXP 1 A fuse and an onsemi 1N5817G Schottky diode in series on VIN_5V. Connect the TI TPS76933EVM-127 module (SLVU024) as J1 IN, J2 GND, J3 OUT; its enable is tied on the module. Keep the capacitors fitted on the regulator module and add 100 nF and 10 µF capacitors on the regulated 3V3 rail.

- [x] **Step 3: Add power distribution**

Connect VIN_5V to the TXS0108E VCCB input and relay VCC terminal. For the Adafruit MCP23017 `5346`, use « 3 V or 5 V power and logic; I²C levels follow VCC, so power from 3V3 »: connect regulated 3V3 directly to VCC and GND to the common ground, with SDA/SCL connected only through JP5. Connect regulated 3V3 to the ADS1115, DS3231, DS18B20 VDD, and TXS0108E VCCA. Connect all grounds to one GND net.

- [x] **Step 4: Validate the power netlist**

Run: `kicad-cli sch export netlist --output /private/var/folders/_5/_r9v01ms4pb889vtgz3gb6800000gn/T/opencode/extensionBoard-power.net wiring/ardipool/extensionBoard.kicad_sch`
Expected: VIN_5V, 3V3, GND, SDA, SCL, and DQ are present and no controller power pin is left floating.

- [x] **Step 5: Commit**

```bash
git add wiring/ardipool/extensionBoard.kicad_sch
git commit -m "feat(wiring): add communication board power and controller interface"
```

## Task 4: Implémenter les modules I²C et OneWire

**Files:**
- Modify: `wiring/ardipool/extensionBoard.kicad_sch`

**Interfaces:**
- Consumes: `3V3`, `GND`, `SDA`, `SCL`, and `DQ` from Task 3.
- Produces: MCP23017, ADS1115, DS3231, analog, and probe connectors with verified addresses.

Wire the module connectors already placed in Task 3 (J3, J6–J11); do not add duplicates.

- [x] **Step 1: Connect the MCP23017 breakout**

Connect the Adafruit MCP23017 `5346` directly to regulated 3V3/GND and to SDA/SCL only through JP5 (1 VCC, 2 GND, 3 SCL, 4 SDA, 5 RESET). The module's onboard connectors touch nothing on the daughter board and are intentionally omitted from its symbol and footprint. Leave A0/A1/A2 open for the default `0x20` address. Leave RESET, INTA and INTB unconnected with intentional no-connect markers; the manufacturer network provides the reset pull-up. Route GPA0 to TXS0108E A1, GPA1 to A2, GPA2 to A3, and GPA3 to A4. Leave GPA4–GPA7 and GPB0–GPB7 available on the logical header.

- [x] **Step 2: Connect the ADS1115 Qoroos module**

Use its ten-pin module connector. Connect VDD to 3V3, GND to GND, SCL to SCL, and SDA to SDA. Leave ADDR in its default configuration for `0x48`. Route A0 to A3 to the five-pin analog terminal, with GND as the fifth pin. Leave ALERT unconnected and mark it as an intentional no-connect.

- [x] **Step 3: Connect the DS3231 module**

Connect VCC to 3V3, GND to GND, SDA to SDA, and SCL to SCL. The CR1220 holder is on the Adafruit 3013 module itself; J7 pin 5 (BAT) is intentionally no-connect, and no second holder is added on the daughter board. Leave unused 32 kHz and square-wave outputs unconnected and marked as intentional no-connects.

- [x] **Step 4: Connect the DS18B20 bus**

Wire the three probe connectors already placed (J8–J10: pin 1 GND, pin 2 DQ, pin 3 VDD); do not add duplicates. Join all DQ pins to the DQ net, all VDD pins to 3V3, and all GND pins to GND. Place one 2,7 kΩ resistor from DQ to 3V3.

- [x] **Step 5: Add I²C pull-ups**

Place one 4,7 kΩ resistor from SDA to 3V3 and one from SCL to 3V3. Keep the pull-ups already present on the ADS1115 and DS3231 modules and document the resulting bus at 100 kHz.

- [x] **Step 6: Validate addresses and connections**

Run: `kicad-cli sch export netlist --output /private/var/folders/_5/_r9v01ms4pb889vtgz3gb6800000gn/T/opencode/extensionBoard-i2c.net wiring/ardipool/extensionBoard.kicad_sch`
Expected: MCP23017 is `0x20`, ADS1115 is `0x48`, DS3231 is `0x68`, and all three probe connectors share the same DQ net.

- [x] **Step 7: Commit**

```bash
git add wiring/ardipool/extensionBoard.kicad_sch
git commit -m "feat(wiring): connect communication board sensors and I2C expander"
```

## Task 5: Implémenter la chaîne de relais

**Files:**
- Modify: `wiring/ardipool/extensionBoard.kicad_sch`

**Interfaces:**
- Consumes: MCP23017 GPA0 to GPA3 and power nets from Tasks 3 and 4.
- Produces: TXS0108E B1 to B4 connected through the 74HC125 buffer (U1) to the six-pin relay connector.

Wire the module connectors already placed in Task 3 (J4, J5, J12); do not add duplicates.

- [x] **Step 1: Connect the TXS0108E breakout**

Connect VCCA to 3V3, VCCB to VIN_5V, GND to GND, and OE to VCCA. Connect A1 to A4 to MCP23017 GPA0 to GPA3. Connect B1 to B4 to 74HC125 inputs A1 to A4. Tie unused A5 to A8 and B5 to B8 to GND.

- [x] **Step 2: Add the relay buffer and pull-ups**

Add one SN74HC125N DIP-14 (U1, non-inverting) supplied from VIN_5V, with C3 = 100 nF from VIN_5V to GND. Connect Y1 to Y4 to relay IN1 to IN4. Tie all four OE pins (1, 4, 10, 13) directly to GND. Place R8 to R11 (10 kΩ) from A1 to A4 to VIN_5V and R4 to R7 (10 kΩ) from Y1 to Y4 to VIN_5V so the relay inputs remain inactive during reset.

- [x] **Step 3: Create the relay connector**

Wire the existing six-pin terminal J12 (no duplicate): pin 1 GND, pin 2 IN1, pin 3 IN2, pin 4 IN3, pin 5 IN4, and pin 6 VCC. Do not create pads for NO, NC, or COM contacts.

- [x] **Step 4: Validate the relay netlist**

Run: `kicad-cli sch export netlist --output /private/var/folders/_5/_r9v01ms4pb889vtgz3gb6800000gn/T/opencode/extensionBoard-relay.net wiring/ardipool/extensionBoard.kicad_sch`
Expected: each MCP23017 output reaches exactly one TXS0108E A input, each TXS0108E B output one buffer input, and each buffer output one relay input, with no direct connection to mains contacts.

- [x] **Step 5: Commit**

```bash
git add wiring/ardipool/extensionBoard.kicad_sch
git commit -m "feat(wiring): add communication board relay interface"
```

## Task 6: Valider le schéma complet

**Files:**
- Modify: `wiring/ardipool/extensionBoard.kicad_sch` if ERC findings require corrections

**Interfaces:**
- Consumes: the complete schematic from Tasks 3 to 5.
- Produces: an ERC report with no unreviewed blocking errors.

- [x] **Step 1: Run ERC**

Run: `kicad-cli sch erc --format json --severity-all --output /private/var/folders/_5/_r9v01ms4pb889vtgz3gb6800000gn/T/opencode/extensionBoard-final-erc.json wiring/ardipool/extensionBoard.kicad_sch`
Expected: no `error` severity findings. Intentional no-connects and power-input warnings are documented individually rather than hidden.

- [x] **Step 2: Review the netlist against the spec**

Compare the exported netlist with the required addresses, GPIO profiles, relay mapping, and connector pinouts. Correct any mismatches before committing.

- [x] **Step 3: Commit**

```bash
git add wiring/ardipool/extensionBoard.kicad_sch
git commit -m "fix(wiring): validate communication board schematic"
```

## Task 7: Router le PCB 2 couches

**Files:**
- Create: `wiring/ardipool/extensionBoard.kicad_pcb`

**Interfaces:**
- Consumes: the validated schematic and module footprints from Tasks 2 to 6.
- Produces: a routable two-layer board with module keep-outs and labeled connectors.

**Task 5 review prerequisite:** check the U1 DIP-14 socket and C3 footprints against the purchased parts; place C3 next to U1 and mount U1 in its DIP-14 socket. After assembly, measure VIN_5V at U1 (pin 14) under relay load and the low level on BUF_A1 to BUF_A4 (U1 requirement: ≤ 0.8 V), and confirm that no relay switches at power-on, power-down or controller reset.

**Task 3 review prerequisite:** check the F1 clips (Littelfuse 111501), D1, C1, C2 and TPS76933EVM-127 footprints against the purchased parts.

**Task 2 review prerequisite:** Before placement, verify physical module body sizes, header row spacing, pin order, and drill sizes against manufacturer drawings and the actual parts. Add module-body keep-outs beyond the header courtyards where required. The Adafruit MCP23017 `5346` combined footprint uses the manufacturer PCB geometry: 43.18 × 17.78 mm outline with a 0.5 mm courtyard, 26 logical header signals, 16 optional ground pads jumpered to GND, and four 2.5 mm mounting holes. All 46 pads/holes are through-hole; header drills are 1.0 mm with 1.778 mm pads. Onboard connectors are omitted, and fab-layer pin names, header labels, and six silkscreen pin-1 markers identify orientation. The SparkFun design files specify 10.16 mm TXS0108E row spacing, a 2.54 mm Port-B pin-1 offset, 1.016 mm drills, and a 27.94 × 12.70 mm module body.

- [x] **Step 1: Import the schematic and place modules**

Open `extensionBoard.kicad_sch` in Eeschema and use **Tools > Update PCB from Schematic** to create `extensionBoard.kicad_pcb` in Pcbnew. Place the regulator, MCP23017, TXS0108E, 74HC125 in its DIP-14 socket, ADS1115, DS3231, controller header, probe headers, analog header, and relay header according to signal flow and mechanical clearance.

- [x] **Step 2: Add board outline and mounting holes**

Define a rectangular board outline with four M3 mounting holes and keep-outs around the DS3231 battery holder and relay terminal.

- [x] **Step 3: Route power and ground**

Use a ground zone on the bottom layer and wider tracks for VIN_5V and 3V3. Keep the regulator and its capacitors close to the modules they supply.

- [x] **Step 4: Route signals**

Route SDA/SCL as a short paired bus, DQ away from relay switching lines, and the four MCP23017-to-TXS0108E connections without crossing. Use through-hole pads for all module pin headers and terminal blocks, including the MCP23017; its onboard connectors are not daughter-board pads and are not routed.

- [x] **Step 5: Run DRC**

Run: `kicad-cli pcb drc --format json --severity-all --output /private/var/folders/_5/_r9v01ms4pb889vtgz3gb6800000gn/T/opencode/extensionBoard-drc.json wiring/ardipool/extensionBoard.kicad_pcb`
Expected: no `error` severity findings. Resolve unconnected items, courtyard overlaps, and track clearance errors before export.

- [x] **Step 6: Commit**

```bash
git add wiring/ardipool/extensionBoard.kicad_pcb
git commit -m "feat(wiring): route communication board PCB"
```

## Task 8: Produire les fichiers de fabrication

**Files:**
- Create: `wiring/ardipool/fabrication/extensionBoard-gerbers.zip`
- Create: `wiring/ardipool/fabrication/extensionBoard-bom.csv`
- Create: `wiring/ardipool/fabrication/extensionBoard-order-bom.csv`
- Create: `wiring/ardipool/fabrication/extensionBoard-readme.md`

**Interfaces:**
- Produces: Gerber, drill, BOM, and assembly files for a PCB manufacturer.

- [x] **Step 1: Export fabrication data**

Run: `mkdir -p wiring/ardipool/fabrication/extensionBoard-gerbers wiring/ardipool/fabrication/extensionBoard-drill`
Run: `kicad-cli pcb export gerbers --output wiring/ardipool/fabrication/extensionBoard-gerbers wiring/ardipool/extensionBoard.kicad_pcb`
Run: `kicad-cli pcb export drill --output wiring/ardipool/fabrication/extensionBoard-drill wiring/ardipool/extensionBoard.kicad_pcb`
Run: `zip -r wiring/ardipool/fabrication/extensionBoard-gerbers.zip wiring/ardipool/fabrication/extensionBoard-gerbers wiring/ardipool/fabrication/extensionBoard-drill`
Expected: Gerber and drill files are generated for all required layers and archived.

- [x] **Step 2: Generate the schematic export and the controlling order BOM**

Run: `kicad-cli sch export bom --format-preset CSV --output wiring/ardipool/fabrication/extensionBoard-bom.csv wiring/ardipool/extensionBoard.kicad_sch`
Keep this raw CSV unchanged and mark it clearly `SCHEMATIC EXPORT ONLY — NOT FOR ORDERING OR ASSEMBLY` in the fabrication documentation; it is not an unambiguous fabrication/order BOM.
Create `wiring/ardipool/fabrication/extensionBoard-order-bom.csv` as the controlling order/assembly BOM with orderable connector values, correct quantities, and order-only items (CR1220, DIP-14 socket, Dupont cables, module headers/supports, and M3 hardware as needed). Reconcile it with `docs/hardware/ardipool-communication-board/bom.md`, including reference designators, values, footprints, quantities, F1 fuse quantity 1 plus two Littelfuse 111501 clips, J8–J10 Adafruit 2136, J11 Adafruit 2139, J12 Adafruit 2135, and the U1 DIP-14 socket.

- [x] **Step 3: Write fabrication notes**

Document board thickness, two-layer stackup, M3 holes, and the requirement to verify module footprints against the physical modules before ordering. Label the 1 oz copper weight explicitly as an assumption requiring confirmation and add an explicit stackup/copper-weight confirmation gate before release. Name `extensionBoard-order-bom.csv` as the controlling order BOM and mark `extensionBoard-bom.csv` as schematic export only. Include the complete hold checklist, with `NE PAS FABRIQUER NI COMMANDER` until every gate is closed:
- physical module pinouts/bodies/drills for Qoroos ADS1115, TXS0108E, DS3231, TPS76933EVM-127, Littelfuse 111501 clips, U1 DIP-14 socket, and MCP23017 5346 physical pinout/body/drills plus RESET pull-up;
- relay terminal J12 mechanical cable-entry/keep-out geometry;
- VIN_5V and BUF_A measurements (VIN_5V at U1 pin 14 and BUF_A low levels ≤ 0,8 V);
- IN1–IN4 current ≤ 6 mA;
- no relay switching at power-on, power-down, or reset;
- I²C capacitance/rise time and ground return;
- connector pin labels and U1 socket annotation;
- explicit stackup/copper-weight confirmation;
- preservation of the 74HC125 symbol value/datasheet override if the symbol is refreshed.

- [x] **Step 4: Commit**

```bash
git add wiring/ardipool/fabrication/extensionBoard-gerbers.zip wiring/ardipool/fabrication/extensionBoard-gerbers wiring/ardipool/fabrication/extensionBoard-drill wiring/ardipool/fabrication/extensionBoard-bom.csv wiring/ardipool/fabrication/extensionBoard-order-bom.csv wiring/ardipool/fabrication/extensionBoard-readme.md docs/superpowers/plans/2026-12-28-ardipool-communication-board-hardware.md
git commit -m "chore(wiring): export communication board fabrication files"
```

## Task 9: Rédiger la documentation hardware

**Files:**
- Create: `docs/hardware/ardipool-communication-board/README.md`
- Create: `docs/hardware/ardipool-communication-board/wiring.md`
- Create: `docs/hardware/ardipool-communication-board/assembly.md`
- Create: `docs/hardware/ardipool-communication-board/testing.md`

**Interfaces:**
- Consumes: the validated schematic, PCB, BOM, and controller profiles from the spec.
- Produces: complete assembly, wiring, and test documentation.

- [x] **Step 1: Write the overview**

Document the board purpose, supported controllers, unchanged relay module, module list, and links to the schematic, PCB, BOM, and fabrication files.

- [x] **Step 2: Write wiring tables**

Include the universal five-pin controller header, the ArduiTouch adapter, the JC2432W328C adapter, the three-pin probe pinout, the analog terminal, and the six-pin relay terminal. Explicitly state that only one controller adapter is connected at a time.

- [x] **Step 3: Write assembly instructions**

Cover header soldering, regulator orientation, ADS1115 ADDR, MCP23017 `5346` VCC connection to regulated 3V3, JP5-only I²C, and default `0x20` address jumpers left open, DS3231 battery, fuse/diode polarity, relay JD-VCC configuration, and mounting U1 in its DIP-14 socket. Include the warning about JC2432W328C battery-switch behavior and mains voltage at relay contacts.

- [x] **Step 4: Write test procedures**

Include visual inspection, continuity checks, VIN_5V and 3V3 measurements, I²C address scan, DS18B20 read, ADS1115 A3 read, DS3231 read, and four-relay off/on tests. Measure VIN_5V at U1 (pin 14) under relay load and the low level on BUF_A1 to BUF_A4 (U1 requirement: ≤ 0.8 V). Include power-on, power-down and controller reset tests proving no relay switches.

- [x] **Step 5: Document firmware profile requirements**

Record the required ArduiTouch and JC2432W328C pin profiles and the ST7789/CST820 display-touch differences. State that firmware changes are handled in a separate plan and are not silently assumed to work.

- [x] **Step 6: Commit**

```bash
git add docs/hardware/ardipool-communication-board
git commit -m "docs: add communication board hardware documentation"
```

## Task 10: Revue finale et livraison

**Files:**
- Modify: any file identified by final review

**Interfaces:**
- Consumes: all hardware deliverables.
- Produces: a reviewed, committed hardware package.

- [ ] **Step 1: Run final checks**

Run: `git diff --check`
Run: `kicad-cli sch erc --format json --severity-all --output /private/var/folders/_5/_r9v01ms4pb889vtgz3gb6800000gn/T/opencode/extensionBoard-delivery-erc.json wiring/ardipool/extensionBoard.kicad_sch`
Run: `kicad-cli pcb drc --format json --severity-all --output /private/var/folders/_5/_r9v01ms4pb889vtgz3gb6800000gn/T/opencode/extensionBoard-delivery-drc.json wiring/ardipool/extensionBoard.kicad_pcb`
Expected: no whitespace errors and no unreviewed blocking ERC/DRC findings.

- [ ] **Step 2: Verify deliverable completeness**

Confirm that the schematic, PCB, BOM, fabrication files, wiring guide, assembly guide, and test guide all exist and reference the same module pinouts and addresses.

- [ ] **Step 3: Commit final corrections**

```bash
git add wiring/ardipool/extensionBoard.kicad_sch wiring/ardipool/extensionBoard.kicad_pcb wiring/ardipool/extensionBoard.kicad_pro wiring/ardipool/symbols wiring/ardipool/footprints wiring/ardipool/fabrication docs/hardware/ardipool-communication-board
git commit -m "chore(wiring): finalize communication board package"
```
