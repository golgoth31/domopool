# Firmware Domopool — inventaire fonctionnel

**Commit analysé :** `fcee9d30e5b3fd36330393c50bd6db65ed24a502`

**Date du commit :** 13 novembre 2022

**Méthode :** extraction et lecture du snapshot complet du commit, et non du diff.

**Périmètre :** `src/`, `lib/`, `platformio.ini`, `README.md` et fichiers de configuration du commit.

> **Annexe historique :** ce document décrit exclusivement le commit `fcee9d30e5b3fd36330393c50bd6db65ed24a502`. Pour le code actuel de `main`, se référer au [README](../README.md) et à l’[inventaire actuel](firmware-functionalities.md).
>
> Le schéma `domopool.pb.h` est fourni par la dépendance externe `domopool-proto`, absente du snapshot. Les types protobuf sont donc identifiés ci-dessous, mais leur définition complète ne fait pas partie de ce commit. Le fichier `src/config.h`, contenant les identifiants Wi-Fi, est également absent : seul `src/config.h.sample` est présent.

## 1. Synthèse

Le firmware est une application Arduino/ESP32 qui automatise la filtration d’une piscine et pilote plusieurs relais. Il combine :

- la mesure de la température de l’eau, de la température ambiante et de la pression de l’eau ;
- une filtration automatique dynamique selon l’heure et une température d’eau mémorisée, avec des modes demi-journée et journée complète ;
- le pilotage manuel ou forcé des relais filtration, CH et pH, ainsi que la commande forcée de la lumière ;
- une injection pH temporisée et une activation CH liée à la température mémorisée ;
- la persistance de la configuration dans la NVS via `Preferences` ;
- une interface tactile ILI9341, un buzzer et des indicateurs d’état ;
- Wi-Fi, un serveur HTTP, une interface web statique SPIFFS, des API protobuf Nanopb et une mise à jour OTA ;
- la publication de mesures, d’états et d’alarmes vers MQTT ;
- la synchronisation NTP et la gestion d’une horloge DS3231 ;
- des alarmes de température, de pression, de matériel et de réseau.

Le README du commit donne une vue générale, mais l’implémentation est plus large. Il contient aussi des fonctionnalités annoncées qui ne sont pas réellement appliquées, notamment l’arrêt du filtre sur pression haute.

## 2. Architecture du firmware

| Module | Fichiers | Responsabilité principale |
|---|---|---|
| Point d’entrée | `src/main.cpp` | Initialisation du matériel, ordonnanceur du `loop()`, watchdog et redémarrage |
| Configuration | `lib/Aconfig/src/Aconfig.cpp`, `.h` | Configuration NVS, commandes de relais, limites, sérialisation JSON |
| Capteurs | `lib/Asensors/src/Asensors.cpp`, `.h` | DS18B20, ADS1115, températures, pression et calibrage |
| Pompe et relais | `lib/Apump/src/Apump.cpp`, `.h` | Filtration, CH, pH, lumière et tables horaires |
| Réseau | `lib/Anetwork/src/Anetwork.cpp`, `.h` | Wi-Fi, HTTP, API, UI SPIFFS, OTA et MQTT |
| Affichage | `lib/Adisplay/src/Adisplay.cpp`, `.h` | LCD tactile, boutons, indicateurs et buzzer |
| Temps | `lib/Atime/src/Atime.cpp`, `.h` | NTP, DS3231, TimeLib et formatage date/heure |

La configuration du build cible `esp32dev` avec le framework Arduino. Les dépendances principales sont PlatformIO Espressif32, DallasTemperature/OneWire, TFT_eSPI, ADS1X15, RTC, PubSubClient, ESPAsyncWebServer, Nanopb, ArduinoJson et TimeLib.

## 3. Matériel et broches utilisées par le code

| Fonction | Broche ou paramètre |
|---|---|
| Bus OneWire des DS18B20 | GPIO 25 |
| Relais filtration | GPIO 13 |
| Relais pH | GPIO 32 |
| Relais CH | GPIO 33 |
| Relais lumière | GPIO 16 |
| I²C ADS1115 et DS3231 | SDA GPIO 26, SCL GPIO 27 |
| Canal pression ADS1115 | `pressure_adc_pin = 3` |
| Buzzer | GPIO 21 |
| LCD ILI9341 | MISO 19, MOSI 23, SCLK 18, CS 5, DC 4, RST 22 |
| Tactile | CS 14, IRQ 2 |
| Rétroéclairage LCD | GPIO 15, configuré par TFT_eSPI |

