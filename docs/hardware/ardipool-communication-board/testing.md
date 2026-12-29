# Tests — Carte fille de communication ArduiPool

> **ÉTAT : NE PAS FABRIQUER NI COMMANDER.**
> **Ces procédures sont à exécuter sur un prototype assemblé ; elles ne sont pas des
> résultats de test.** Aucun résultat n’est présumé acquis. Tant que les mesures et preuves
> requises ne sont pas enregistrées, les gates correspondants restent ouverts et **la
> fabrication et la commande restent bloquées**.

> **Sécurité :** les contacts `NO/NC/COM` du module relais peuvent être à la **tension
> secteur**. Les tests de commutation doivent d’abord être faits contacts hors tension ou
> avec une charge basse tension appropriée et sécurisée. Toute intervention secteur est hors
> tension, par une personne qualifiée et selon les règles applicables. Sur JC2432W328C, ne pas
> actionner le bouton d’alimentation batterie sans batterie utilisée.

## 1. Conditions et moyens de test

- Utiliser une alimentation 5 V limitée en courant, un multimètre, et un oscilloscope pour les
  temps de montée et les transitions. Pour les courants IN1–IN4, utiliser une mesure en série
  réalisée hors tension ou une sonde de courant adaptée.
- Connecter **un seul adaptateur contrôleur à la fois** sur J1. Répéter les tests fonctionnels
  séparément avec ArduiTouch et JC2432W328C après vérification physique de chaque révision.
- Utiliser le module 4 relais AZ-Delivery existant, sans modification, et le configurer hors
  tension selon [assembly.md](assembly.md). Ne pas câbler de tension secteur sur la carte fille.
- Les lectures I²C, OneWire, ADS1115, DS3231 et les commandes MCP23017 nécessitent le firmware
  de test validé dans le **plan firmware séparé**. Si ce firmware n’existe pas ou n’est pas
  validé, marquer le test correspondant **BLOQUÉ / NON EXÉCUTÉ**, et non réussi. Les profils de
  pins et les changements firmware ne sont pas silencieusement supposés fonctionner.
- Consigner pour chaque essai : date, révision du PCB, référence et révision des modules,
  contrôleur et adaptateur, tension d’alimentation, firmware utilisé, points de mesure,
  valeurs mesurées, observateur et résultat. Joindre les captures oscilloscope lorsque demandé.

## 2. Inspection visuelle — hors tension

Avant toute alimentation, inspecter la carte et les modules à la loupe :

- [ ] Les références et valeurs correspondent à [bom.md](bom.md) et à la nomenclature
  contrôlante `extensionBoard-order-bom.csv`.
- [ ] Les barrettes J1–J7 et les borniers J8–J12 sont bien orientés, sans broche décalée, pont
  de soudure, pad arraché ou court-circuit entre broches adjacentes.
- [ ] Les repères broche 1 des modules et connecteurs correspondent au PCB ; le corps des
  modules ne chevauche pas une zone interdite.
- [ ] D1 est orientée anode vers F1 et cathode vers `VIN_5V` ; C2 et la CR1220 respectent leur
  polarité. F1 contient un seul fusible 1 A maintenu par deux clips.
- [ ] Le TPS76933EVM-127 est câblé IN/GND/OUT selon [assembly.md](assembly.md), sans inversion.
- [ ] Le MCP23017 `5346` est alimenté en **3V3 régulé**, l’I²C arrive uniquement par JP5, et
  A0/A1/A2 sont ouverts pour `0x20`. Les connecteurs STEMMA QT/Qwiic ne sont pas utilisés comme
  pads de la carte.
- [ ] L’ADS1115 ADDR est ouvert pour `0x48` ; le pull-down ADDR du module physique a été vérifié.
- [ ] Le DS3231 est bien un Adafruit `3013` avec CR1220, pas un ZS-042 ; sa pile est correctement
  installée.
- [ ] Le support DIP-14 est soudé sur le PCB à U1 et le `SN74HC125N` est inséré dans ce support,
  jamais soudé directement. L’encoche et le repère broche 1 sont alignés ; C3 = 100 nF est présent.
- [ ] Le TXS0108E est orienté correctement : VCCA = 3V3, VCCB = VIN_5V, OE = 3V3, canaux inutilisés
  à GND.
