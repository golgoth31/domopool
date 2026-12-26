# Audit et correction du firmware Domopool

Date : 2026-12-26  
Statut : conception validée en conversation, en attente de revue écrite

## Objectif

Analyser le firmware ESP32 Domopool et corriger les défauts de compilation, de correctness, de sécurité, de fiabilité et de vérifiabilité détectés dans le code actuel.

## Périmètre et contraintes

- Périmètre : `src/`, `lib/`, `platformio.ini`, les tests et la CI.
- Les fichiers de câblage sont uniquement signalés si une incohérence est confirmée.
- L’API et le protocole `domopool-proto` sont conservés.
- Les changements de comportement sont limités aux corrections de sécurité explicitement retenues : authentification des commandes sensibles, upload contrôlé et protection physique des relais.
- Aucun refactoring cosmétique ou changement fonctionnel non lié n’est introduit.

## Constats prioritaires à confirmer par la baseline

1. La protection haute pression est inactive et les alarmes basse/haute pression ne sont pas correctement réinitialisées dans `lib/Apump` et `lib/Asensors`.
2. Les commandes réseau critiques et l’upload SPIFFS sont exposés sans authentification ni contrôle suffisant dans `lib/Anetwork`.
3. Les lectures ADS1115 et DS18B20 peuvent laisser des mesures obsolètes alimenter les alarmes et les commandes.
4. L’accès au `domopool_Config` depuis HTTP et depuis `loop()` présente un risque de concurrence.
5. Les durées de filtration et d’injection utilisent l’horloge NTP/RTC au lieu d’un compteur monotone.
6. Le parsing HTTP, la progression OTA, les publications MQTT et certaines copies de chaînes sont fragiles.
7. La configuration NVS et les messages protobuf ne sont pas validés suffisamment, avec des risques de division par zéro et de débordement.
8. Le projet ne contient aucun test source et sa CI Travis est entièrement commentée.

## Approches écartées

- **Refonte structurelle immédiate** : trop de changements et de risques de régression pour le premier cycle.
- **Audit sans correction** : ne répond pas à la demande de correction.

La stratégie retenue est une correction incrémentale et priorisée, avec une refonte ciblée uniquement si la baseline révèle un problème structurel bloquant.

## Conception validée

- Conserver les modules existants et leurs interfaces publiques.
- Faire du `loop()` le seul point d’application des commandes réseau critiques afin d’éviter les accès concurrents à la configuration.
- Invalider les mesures lorsque leur acquisition échoue, puis conditionner les alarmes et commandes de pompes à des données fraîches. La sonde d’air ne sert qu’au hors-gel : sa perte n’arrête pas la filtration, et un hors-gel valide reste actif sans sonde d’eau.
- Verrouiller les déclenchements haute/basse pression jusqu’à l’acquittement des alarmes, et ne jamais désactiver automatiquement la protection.
- Remplacer les durées relatives fondées sur l’horloge NTP/RTC par un compteur monotone, sans changer le format persisté. Exception : `forceStartTime` contient désormais une valeur `millis()`, remise à zéro au démarrage.
- Sécuriser les endpoints sensibles et l’upload, en conservant les réponses compatibles pour les clients existants lorsque possible. Exception volontaire : les en-têtes CORS génériques (`Access-Control-Allow-*: *`) sont supprimés, car ils exposaient les commandes à n’importe quelle page web ; l’UI doit être servie par le contrôleur.
- Ajouter des tests hôtes pour la logique pure et conserver le build ESP32 comme validation d’intégration.

## Lots d’implémentation

1. **Baseline** : build ESP32, inventaire des warnings et reproduction des défauts.
2. **Sécurité physique et réseau** : pression haute/basse, authentification, upload et OTA.
3. **Fiabilité** : fraîcheur des capteurs, validation des configurations, parsing HTTP et MQTT.
4. **Concurrence et temps** : ownership de la configuration et compteurs monotones.
5. **Défauts secondaires** : affichage, watchdog, persistance et documentation.

Chaque lot sera accompagné de tests pertinents. La fin sera validée par les tests, le build ESP32 et une revue du diff. Les points impossibles à vérifier sans carte seront explicitement documentés.

## Critères de réussite

- Le build ESP32 de référence est reproduit ou ses blocages sont expliqués.
- Les défauts détectés sont corrigés ou documentés comme nécessitant du matériel ou une décision fonctionnelle.
- Les tests ajoutés passent et le build ESP32 final passe.
- Le diff ne contient pas de changement non lié au périmètre validé.