Les relais filtration, CH, pH et lumière sont commandés en **niveau bas** (`LOW` pour activation). Le matériel de référence décrit dans le README est un ESP32 DevKitC avec écran ArduiTouch, deux DS18B20, un ADS1115, une DS3231 et un module de relais.

## 4. Fonctionnalités implémentées

### 4.1 Configuration persistante

- Ouverture du namespace NVS `domopool` avec `Preferences`.
- Chargement des valeurs par défaut au premier démarrage, puis rechargement des préférences dans la structure `domopool_Config`.
- Recharge de la configuration toutes les environ 2 secondes dans la boucle principale.
- Sauvegarde via `config2pref()`/`saveConfiguration()` et via les endpoints HTTP.
- Trois namespaces de persistance sont utilisés :
  - `domopool` : configuration générale, réseau, capteurs, limites et commandes ;
  - `pump` : température d’eau mémorisée, horodatage CH et durée CH ;
  - `sensors` : adresses des sondes DS18B20.
- Commandes de relais manuel/automatique : démarrage, arrêt, durée forcée partagée, retour au mode automatique et changement de programme de filtration.
- Réinitialisation de la configuration et demande de redémarrage.
- Activation/désactivation de MQTT et changement de son serveur.
- Réglage des limites, des capteurs analogiques et des paramètres ADC.

Les valeurs par défaut importantes sont notamment : NTP `fr.pool.ntp.org`, MQTT `192.168.10.201`, mode automatique actif, MQTT désactivé, capteurs pH/CH/pression désactivés, résolution DS18B20 12 bits, seuil pH 7,4, température minimale d’eau 2 °C, température maximale d’eau 30 °C et température ambiante minimale 0 °C.

### 4.2 Capteurs de température

- Initialisation du bus OneWire et des DS18B20.
- Détection et enregistrement des adresses des sondes `twout`, `tamb` et, optionnellement, `twin`.
- Lecture de la température de sortie d’eau (`twout`).
- Moyenne de `twout` et `twin` lorsque le second capteur d’eau est activé.
- Lecture de la température ambiante (`tamb`).
- Réglage de la résolution et de l’attente de conversion.
- Mode de test capable de substituer des valeurs simulées, mais désactivé pendant l’initialisation de ce commit.
- Alarmes de gel de l’eau, de gel ambiant et de température d’eau haute.

### 4.3 Pression de l’eau et ADS1115

- Initialisation de l’ADS1115 en I²C avec gain, débit et mode configurables.
- Lecture du canal de pression et conversion en tension à chaque cycle, **même lorsque `wp_enabled=false`**.
- `wp_enabled` conditionne l’application automatique de `wp_low` et l’affichage ; il ne désactive ni l’acquisition, ni le calibrage, ni la mise à jour des alarmes.
- `metrics.wp` est calculé comme `(wp_volt - threshold) * 4`, puis le code tente de le convertir en valeur absolue si la valeur est négative. Les comparaisons haute/basse portent sur cette valeur transformée, pas sur la tension brute. Le schéma protobuf étant externe, le signedness du champ doit être vérifié dans sa version correspondante ; le schéma utilisé par le build courant le déclare `uint32`.
- Affichage de la pression en bar après division par `v_accuracy`.
- Activation/désactivation de la pression depuis l’écran tactile ou l’API.
- Le calibrage est appelé lorsque le filtre est arrêté, que `auto_cal` est actif et que la valeur transformée dépasse `wp_0_derive`. Dans cette révision, la condition `wp_volt > l_min || wp_volt < l_max` est toujours vraie lorsque `l_min <= l_max` : la branche de succès est donc systématiquement prise.
- Alarmes de pression haute, pression basse et capteur cassé. `wp_low` et `wp_high` ne sont pas effacés sur le chemin normal : ils restent actifs jusqu’à `/api/v1/alarms/reset` ou un redémarrage.
- En **mode automatique uniquement**, `wp_low` avec `wp_enabled=true` arrête le filtre et CH. En manuel/forcé, `wp_low` ne les arrête pas.

### 4.4 Filtration automatique et manuelle

Trois programmes automatiques, plus un mode manuel/forcé, sont disponibles :