- [ ] Le module relais est inchangé, JD-VCC est configuré hors tension, et aucun contact
  NO/NC/COM n’est routé sur la carte fille.
- [ ] Les étiquettes de fonctions des connecteurs J1, J8–J12 et interfaces modules, ainsi que
  l’annotation du support U1 (DIP-14, broche 1, sens de montage), sont lisibles. Toute correction
  de sérigraphie est reportée et les Gerbers sont régénérés.

**Critère :** toute anomalie est corrigée hors tension et fait l’objet d’une nouvelle inspection.
Ne pas passer à l’étape suivante avec un doute sur la polarité ou le pinout.

## 3. Contrôles de continuité — hors tension et condensateurs déchargés

Utiliser le mode continuity/ohmmètre avec la carte non alimentée et les modules débranchés
lorsque cela permet d’isoler un défaut. Ne pas confondre une continuité à travers une résistance
de pull-up avec un court-circuit franc.

| Contrôle | Résultat attendu |
|---|---|
| J1.1 → masses J2/J3/J4/J5/J6/J7/J8–J12 | Continuité de masse selon le schéma ; retour de masse du bus I²C vérifié séparément |
| J1.2 → entrée F1 | Continuité sur `VIN_5V_IN` |
| Sortie F1 → anode D1 (broche 2 du symbole) | Continuité |
| Cathode D1 (broche 1) → U1.14, J12.6, VCCB TXS0108E et entrée du régulateur | Continuité sur `VIN_5V` protégé |
| Sortie régulateur / J2.3 → VCC 3V3 des modules et pull-ups R1/R2/R3 | Continuité sur `3V3` |
| J1.3/J1.4 → JP5.4/JP5.3, J6 SDA/SCL et J7 SDA/SCL | Continuité SDA et SCL, sans inversion |
| J1.5 → J8/J9/J10 broche 2 et R1 | Continuité DQ OneWire |
| GPA0–GPA3 → TXS A1–A4 | Continuité de chaque canal, sans permutation |
| TXS B1–B4 → `BUF_A1`–`BUF_A4` → U1 broches 2/5/9/12 | Continuité de chaque canal |
| U1 broches 3/6/8/11 → J12.2/J12.3/J12.4/J12.5 | Continuité IN1–IN4, sans permutation |
| U1 broches 1/4/10/13 → GND | Continuité : les quatre OE sont bien à GND |
| Broches voisines non reliées et rails non prévus | Aucun court-circuit franc ; vérifier notamment SDA/SCL/DQ contre GND et VIN_5V |

Vérifier aussi la présence et la valeur des pull-ups : R1 = 2,7 kΩ vers 3V3, R2/R3 = 4,7 kΩ vers
3V3, R4–R11 = 10 kΩ vers VIN_5V. Contrôler le pull-down ADDR de l’ADS1115 et le pull-up RESET du
MCP23017 sur les modules physiques ; ces deux vérifications sont des gates ouverts tant qu’elles
ne sont pas documentées.

**Critère :** toutes les continuités correspondent au schéma validé et aucun court-circuit
inattendu n’est présent. En cas d’écart, arrêter et corriger avant alimentation.

## 4. Mesures `VIN_5V` et `3V3`

### 4.1 Mise sous tension contrôlée

1. Avant la mise sous tension, connecter uniquement l’adaptateur choisi, les modules et le
   module relais, puis laisser la carte et le contrôleur **non alimentés** (`unpowered`), avec
   les contacts de puissance hors tension. L’état initial est **unpowered / expected-off** :
   l’état off des relais est une attente à vérifier pendant la mise sous tension, pas une
   commande firmware déjà appliquée avant le boot.
2. Mettre sous tension la carte et le contrôleur en observant les relais. Après le boot, et
   seulement avec le firmware validé, commander ensuite explicitement les quatre relais **off**
   (GPA0–GPA3 à HIGH) et vérifier cet état avant de poursuivre les mesures.
