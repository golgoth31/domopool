# Domopool

## Goal

The goal of this project is to automatise some parts of my pool, mainly the flter pump based on the water temperature. There is also an option to use a ph pump.

## Hardware

The base hardware is an esp32 devkitC.
Other hardware:

- Box: [arduitouch](https://www.az-delivery.de/en/products/az-touch-wandgehauseset-mit-touchscreen-fur-esp8266-und-esp32?_pos=4&_sid=61b662d69&_ss=r)
    - LCD: Ili9341 240x320 RGB touch screen
    - Power: Integrated 5V voltage regulator (input voltage 9 - 35V DC)
    - Built-in piezo buzzer
- Controler: [ESP32 board](https://www.az-delivery.de/en/collections/more-products-4/products/esp32-developmentboard)
- Temperatures (water and ambiant): 2 DS18B20
- Water pressure: GS07381-06 (200PSI) [amazon](https://www.amazon.fr/gp/product/B07YZL36FN/ref=ppx_yo_dt_b_asin_title_o06_s00?ie=UTF8&psc=1)
- RTC: DS3231 [amazon](https://www.amazon.fr/gp/product/B07RDHPYJD/ref=ppx_yo_dt_b_asin_title_o08_s00?ie=UTF8&psc=1)
- ADC: ADS1115 [az-delivery](https://www.az-delivery.de/en/products/analog-digitalwandler-ads1115-mit-i2c-interface?_pos=1&_sid=04886a84e&_ss=r)
- LevelShifter: TXS0108E [az-delivery](https://www.az-delivery.de/en/products/logiklevel-wandler-3-3v-5v?_pos=1&_sid=a0a8086aa&_ss=r)
- Relay: 4-relay module 5V with optocoupler low-level trigger [az-delivery](https://www.az-delivery.de/en/products/4-relais-modul?_pos=2&_sid=34a975ef0&_ss=r)

### Pictures

- The box
![Domopool box](doc/pictures/domopool-box.png)

- The pressure sensor on top of the sand filter
![Domopool pressure sencors](doc/pictures/domopool-press.png)
## Funtionalities

- Read/write configuration from preferences (nvs storage)
- Mesure water temperature, ambiant temperature and water pressure
- Auto-detect DS18B20 (temperature sensors)
- Avaluate filtering time based on day hour and water temperature
- Get/Set values through grpc request
- Set time with ntp
- Send data with mqtt
- alarms on temperatures and pressure
- frost protection
- low/high pressure protection

### Configuration

To ease configuration update 2 front-end are under developement:

- CLI: [https://github.com/golgoth31/domopool-cli](https://github.com/golgoth31/domopool-cli)
- UI: [https://github.com/golgoth31/domopool-cli/tree/master/web](https://github.com/golgoth31/domopool-cli/tree/master/web)

### Temp/filter time

The local table is defined like this:


| Temp  |Hour|0  |1  |2  |3  |4  |5  |6  |7  |8  |9  |10 |11 |12 |13 |14 |15 |16 |17 |18 |19 |20 |21 |22 |23 |
|-------|----|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|
|  t<1  |    | X | X | X | X | X | X | X | X | X | X | X | X | X | X | X | X | X | X | X | X | X | X | X | X |
|1<t<3  |    |   |   |   | X | X |   |   |   |   |   |   |   |   |   |   |   |   |   |   |   |   |   |   |   |
|3<t<6  |    |   |   |   | X | X |   |   |   |   |   |   |   |   |   |   |   |   |   |   |   |   |   |   |   |
|6<t<9  |    |   |   |   |   | X | X |   |   |   |   |   | X |   |   |   |   |   |   |   |   |   |   |   |   |
|  t=6  |    |   |   |   |   | X | X |   |   |   |   |   | X |   |   |   |   |   |   |   |   |   |   |   |   |
|  t=7  |    |   |   |   |   |   | X |   |   |   |   | X | X |   |   |   |   |   |   |   |   |   |   |   |   |
|  t=8  |    |   |   |   |   |   |   |   |   |   |   | X | X |   |   | X |   |   |   |   |   |   |   |   |   |
|  t=9  |    |   |   |   |   |   |   |   |   |   | X | X | X |   |   | X |   |   |   |   |   |   |   |   |   |
|9<t<12 |    |   |   |   |   |   |   |   |   | X | X | X |   |   |   | X |   |   |   |   |   |   |   |   |   |
|12<t<15|    |   |   |   |   |   |   |   |   | X | X | X |   |   |   | X | X |   |   |   |   |   |   |   |   |
|15<t<18|    |   |   |   |   |   |   |   |   | X | X | X |   |   |   | X | X | X |   |   |   |   |   |   |   |
|18<t<21|    |   |   |   |   |   |   |   |   | X | X | X | X |   |   | X | X | X |   |   |   |   |   |   |   |
|21<t<23|    |   |   |   |   |   |   |   |   | X | X | X | X |   |   | X | X | X | X |   |   |   |   |   |   |
|23<t<26|    |   |   |   | X | X |   |   |   | X | X | X | X |   |   | X | X | X | X | X |   |   |   |   |   |
|26<t<28|    |   |   |   | X | X | X |   |   | X | X | X | X |   |   | X | X | X | X | X | X |   |   |   |   |
|28<t<30|    |   |   |   | X | X | X | X |   | X | X | X | X |   |   | X | X | X | X | X | X | X |   |   |   |
|30<t   |    | X | X | X | X | X | X | X | X | X | X | X | X | X | X | X | X | X | X | X | X | X | X | X | X |

Other table exemples:

- from [1](https://pool-technologie.com/fichiers/spec_telechargement/MANUEL%20SIMPLEO-FR.pdf)

- from [https://www.piscine-center.net/gestion-de-la-filtration-et-de-l-electrolyseur.html](https://www.piscine-center.net/gestion-de-la-filtration-et-de-l-electrolyseur.html)

    ![](https://uppict.piscine-center.net/fiche/12832/automateau-gestion-de-la-filtration-et-de-l-electrolyseur-piscine-center-95319400.jpg)

- from [https://www.perfeco-f.fr/index.php/le-perfeco](https://www.perfeco-f.fr/index.php/le-perfeco)

    ![](https://clweb01.hosteur.com/~perfecotest.fr/images/filtration.gif)


## Verification

Verification requires PlatformIO 6.2.0, Bash, Python 3, and a C++17 compiler. Build the ESP32 target first so PlatformIO generates the `.pio` dependencies used by the runtime host runners, then run the host tests:

```sh
# Only creates the file: an existing src/config.h holds your real credentials.
[ -f src/config.h ] || cp src/config.h.sample src/config.h
pio run -e esp32dev
scripts/run_host_tests.sh
```

### Known limits

- The checks above run on a host. ADS1115/DS18B20/DS3231 failures have not been tested on hardware.
- pH and chlorine acquisition is not implemented: `metrics.ph` and `metrics.ch` are never measured, and the `filter`, `ch` and `ph` alarms are never raised.

## Safety behaviour

- A high or low pressure trip stops the pumps and stays latched until `POST /api/v1/alarms/reset` or a reboot. Fix the cause first: the pump restarts if it is still requested.
- `wp_broken` keeps the pumps off while the pressure sensor cannot be read or, with the filter off and `auto_cal` enabled, reads below its idle voltage. It clears when the sensor works again. Only an explicit request disables pressure protection.
- Losing the water temperature probe stops filtration, except when the ambient probe reports frost. Losing the ambient probe only disables ambient frost detection. Failed probes are read again about every 30 seconds.
- The MQTT topic `domopool/alarms` also reports `twaterFault`, `tambFault` and `storage` (a settings write failed since the last boot).

## API changes

- All `POST` routes and `/api/v1/config` require HTTP Basic authentication (user `domopool`, password `otaPassword`).
- The wildcard CORS headers are no longer sent. A web UI must be served by the controller itself (`/ui/`) or through a proxy.
- `wp/set` and `limits/set` keep the current value of omitted `v_accuracy`, `adc_pin`, `threshold`, `threshold_accuracy`, `vmin`/`vmax` (both omitted) and `wp_0_derive`. Proto3 does not distinguish an omitted field from zero.
- `relay` accepts `filter`, `ch`, `ph` and `all`; `pump/time` accepts `dynamic`, `half_day` and `full_day`. Other values return 400.
- `200` means that a command was queued. It is applied by the main loop.

## ToDo

- set hour if ntp and rtc are not ok
- add Hbridge driver for peristaltic pump (ph)
- add ability to redefine filter pump steps