| Mode | Comportement |
|---|---|
| `dynamic` | Table horaire de 31 lignes indexée par la température d’eau mémorisée, tronquée en entier |
| `half_day` | Filtration de 08:00 à 20:59 inclus, soit les heures 8 à 20 |
| `full_day` | Filtration sur les 24 heures |
| Manuel/forcé | Les drapeaux `force_filter`, `force_ch` et `force_ph` pilotent les relais ; la durée forcée partagée peut être exprimée en minutes |

En mode automatique, le filtre est également forcé On en cas de gel de l’eau, de gel ambiant, de température d’eau haute ou de mode `recover`, sous réserve ensuite de la protection basse pression. Le changement de programme automatique n’est réévalué qu’au changement d’heure, sauf demande `force_check`.

#### Table dynamique réellement présente dans `Apump.cpp`

Les heures ci-dessous sont les heures pour lesquelles la table vaut `1`.

| Température mémorisée indexée | Heures de filtration |
|---|---|
| 0–1 | 0–23 |
| 2–5 | 3, 4 |
| 6 | 4, 5, 11 |
| 7 | 5, 10, 11 |
| 8 | 10, 11, 14 |
| 9 | 9, 10, 11, 14 |
| 10–11 | 9, 10, 11, 14, 15 |
| 12–14 | 9, 10, 14, 15, 16 |
| 15–17 | 9, 10, 14, 15, 16, 17 |
| 18–20 | 9, 10, 11, 14, 15, 16, 17 |
| 21–22 | 9, 10, 11, 14, 15, 16, 17, 18 |
| 23–25 | 3, 4, 9, 10, 11, 14, 15, 16, 17, 18, 19 |
| 26–27 | 3, 4, 5, 9, 10, 11, 14, 15, 16, 17, 18, 19, 20 |
| 28–29 | 3, 4, 5, 6, 9, 10, 11, 14, 15, 16, 17, 18, 19, 20, 21 |
| 30 | 0–23 |

La température mémorisée sert aussi de référence pour mettre à jour la stratégie de filtration. Elle est persistée dans le namespace `pump`.

**Risque de table :** l’index est un `int8_t` issu de la température tronquée, sans vérification de bornes. Une valeur inférieure à 0 ou supérieure à 30 provoque un accès hors limites à `tabDynamic`.

### 4.5 Relais CH, injection pH et lumière

- **CH en mode automatique :** activé avec le filtre lorsque la température d’eau mémorisée atteint `ch_t_high` (défaut 15 °C), sinon désactivé. `ch_enabled` ne conditionne pas ce relais. En mode manuel, il suit `force_ch`, mais reste subordonné au filtre On.
- **pH :** cycle de 600 secondes. Le code sélectionne 0 s si `pH <= seuil`, 120 s si `seuil < pH <= seuil+0.15`, 300 s si `seuil+0.15 < pH <= seuil+0.30`, 450 s si `seuil+0.30 < pH <= seuil+0.45`, et 600 s si `pH > seuil+0.45`. `setPhState()` n’est appelée que lorsque `ph_enabled=true` ; le pilotage pH, y compris `force_ph`, est donc conditionné par cette option.
- Le relais pH n’est activé que si le filtre est On, soit automatiquement pendant une injection, soit manuellement avec `force_ph` lorsque `ph_enabled=true`.
- **Limite importante :** aucune acquisition analogique pH/CH n’est implémentée dans ce snapshot. Les champs `metrics.ph` et `metrics.ch` ne sont pas renseignés par une fonction de mesure ; la logique de pilotage existe, mais la chaîne de mesure pH/CH est incomplète.
- **Métriques CH incomplètes :** `underChTempDuration` n’est jamais mis à jour et `overChTempDuration` est seulement chargé/réinitialisé au boot, pas mesuré en continu.
- **Lumière :** activation forcée par `forceLight`, sans programmation automatique dans ce snapshot.
- Les commandes de relais peuvent activer le filtre, CH, pH ou l’ensemble des relais. Une seule durée et un seul horodatage partagés sont persistés ; CH, pH et « all » forcent aussi le filtre. À expiration, `stopRelay(filter)` efface les drapeaux `forceFilter`, `forceCH` et `forcePH` : il n’y a pas de minuterie indépendante par relais.

### 4.6 Heure, NTP et RTC

- Configuration NTP avec serveur, fuseau horaire et heure d’été.
- Initialisation et lecture d’une DS3231 sur le bus I²C partagé.
- Choix du provider de synchronisation TimeLib entre NTP et RTC.
- Synchronisation NTP et mise à jour de la RTC lorsque celle-ci est disponible.
- Resynchronisation périodique toutes les environ 30 minutes.
- Affichage de la date et de l’heure, et publication d’un timestamp ISO-like dans les métriques MQTT.