3. Mesurer l’entrée brute sur J1 broche 2 (`VIN_5V_IN`) puis le rail protégé `VIN_5V` après F1/D1.
4. Mesurer `3V3` à la sortie du régulateur (borne module `J3 OUT`, J2 broche 3 carte) et aux VCC
des modules MCP23017, ADS1115, DS3231 et TXS0108E VCCA.
5. Répéter les mesures avec le module relais connecté et les quatre canaux sollicités, puis
   enregistrer les valeurs et leur stabilité. Ne pas dépasser les 100 mA du rail 3V3 du
   TPS76933EVM-127.

| Point de mesure | Exigence / observation à enregistrer |
|---|---|
| J1.2 `VIN_5V_IN` | Tension d’entrée brute et polarité correcte ; alimenter depuis la source 5 V prévue |
| **U1 broche 14 `VIN_5V`, sous charge des relais** | Mesure obligatoire sous charge ; U1 accepte une plage 2–6 V. Enregistrer la valeur minimale/instantanée et vérifier qu’elle reste dans les exigences de tous les circuits alimentés |
| J12.6 VCC relais et VCCB TXS0108E | Mesurer après la chute de D1, avec les relais en charge ; vérifier les plages des modules réels |
| Entrée LDO / J2.1 | Le TPS76933EVM-127 accepte 3–6 V en entrée ; enregistrer la tension réelle |
| J2.3 / `3V3` | Tension nominale **3,3 V**, stable avec tous les modules et sous charge ; vérifier le courant total ≤ 100 mA et la stabilité de la capacité de sortie |

**Critère :** aucune tension hors plage, oscillation ou chute anormale n’est observée. Une simple
mesure à vide ne clôt pas le gate : la mesure à **U1 pin 14 sous charge des relais
(under relay load)** et le contrôle du courant 3V3 sont obligatoires.

## 5. Scan I²C et qualité du bus

1. Avec le firmware de test du plan séparé, configurer le bus de la carte fille à **100 kHz**
   sur les pins du profil contrôleur sélectionné.
2. Scanner les adresses 7 bits. Les périphériques obligatoires sont :

   | Périphérique | Adresse attendue |
   |---|---:|
   | MCP23017 `5346` | `0x20` |
   | ADS1115 Qoroos | `0x48` |
   | DS3231 `3013` | `0x68` |

3. Vérifier l’absence de conflit et identifier toute adresse supplémentaire, par exemple une
   EEPROM éventuellement présente sur le module DS3231. Le tactile CST820/CST816 à `0x15` doit
   rester sur son bus séparé GPIO32/33 et ne doit pas être connecté au bus de la carte fille.
4. Vérifier sur le module réel le pull-down ADS1115 ADDR (`0x48`) et le pull-up MCP23017 RESET.
   Les broches laissées ouvertes dans le schéma ne suffisent pas à prouver ces réseaux internes.
5. Mesurer avec l’oscilloscope la capacité de ligne, le temps de montée de SDA et SCL à 100 kHz,
   et le retour de masse. Vérifier la résistance équivalente de pull-up, attendue à environ
   **1,95 kΩ** avec R2/R3 et les pull-ups des modules, sans la considérer comme mesurée tant que
   le calcul et les valeurs physiques ne sont pas confirmés.

**Critère :** `0x20`, `0x48` et `0x68` répondent sans conflit, les niveaux restent en 3V3, et les
temps de montée/capacité/retour de masse satisfont les exigences du bus à 100 kHz. Consigner les
captures et les valeurs ; un scan seul ne clôt pas le gate I²C.

## 6. Lecture DS18B20

1. Câbler une sonde sur J8 selon **1 GND, 2 DQ, 3 VDD (3V3)**, indépendamment des couleurs de
   fils. Vérifier que R1 = 2,7 kΩ est le pull-up unique du bus.
2. Avec le firmware validé et le profil de pins correspondant au contrôleur, lire la température
   de la sonde. Enregistrer l’identifiant OneWire si disponible, la valeur brute et la température
   convertie.
3. Ajouter les sondes sur J9 et J10 en multidrop et relire chaque sonde. Vérifier que les valeurs
   sont cohérentes et stables et qu’aucune sonde n’est en court-circuit sur DQ/VDD/GND.
4. Répéter avec l’autre adaptateur/contrôleur, séparément : ArduiTouch DQ GPIO25, JC2432W328C DQ
   GPIO16. Sur JC2432W328C, vérifier la disponibilité réelle de GPIO16 et tenir compte de la LED
   RGB verte pouvant clignoter avec OneWire.

**Critère :** chaque sonde installée est lue correctement sur les deux profils requis, sans
conflit de bus. Ne pas déclarer le profil JC2432W328C fonctionnel si le firmware séparé n’a pas
été testé.

## 7. Lecture ADS1115 canal A3

1. Vérifier que l’ADS1115 répond à **`0x48`** et que son ADDR est resté ouvert avec pull-down
   physique confirmé.
2. Connecter le **signal** du capteur de pression d’eau à **A3 / AIN3 (J11 broche 4)** et
   son retour à **GND (J11 broche 5)**, en respectant son alimentation, son interface et ses
   limites électriques ; ne pas appliquer au canal une tension hors de ses spécifications.
3. Avec le firmware validé, lire le **canal ADC 3 / A3**, actuellement utilisé pour la pression
   d’eau. Enregistrer la configuration de conversion utilisée, la valeur brute et la valeur convertie.
4. Faire varier la pression de manière sûre et vérifier que la lecture évolue de façon cohérente ;
   revenir à une pression connue et contrôler la répétabilité. A0–A2 restent réservés à de
   futures acquisitions CH et pH et ne sont pas validés par ce test.

**Critère :** A3 est lu sans erreur I²C et la mesure suit la pression. L’acquisition pH/CH n’est
pas couverte par ce test et n’est pas implémentée dans le firmware actuel.

## 8. Lecture DS3231

1. Vérifier que le module est bien l’Adafruit `3013` avec CR1220 et qu’il répond à **`0x68`**.
2. Avec le firmware validé, lire l’heure et la date. Écrire une date/heure connue si le firmware
   de test le permet, puis la relire et comparer.
3. Contrôler que la lecture reste cohérente après plusieurs lectures et que SDA/SCL/VCC/GND sont
   bien ceux de J7. Les broches BAT, 32K, SQW et RST ne sont pas câblées sur la carte fille.
4. Contrôler hors tension la présence et la polarité de la pile CR1220. Si le firmware et la
   procédure du module le permettent, vérifier ensuite la conservation de l’heure après une
   coupure de l’alimentation principale ; ne pas ajouter de seconde pile sur BAT.

**Critère :** l’horloge est lue et reste cohérente, avec une pile CR1220 correctement installée.
Un module ZS-042 n’est pas un substitut accepté pour ce PCB.

## 9. Tests des quatre relais et mesures de commande

### 9.1 Off/on fonctionnel

Utiliser le firmware validé qui pilote le MCP23017. Avant de configurer GPA0–GPA3 en sorties, il
doit écrire ces quatre bits à **HIGH dans le latch**, car le latch reset à 0. Conserver la
correspondance et la logique active LOW :

| Commande | Relais | État off | État on |
|---|---|---|---|
| GPA0 → IN1 | Filtration | HIGH / off | LOW / on |
| GPA1 → IN2 | pH | HIGH / off | LOW / on |
| GPA2 → IN3 | CH | HIGH / off | LOW / on |
| GPA3 → IN4 | Lumière | HIGH / off | LOW / on |

1. Contacts de puissance hors tension ou charge basse tension sécurisée, mettre tous les relais
   off et vérifier qu’aucun n’est activé.
2. Commander chaque relais on puis off individuellement. Observer le bon relais, son indicateur
   et, si possible, l’état de son contact avec un moyen de mesure sécurisé. Vérifier qu’aucun
   autre relais ne change.
3. Répéter avec les quatre relais on puis tous off, puis recommencer avec l’autre contrôleur si
   le firmware séparé le prend en charge.
4. Relever les niveaux `BUF_A1`–`BUF_A4`, `IN1`–`IN4`, `VIN_5V` et `3V3` pendant ces essais.

**Critère :** chacun des quatre relais commute uniquement sur sa commande, avec off = HIGH et
on = LOW, sans commutation parasite. Le module relais reste inchangé.

### 9.2 Niveau bas TXS0108E / U1 et pull-ups

Pour chaque canal, commander le relais correspondant **on** afin de forcer le niveau bas, puis
mesurer au point d’entrée de U1 :