### 4.7 Wi-Fi, HTTP, interface web et OTA

- Connexion Wi-Fi avec les identifiants compilés depuis `config.h`.
- Récupération et affichage de l’adresse IP, de la passerelle, du DNS et du masque.
- Serveur HTTP asynchrone sur le port 80.
- Interface web statique servie depuis SPIFFS, avec possibilité d’envoyer des fichiers via `/ui/upload`.
- Redirection `/bundle.js` vers `/ui/bundle.js` et service du favicon SPIFFS.
- Mise à jour OTA ArduinoOTA, hostname `domopool`, mDNS activé, port par défaut 3232.
- Affichage de la progression OTA sur l’écran.
- Redémarrage demandé par l’API et redémarrage effectif dans la boucle principale.
- CORS ouvert (`Access-Control-Allow-Origin: *`) et gestion des requêtes `OPTIONS`.

L’API n’est pas un serveur gRPC : elle utilise des requêtes HTTP dont les corps et certaines réponses sont des messages protobuf encodés avec Nanopb.

### 4.8 MQTT

- Connexion MQTT sur le port 1883 avec un identifiant client aléatoire `domopool-<hex>`.
- Activation/désactivation depuis la configuration ou l’API.
- Réessai de connexion lorsque Wi-Fi et MQTT sont actifs.
- Publication JSON de quatre thèmes : métriques, états, alarmes et températures.
- Callback de réception qui journalise les messages, mais aucun abonnement aux commandes MQTT n’est configuré dans ce snapshot.

### 4.9 Affichage et interaction tactile

- Initialisation de l’ILI9341 et calibration tactile fixe.
- Écran de démarrage avec barre de progression.
- Page principale avec températures, pH, pression, date, heure, IP et états des services.
- Codes couleur pour les températures, le pH, la pression, les relais et les services.
- Boutons tactile `Dyn`, `Half`, `Full`, `Filter`, `Ch` et zone de pression.
- Bouton `Ph` affiché, mais aucune gestion tactile de ce bouton dans `displayPressed()`.
- Bip de confirmation au toucher avec fréquence et durée configurables.
- Indicateurs `NET`, `MQTT` et `TIME`/NTP/RTC.

### 4.10 Alarmes et protections

| Alarme ou état | Déclencheur dans le code | Effet |
|---|---|---|
| `tw_frost` | `twater < tw_min` | Force le filtre On en automatique |
| `tamb_frost` | `tamb <= tamb_min` | Force le filtre On en automatique |
| `tw_high` | `twater >= tw_max` | Force le filtre On en automatique |
| `wp_low` | Filtre On et `metrics.wp` transformé ≤ `wp_min`, après un temps de blanking | En mode automatique et si la pression est activée, arrête filtre et CH ; aucun effet en manuel/forcé ; alarme latchée |
| `wp_high` | `metrics.wp` transformé ≥ `wp_max` | Alarme enregistrée/publiée et latchée ; l’arrêt du filtre est commenté |
| `wp_broken` | Échec de la procédure de recalibrage pression | Désactive la pression dans la branche d’erreur |
| `ads1115.not_connected/not_started/not_ready` | Erreurs ADS1115 | Drapeaux internes ; une partie n’est pas exportée dans JSON |
| `rtc` / `ntp` | Présence ou synchronisation des sources de temps | Indicateurs affichés et états MQTT |
| `mqtt.*` | Échec de publication | Drapeaux internes ; les champs correspondants sont commentés dans l’export JSON |
| `reboot` | Demande de redémarrage | Redémarrage ESP32 au passage suivant de la boucle |

## 5. API HTTP du firmware

Les corps des endpoints API disposant d’un décodeur protobuf sont décodés avec Nanopb. Les routes `POST` sans décodeur protobuf, dont `/ui/upload` (multipart), sont gérées séparément. Les réponses `GET /` et `GET /api/v1/config` sont des messages protobuf binaires servis avec le type `text/plain`. Les types exacts sont ceux du schéma externe `domopool-proto`.