| Canal | Point à mesurer | Broche U1 | Limite requise |
|---|---|---:|---:|
| 1 | `BUF_A1` | 2 | **≤ 0.8 V** |
| 2 | `BUF_A2` | 5 | **≤ 0.8 V** |
| 3 | `BUF_A3` | 9 | **≤ 0.8 V** |
| 4 | `BUF_A4` | 12 | **≤ 0.8 V** |

Mesurer également l’état haut/off et vérifier R8–R11 = 10 kΩ vers `VIN_5V`. Ces mesures constituent
le contrôle des **pull-ups et niveaux bas du TXS0108E** : le TXS0108E ne doit pas laisser un niveau
bas au-dessus de la limite U1. La limite **U1 requirement: ≤ 0.8 V** est la marge retenue pour ce
projet ; la fiche SN74HC125 indique par ailleurs V_IL max = 1,35 V à 4,5 V, ce qui ne dispense pas
de respecter la limite projet plus stricte. Vérifier le niveau haut par rapport à la fiche du
SN74HC125 à la tension VCC réellement mesurée.

**Critère :** les quatre niveaux bas sont ≤ 0.8 V, les niveaux haut/off sont valides et les
pull-ups sont présents. Toute valeur hors limite est un échec à corriger avant libération.

### 9.3 Courant total de sortie U1 et branches `IN1`–`IN4`

Au pire cas de `VIN_5V`, avec le module relais connecté, mesurer le **courant total absorbé par
chaque sortie U1 à l’état on**, et pas seulement le courant dans le fil J12. Sur chaque canal, le
nœud INx alimente deux chemins vers la sortie U1 à LOW : la branche optocoupleur/J12 et le pull-up
R4–R7 vers `VIN_5V`. Les deux courants doivent donc être inclus dans la mesure.

**Méthode préférée — mesure totale avant la séparation R4–R7/J12.** Hors tension, ouvrir la
liaison entre la broche de sortie U1 et le nœud INx, puis insérer l’ampèremètre **en série entre
U1 et ce nœud, avant la séparation vers R4–R7 et J12**. Le courant du pull-up et celui de
l’optocoupleur traversent ainsi tous deux le mètre. Ne pas insérer le mètre uniquement dans le fil
J12 : cette mesure exclurait le courant du pull-up qui circule sur le PCB. Rétablir la liaison
hors tension après l’essai.

| Canal | Insertion exacte de l’ampèremètre, en série | Branches réunies après le mètre |
|---|---|---|
| IN1 | `U1.3 (1Y)` — ampèremètre — nœud `IN1` | R4 vers `VIN_5V` et J12.2 vers l’optocoupleur IN1 |
| IN2 | `U1.6 (2Y)` — ampèremètre — nœud `IN2` | R5 vers `VIN_5V` et J12.3 vers l’optocoupleur IN2 |
| IN3 | `U1.8 (3Y)` — ampèremètre — nœud `IN3` | R6 vers `VIN_5V` et J12.4 vers l’optocoupleur IN3 |
| IN4 | `U1.11 (4Y)` — ampèremètre — nœud `IN4` | R7 vers `VIN_5V` et J12.5 vers l’optocoupleur IN4 |

**Méthode alternative — mesure et somme des deux branches.** Si la liaison U1 ne peut pas être
ouverte, effectuer les branchements hors tension, puis mesurer les deux branches dans les mêmes
conditions on et au même `VIN_5V`. Pour la branche optocoupleur, insérer le mètre en série dans le
fil reliant J12.2 à IN1 du module (pour IN2 : J12.3 à IN2 ; pour IN3 : J12.4 à IN3 ; pour IN4 :
J12.5 à IN4). Pour la branche pull-up du canal considéré, l’insérer entre `VIN_5V` et R4 (IN1),
R5 (IN2), R6 (IN3) ou R7 (IN4), ou entre cette résistance et le nœud INx correspondant. Pour chaque
canal, calculer `I_total = |I_optocoupleur| + |I_Rx|`, sans omettre une autre branche effectivement
présente sur le prototype.

Commander successivement chaque relais on et enregistrer le courant on et off, la valeur de
`VIN_5V` et la méthode/insertion utilisée pour chaque canal.

**Critère : ≤ 6 mA par canal `IN1`–`IN4` au pire cas de `VIN_5V`**, où le courant évalué est le
**courant total de sortie U1**, `I_total = |I_optocoupleur| + |I_Rx|`, et non seulement le courant
de la branche J12. Cette limite inclut l’optocoupleur, le pull-up R4–R7 et tout autre chemin
présent. Ne pas se limiter au calcul approximatif du pull-up ; si une branche n’est pas mesurée,
le gate reste ouvert.

## 10. Preuve d’absence de commutation aux transitions

Installer un moyen d’observation sur les quatre relais (indicateurs et/ou mesure sécurisée des
contacts) et enregistrer les transitions à l’oscilloscope si possible. Pour chaque cycle, partir
de l’état **unpowered / expected-off** : carte et contrôleur non alimentés, contacts de puissance
dans un état sûr. L’état off est à observer pendant la transition, pas à présumer avant le boot.
Après le boot, commander explicitement les quatre relais off pour les essais qui nécessitent cet
état.

| Essai | Procédure | Preuve exigée |
|---|---|---|
| **Power-on** | Mettre sous tension la carte et le contrôleur depuis l’état éteint, avec le module relais connecté et en charge | Aucun relais ne commute pendant la montée de VIN_5V/3V3 et l’initialisation |
| **Power-down** | Couper l’alimentation puis observer jusqu’à décharge complète | Aucun relais ne commute pendant la descente des rails |
| **Controller reset** | Réinitialiser uniquement le contrôleur sans couper la carte, puis recommencer plusieurs fois | Aucun relais ne commute pendant le reset et la réinitialisation du MCP23017 |

Répéter ces trois essais avec chaque adaptateur contrôleur supporté, **un seul connecté à la
fois**, et avec les relais en charge. Vérifier également les cycles après une commande on/off afin
de ne pas masquer un état initial particulier.

**Critère : aucun relais ne commute au power-on, au power-down ou au reset du contrôleur.** Un
clic, un changement de contact ou une impulsion observée est un échec. Les pull-ups et le buffer
toujours actif ne constituent pas une preuve : seul le résultat mesuré clôt ce gate.

## 11. Gates différés à clôturer avec les preuves

Les procédures ci-dessus alimentent les gates suivants, sans les clôturer automatiquement :

- [ ] Pinouts/corps/perçages physiques de tous les modules et connecteurs, style/longueur des
  barrettes, et révision JC2432W328C.
- [ ] Pull-down ADS1115 ADDR et pull-up MCP23017 RESET vérifiés sur les modules réels.
- [ ] Pull-ups/niveaux TXS0108E, `VIN_5V` à U1 pin 14 sous charge, et `BUF_A1`–`BUF_A4` ≤ 0.8 V.
- [ ] Orientation/stabilité du régulateur, courant 3V3, et perçage/ajustement des clips `111501`.
- [ ] Géométrie mécanique d’entrée des câbles et keep-out du bornier relais J12.
- [ ] Préservation de la surcharge du symbole 74HC125 `Value = SN74HC125N` et de son datasheet TI
  lors de tout rafraîchissement, avec ERC/nomenclature revérifiés.
- [ ] Courant total de sortie U1 sur `IN1`–`IN4` ≤ 6 mA au pire cas de `VIN_5V`, mesuré avant la
  séparation R4–R7/J12 ou obtenu en sommant les branches optocoupleur et pull-up.
- [ ] Aucun relais ne commute au power-on, power-down ou controller reset.
- [ ] Capacité/temps de montée I²C à 100 kHz, retour de masse, pull-up équivalent attendu
  ≈ 1,95 kΩ et adresses `0x20`/`0x48`/`0x68` sans conflit.
- [ ] Étiquettes de broches des connecteurs et annotation du support U1 vérifiées ; corrections
  reportées et Gerbers régénérés si nécessaire.
- [ ] Stackup et poids de cuivre confirmés par écrit : 1,6 mm, deux couches FR-4, 1 oz (35 µm)
  par face et finition de surface.

La liste de référence complète est dans [README.md](README.md) et dans le
[readme de fabrication](../../../wiring/ardipool/fabrication/extensionBoard-readme.md).
**La fabrication et la commande restent bloquées jusqu’à la clôture documentée de chaque gate.**