| Méthode et chemin | Corps / réponse | Action |
|---|---|---|
| `GET /` | Réponse protobuf `domopool_Infos` | Informations carte, date de compilation et versions des bibliothèques |
| `GET /favicon.*` | Image SPIFFS | Favicon |
| `GET /bundle.js` | Redirection | Redirige vers `/ui/bundle.js` |
| `GET /ui/...` | Fichiers SPIFFS | Interface web statique, `index.html` par défaut |
| `POST /ui/upload` | Upload de fichier | Écrit le fichier dans SPIFFS |
| `POST /api/v1/relay` | `domopool_Relay` | Démarre ou arrête un relais ; la durée partagée expire via `stopRelay(filter)` et efface les états forcés filtre/CH/pH |
| `POST /api/v1/auto/disable` | — | Désactive le mode automatique |
| `POST /api/v1/pump/time` | `domopool_Pump` | Change le programme dynamique/demi-journée/journée complète |
| `POST /api/v1/mqtt/set` | `domopool_Mqtt` | Change le serveur MQTT |
| `POST /api/v1/mqtt/enable` | — | Active MQTT |
| `POST /api/v1/mqtt/disable` | — | Désactive MQTT |
| `POST /api/v1/sensors/reset` | — | Efface les adresses DS18B20 ; leur enregistrement n’est relancé qu’à la réinitialisation du matériel au boot |
| `POST /api/v1/alarms/reset` | — | Réinitialise les alarmes en mémoire |
| `POST /api/v1/wp/set` | `domopool_AnalogSensor` | Configure le capteur de pression d’eau |
| `POST /api/v1/wp/enable` | — | Active la pression d’eau |
| `POST /api/v1/wp/disable` | — | Désactive la pression d’eau |
| `POST /api/v1/adc/set` | `domopool_Sensors` | Configure mode, gain et débit de l’ADC |
| `POST /api/v1/limits/set` | `domopool_Limits` | Met à jour les limites |
| `POST /api/v1/reboot` | — | Sauvegarde puis demande un redémarrage |
| `GET /api/v1/config` | Réponse protobuf `domopool_Config` | Retourne la configuration courante |
| `POST /api/v1/config/reset` | — | Demande un redémarrage au prochain cycle ; au boot, réinitialise la configuration par défaut |

Choisir le programme de filtration déjà actif bascule également le mode automatique (`setPumpTime()`). La réinitialisation des alarmes ne concerne que la structure en mémoire ; les alarmes peuvent être recalculées au cycle suivant.

Des fonctions de configuration pH et CH existent dans `Aconfig`, mais aucun endpoint HTTP dédié à leur enregistrement n’est enregistré dans `Anetwork.cpp`.

## 6. Topics et charges MQTT

| Topic | Contenu JSON | Fréquence dans `main.cpp` |
|---|---|---|
| `domopool/metrics` | `overChTempDuration`, `underChTempDuration`, `ch`, `ph`, `wp`, `wpVolt`, `time` | Toutes les environ 2 s |
| `domopool/states` | `filterOn`, `phOn`, `chOn`, `automatic`, `startup`, `ntp`, `rtc`, `netActive`, `lightOn`, `dynamic`, `halfDay`, `fullDay` | Toutes les environ 2 s |
| `domopool/alarms` | `ch`, `filter`, `ph`, `rtc`, `tambFrost`, `twFrost`, `wpBroken`, `wpHigh`, `wpLow`, `wpValue`, `reboot` | Toutes les environ 2 s |
| `domopool/temps` | `tamb`, `twater`, `hour`, `savedTwater` | Au démarrage et toutes les environ 10 min |

Les échecs de publication positionnent des drapeaux d’alarme MQTT. Les remises à zéro de ces drapeaux après une publication réussie sont commentées.

## 7. Ordonnanceur et watchdog

| Événement | Périodicité approximative | Action |
|---|---|---|
| Tactile et réseau | À chaque passage du `loop()` | Gestion des touches, OTA, MQTT et état Wi-Fi |
| Lecture pression, affichage, relais et publications | Toutes les 2 s | `pref2config`, lumière, pression, filtres, pH et MQTT |
| Fin du démarrage | Environ 10 s | Masquage de l’écran de progression et passage à la page principale |
| Lecture DS18B20 forcée | Toutes les 30 s si `force_filter` | Rafraîchit les températures |
| Lecture DS18B20 automatique | Toutes les 10 min si `automatic` | Rafraîchit les températures |
| Publication MQTT des températures | Toutes les 10 min, quel que soit `automatic` | Publie `domopool/temps` |
| Réseau et temps | Toutes les 30 min | Redémarre le réseau s’il est down et resynchronise le temps |
| Watchdog | Délai par défaut 60 s | Réinitialisé à chaque cycle de 2 s ; délai configurable via `wdtDuration` |

## 8. Réglages et limites de configuration

| Groupe | Clés NVS principales et valeurs par défaut |
|---|---|
| Global | `ack_tone=4000`, `ackDuration=100`, `wdtDuration=60`, `serialOut=true`, `displayStartup=false`, `forceLight=false`, `BacklightTime=30000` |
| Réseau | `ntp_server=fr.pool.ntp.org`, `mqtt_server=192.168.10.201`, `dayLight=3600`, `timeZone=3600`, `dhcp=true`, `allowPost=true`, `mqtt_enabled=false` |
| pH | `ph_enabled=false`, `ph_threshold=7.4`, `ph_adc_pin=2`, `ph_auto_cal=true` |
| CH | `ch_enabled=false`, `ch_adc_pin=1`, `ch_auto_cal=true` |
| Pression | `wp_enabled=false`, `wp_threshold=500000`, `wp_vmin=500000`, `wp_vmax=4500000`, `v_accuracy=1000000`, `wp_adc_pin=3`, `wp_auto_cal=true` |
| Températures | `twin_enabled=false`, `tempResolution=12`, `precisonFact=10`, `waitConvertion=true` ; `twout` et `tamb` sont forcés activés |
| ADC | `adcMode=1`, `adcDatarate=1`, `adcGain=1` |
| Pompe | `auto=true`, `forceFilter=false`, `forcePH=false`, `forceCH=false`, `recover=false`, `forceDuration=0` |
| Limites | `wp_min=200000`, `wp_max=2000000`, `tw_min=2`, `tw_max=30`, `tamb_min=0`, `ch_t_high=15`, `ch_t_low=14`, `ch_wait_allow=24`, `ch_wait_deny=24`, `wp_0_derive=10000` |

## 9. Limites propres à cette révision

Les éléments suivants décrivent des comportements observés dans le snapshot `fcee9d30` :

1. **Protocole :** le README de cette révision mentionne du gRPC ; le code expose HTTP + protobuf Nanopb.
2. **Pression :** l’acquisition et les alarmes fonctionnent même avec `wp_enabled=false` ; `wp_low` et `wp_high` sont latchés. L’arrêt sur pression haute est commenté, et `wp_low` n’arrête le filtre qu’en mode automatique. Les comparaisons utilisent `metrics.wp` après transformation.
3. **Détection DS18B20 :** les clés Preferences cumulatives sont utilisées de façon cohérente pour l’écriture et la lecture, mais `checkAddress()` réinitialise `ret` à chaque octet ; le résultat correspond donc à la comparaison du dernier octet.
4. **Calibrage pression :** la condition `wp_volt > l_min || wp_volt < l_max` est tautologique lorsque `l_min <= l_max` ; la branche de succès de `autoWPThreshold()` est donc systématiquement prise.
5. **Requêtes HTTP fractionnées :** les handlers copient les chunks sans tenir compte de `index`, ce qui peut corrompre les corps protobuf multi-parties.
6. **MQTT entrant :** `mqttClient.loop()` est commenté et aucun abonnement de commande n’est fait.
7. **Tactile et activation pH :** le bouton est dessiné mais n’est pas géré, et `setPhState()` n’est appelée que si `ph_enabled=true`.
8. **Acquisition pH/CH et métriques CH :** `metrics.ph` et `metrics.ch` ne sont pas alimentés par une mesure ; `ch_enabled` ne conditionne pas le relais CH ; `underChTempDuration` n’est jamais mis à jour et `overChTempDuration` n’est pas mesuré en continu.
9. **Index dynamique :** la température mémorisée tronquée est utilisée sans borne dans `tabDynamic` ; les valeurs hors 0–30 provoquent un accès hors limites.
10. **Paramètres chargés mais peu ou pas utilisés :** `BacklightTime`, `dhcp`, `allowPost`, `ch_wait_before_deny` et plusieurs champs CH/pH ne pilotent pas directement le comportement dans ce snapshot.
11. **TODO du README :** le driver H-bridge de la pompe péristaltique pH, la possibilité de redéfinir les étapes de filtration et la gestion de l’heure si NTP et RTC ne sont pas disponibles restent à faire.
12. **Tests et build :** le commit ne contient pas de tests fonctionnels exploitables et la configuration Travis est commentée. Cette analyse est statique, sans compilation ni test matériel.
