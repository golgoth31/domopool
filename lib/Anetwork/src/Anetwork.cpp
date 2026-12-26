#include "Anetwork.h"
#include "MqttPublication.h"
#include "NetworkAuthorization.h"
#include "NetworkCommands.h"
#include "ProtobufBodyBuffer.h"
#include <SafetyConfigValidation.h>

#include <atomic>
#include <string>
#include <vector>

#ifdef HOST
#include <FreeRTOS.h>
#include <semphr.h>
#else
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#endif

WiFiClient espClient;
PubSubClient mqttClient(espClient);
AsyncWebServer server(80);
IPAddress MQTTServer;
const char *localIP;
byte mac[] = {0xDE, 0xAD, 0xBE, 0xEF, 0xFE, 0xED};
int ip1, ip2, ip3, ip4;
int8_t OTAdot = 0;
bool wifiEnabled = true;
static const char *otaPassword = nullptr;
static std::atomic<bool> postEnabled{true};
domopool_Config configSnapshot;
static SemaphoreHandle_t configSnapshotMutex = nullptr;
static unsigned long lastMqttReconnectMs = 0;
static bool uiStorageReady = true;
static const unsigned long MQTT_RECONNECT_INTERVAL_MS = 5000;

static bool ensureConfigSnapshotMutex()
{
    if (configSnapshotMutex == nullptr)
    {
        configSnapshotMutex = xSemaphoreCreateMutex();
    }
    return configSnapshotMutex != nullptr;
}

static bool takeConfigSnapshotMutex()
{
    if (!ensureConfigSnapshotMutex())
    {
        return false;
    }
    return xSemaphoreTake(configSnapshotMutex, portMAX_DELAY) == pdPASS;
}

void setOtaPassword(const char *password)
{
    otaPassword = password;
}

static bool authorizeRequest(AsyncWebServerRequest *request)
{
    return authorizeNetworkRequest(request, otaPassword,
                                   postEnabled.load(std::memory_order_acquire));
}

static void sendNetworkCommandResponse(AsyncWebServerRequest *request, NetworkCommandType type,
                                       int8_t relay = 0, uint32_t duration = 0)
{
    request->send(enqueueNetworkCommand(type, relay, duration) ? 200 : 503);
}

template <typename Payload>
static void sendNetworkPayloadCommandResponse(AsyncWebServerRequest *request,
                                              NetworkCommandType type,
                                              const Payload &payload)
{
    request->send(enqueueNetworkCommand(type, payload) ? 200 : 503);
}

void callback(char *topic, byte *payload, unsigned int length)
{
    Serial.print("[MQTT] Message arrived [");
    Serial.print(topic);
    Serial.print("] ");
    for (int i = 0; i < length; i++)
    {
        Serial.print((char)payload[i]);
    }
    Serial.println();
}

struct UiUploadState
{
    bool finished;
    bool failed;
    bool backupCreated;
    char temporaryPath[64];
    char backupPath[259];
    char destinationPath[257];
};

static UiUploadState *uiUploadState(AsyncWebServerRequest *request)
{
    return static_cast<UiUploadState *>(request->_tempObject);
}

static void rollbackUiUploadBackup(UiUploadState *state)
{
    if (state == nullptr || !state->backupCreated || state->finished)
    {
        return;
    }
    if (SPIFFS.rename(state->backupPath, state->destinationPath))
    {
        state->backupCreated = false;
    }
    else
    {
        Serial.printf("[UI] could not restore %s, it will be retried\n", state->destinationPath);
    }
}

static void discardUiUploadBackup(UiUploadState *state)
{
    if (state == nullptr || !state->backupCreated)
    {
        return;
    }
    if (SPIFFS.remove(state->backupPath))
    {
        state->backupCreated = false;
    }
    else
    {
        Serial.printf("[UI] could not remove %s\n", state->backupPath);
    }
}

// Finish or undo uploads interrupted by a power loss.
static void recoverUiUploads()
{
    std::vector<std::string> leftovers;
    File root = SPIFFS.open("/", "r");
    if (!root)
    {
        return;
    }
    for (File file = root.openNextFile(); file; file = root.openNextFile())
    {
        std::string path = file.name();
        if (path.empty() || path[0] != '/')
        {
            path.insert(0, "/");
        }
        if (isUploadTemporary(path.c_str()) || isUploadBackup(path.c_str()))
        {
            leftovers.push_back(path);
        }
        file.close();
    }
    root.close();

    for (const std::string &path : leftovers)
    {
        const std::string destination = path.substr(0, path.size() - 1);
        // The destination only exists again once the new file is complete.
        const bool restore = isUploadBackup(path.c_str()) &&
                             !SPIFFS.exists(destination.c_str());
        const bool ok = restore ? SPIFFS.rename(path.c_str(), destination.c_str())
                                : SPIFFS.remove(path.c_str());
        Serial.printf("[UI] %s %s: %s\n", restore ? "restore" : "remove", path.c_str(),
                      ok ? "ok" : "failed");
    }
}

static void cleanupUiUploadArtifacts(UiUploadState *state)
{
    if (state == nullptr)
    {
        return;
    }
    if (state->temporaryPath[0] != '\0')
    {
        SPIFFS.remove(state->temporaryPath);
        state->temporaryPath[0] = '\0';
    }
    if (state->backupCreated)
    {
        if (state->finished)
        {
            discardUiUploadBackup(state);
        }
        else
        {
            rollbackUiUploadBackup(state);
        }
    }
}

static void failUiUpload(AsyncWebServerRequest *request, UiUploadState *state, int status)
{
    if (request->_tempFile)
    {
        request->_tempFile.close();
    }
    if (state != nullptr)
    {
        state->failed = true;
        cleanupUiUploadArtifacts(state);
    }
    request->send(status);
}

static void cleanupUiUpload(AsyncWebServerRequest *request)
{
    UiUploadState *state = uiUploadState(request);
    if (request->_tempFile)
    {
        request->_tempFile.close();
    }
    if (state != nullptr)
    {
        cleanupUiUploadArtifacts(state);
        free(state);
        request->_tempObject = nullptr;
    }
}

void handleUploadUi(AsyncWebServerRequest *request, String filename, size_t index, uint8_t *data, size_t len, bool final)
{
    AsyncWebServerResponse *existingResponse = request->getResponse();
    if (existingResponse != nullptr && existingResponse->code() != 200)
    {
        return;
    }

    if (!uiStorageReady)
    {
        request->send(503);
        return;
    }

    UiUploadState *state = uiUploadState(request);
    if (index == 0 && state != nullptr)
    {
        failUiUpload(request, state, 400);
        return;
    }
    if (state != nullptr && (state->finished || state->failed))
    {
        failUiUpload(request, state, 400);
        return;
    }

    if (index == 0)
    {
        if (!allowedUploadName(filename.c_str()))
        {
            request->send(400);
            return;
        }
        state = static_cast<UiUploadState *>(calloc(1, sizeof(UiUploadState)));
        if (state == nullptr)
        {
            request->send(500);
            return;
        }
        request->_tempObject = state;
        request->onDisconnect([request]()
                              { cleanupUiUpload(request); });
        snprintf(state->temporaryPath, sizeof(state->temporaryPath), "/.upload-%p.tmp",
                 static_cast<void *>(state));
        snprintf(state->destinationPath, sizeof(state->destinationPath), "/%s", filename.c_str());
        // The backup name records its destination for recoverUiUploads().
        snprintf(state->backupPath, sizeof(state->backupPath), "%s%c",
                 state->destinationPath, UPLOAD_BACKUP_SUFFIX);
        Serial.println("UploadStart: " + filename);
        request->_tempFile = SPIFFS.open(state->temporaryPath, "w");
        if (!request->_tempFile)
        {
            failUiUpload(request, state, 500);
            return;
        }
    }
    else if (state == nullptr)
    {
        request->send(400);
        return;
    }

    if (len)
    {
        if (index > SIZE_MAX - len || !uploadSizeAllowed(index + len))
        {
            failUiUpload(request, state, 413);
            return;
        }
        if (!request->_tempFile)
        {
            failUiUpload(request, state, 500);
            return;
        }
        if (request->_tempFile.write(data, len) != len)
        {
            failUiUpload(request, state, 500);
            return;
        }
    }
    if (final)
    {
        if (state == nullptr || !request->_tempFile)
        {
            failUiUpload(request, state, 500);
            return;
        }
        if (request->_tempFile.size() == 0)
        {
            failUiUpload(request, state, 400);
            return;
        }
        Serial.println("UploadEnd: " + filename + ",size: " + index + len);
        request->_tempFile.close();
        if (SPIFFS.exists(state->destinationPath))
        {
            // A backup next to an existing destination is a stale leftover.
            if (SPIFFS.exists(state->backupPath))
            {
                SPIFFS.remove(state->backupPath);
            }
            if (!SPIFFS.rename(state->destinationPath, state->backupPath))
            {
                failUiUpload(request, state, 500);
                return;
            }
            state->backupCreated = true;
        }
        if (!SPIFFS.rename(state->temporaryPath, state->destinationPath))
        {
            failUiUpload(request, state, 500);
            return;
        }
        state->temporaryPath[0] = '\0';
        state->finished = true;
        discardUiUploadBackup(state);
        request->send(200);
    }
}

static ProtobufBodyBuffer *assembleProtobufBody(AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total)
{
    AsyncWebServerResponse *existingResponse = request->getResponse();
    if (existingResponse != nullptr && existingResponse->code() != 200)
    {
        return nullptr;
    }

    ProtobufBodyBuffer *buffer = (ProtobufBodyBuffer *)request->_tempObject;
    if (buffer == nullptr)
    {
        if (index != 0)
        {
            request->send(400);
            return nullptr;
        }
        Serial.printf("BodyStart: %u B\n", total);
        buffer = (ProtobufBodyBuffer *)calloc(1, sizeof(ProtobufBodyBuffer));
        if (buffer == nullptr)
        {
            request->send(500);
            return nullptr;
        }
        buffer->expected = total;
        request->_tempObject = buffer;
    }
    if (!buffer->append(index, data, len))
    {
        request->send(400);
        free(buffer);
        request->_tempObject = nullptr;
        return nullptr;
    }
    if (!buffer->complete())
    {
        return nullptr;
    }
    Serial.printf("BodyEnd: %u B\n", buffer->expected);
    return buffer;
}

static bool decodeProtobufBody(AsyncWebServerRequest *request, const uint8_t *buffer, size_t total, const pb_msgdesc_t *fields, void *dest)
{
    pb_istream_t stream = pb_istream_from_buffer(buffer, total);
    bool status = pb_decode(&stream, fields, dest);
    if (!status)
    {
        printf("Decoding failed: %s\n", PB_GET_ERROR(&stream));
        request->send(500);
        return false;
    }
    return true;
}

static bool readProtobufBody(AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total, const pb_msgdesc_t *fields, void *dest)
{
    ProtobufBodyBuffer *buffer = assembleProtobufBody(request, data, len, index, total);
    if (buffer == nullptr)
    {
        return false;
    }
    bool status = decodeProtobufBody(request, buffer->data, buffer->expected, fields, dest);
    free(buffer);
    request->_tempObject = nullptr;
    return status;
}

void handleBodyRelay(AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total)
{
    domopool_Relay locswitch = domopool_Relay_init_default;
    if (!readProtobufBody(request, data, len, index, total, domopool_Relay_fields, &locswitch))
    {
        return;
    }

    const int relay = static_cast<int>(locswitch.relay);
    if (relay < domopool_Relay_names_filter || relay > domopool_Relay_names_all)
    {
        request->send(400);
        return;
    }

    switch (locswitch.state)
    {
    case domopool_Relay_states_start:
        sendNetworkCommandResponse(request, NetworkCommandType::RelayStart,
                                   locswitch.relay, locswitch.duration);
        return;
    case domopool_Relay_states_stop:
        sendNetworkCommandResponse(request, NetworkCommandType::RelayStop,
                                   locswitch.relay, 0);
        return;
    default:
        request->send(400);
        return;
    }
}

void handlePumpTime(AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total)
{
    domopool_Pump pump = domopool_Pump_init_default;
    if (!readProtobufBody(request, data, len, index, total, domopool_Pump_fields, &pump))
    {
        return;
    }

    const int timing = static_cast<int>(pump.timing);
    if (timing < domopool_Pump_timing_dynamic || timing > domopool_Pump_timing_full_day)
    {
        request->send(400);
        return;
    }

    sendNetworkPayloadCommandResponse(request, NetworkCommandType::PumpTime, pump.timing);
}

void handleBodyMqtt(AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total)
{
    domopool_Mqtt mqtt = domopool_Mqtt_init_default;
    if (!readProtobufBody(request, data, len, index, total, domopool_Mqtt_fields, &mqtt))
    {
        return;
    }
    sendNetworkPayloadCommandResponse(request, NetworkCommandType::MqttSet, mqtt);
}

// Current settings, used to fill the fields that a client omitted.
static bool currentConfig(AsyncWebServerRequest *request, domopool_AnalogSensor *wp,
                          domopool_Limits *limits)
{
    if (!takeConfigSnapshotMutex())
    {
        request->send(503);
        return false;
    }
    if (wp != nullptr)
    {
        *wp = configSnapshot.sensors.wp;
    }
    if (limits != nullptr)
    {
        *limits = configSnapshot.limits;
    }
    xSemaphoreGive(configSnapshotMutex);
    return true;
}

void handleBodyAnalogSensor(AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total)
{
    domopool_AnalogSensor sens = domopool_AnalogSensor_init_default;
    if (!readProtobufBody(request, data, len, index, total, domopool_AnalogSensor_fields, &sens))
    {
        return;
    }
    domopool_AnalogSensor current = domopool_AnalogSensor_init_default;
    if (!currentConfig(request, &current, nullptr))
    {
        return;
    }
    keepOmittedWpFields(sens, current);
    if (!validWpSensorConfig(sens))
    {
        request->send(400);
        return;
    }
    sendNetworkPayloadCommandResponse(request, NetworkCommandType::WpSet, sens);
}

void handleBodyADC(AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total)
{
    domopool_Sensors sens = domopool_Sensors_init_default;
    if (!readProtobufBody(request, data, len, index, total, domopool_Sensors_fields, &sens))
    {
        return;
    }
    sendNetworkPayloadCommandResponse(request, NetworkCommandType::AdcSet, sens);
}

void handleBodyLimits(AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total)
{
    domopool_Limits limits = domopool_Limits_init_default;
    if (!readProtobufBody(request, data, len, index, total, domopool_Limits_fields, &limits))
    {
        return;
    }
    domopool_Limits current = domopool_Limits_init_default;
    if (!currentConfig(request, nullptr, &current))
    {
        return;
    }
    keepOmittedLimits(limits, current);
    if (!validSafetyLimits(limits))
    {
        request->send(400);
        return;
    }
    sendNetworkPayloadCommandResponse(request, NetworkCommandType::LimitsSet, limits);
}

bool checkIP(const char *ip)
{
    unsigned int ip1, ip2, ip3, ip4;
    IPAddress checkIp;
    if (checkIp.fromString(ip) &&
        sscanf(ip, "%u.%u.%u.%u", &ip1, &ip2, &ip3, &ip4) == 4)
    {
        return true;
    }
    return false;
}

void startOTA()
{
    if (otaPassword == nullptr || otaPassword[0] == '\0')
    {
        Serial.println("[OTA] no password configured");
        return;
    }

    // Port defaults to 3232
    // ArduinoOTA.setPort(3232);

    // Hostname defaults to esp3232-[MAC]
    ArduinoOTA.setHostname("domopool");
    ArduinoOTA.setPassword(otaPassword);
    ArduinoOTA.setMdnsEnabled(true);
    ArduinoOTA
        .onStart([]()
                 {
                     String type;
                     if (ArduinoOTA.getCommand() == U_FLASH)
                         type = "Firmware";
                     else
                         type = "SPIFFS";

                     displayProgressBarText(type + " update", TFT_RED);
                     server.end();
                     Serial.println("Start updating " + type); })
        .onEnd([]()
               {
                   Serial.println("\nEnd");
                   OTAdot = 0;
                   server.begin(); })
        .onProgress([](unsigned int progress, unsigned int total)
                    {
                        unsigned int percent = otaPercent(progress, total);
                        Serial.printf("Progress: %u%%\r", percent);
                        displayProgressBar(percent, TFT_RED);
                        OTAdot++;
                        if (OTAdot > 5)
                        {
                            OTAdot = 0;
                        } })
        .onError([](ota_error_t error)
                 {
                     Serial.printf("Error[%u]: ", error);
                     if (error == OTA_AUTH_ERROR)
                         Serial.println("Auth Failed");
                     else if (error == OTA_BEGIN_ERROR)
                         Serial.println("Begin Failed");
                     else if (error == OTA_CONNECT_ERROR)
                         Serial.println("Connect Failed");
                     else if (error == OTA_RECEIVE_ERROR)
                         Serial.println("Receive Failed");
                     else if (error == OTA_END_ERROR)
                         Serial.println("End Failed");
                     server.begin(); });

    ArduinoOTA.begin();
}

void startServer(domopool_Config &config)
{
    if (!takeConfigSnapshotMutex())
    {
        return;
    }
    configSnapshot = config;
    xSemaphoreGive(configSnapshotMutex);
    postEnabled.store(config.network.allow_post, std::memory_order_release);
    // Serving pages
    // root
    server.on(
        "/",
        HTTP_GET,
        [](AsyncWebServerRequest *request)
        {
            String compile = __DATE__;
            compile += " ";
            compile += __TIME__;
            domopool_Infos infos = domopool_Infos_init_default;
            if (compile.length() >= sizeof(infos.compile))
            {
                request->send(400);
                return;
            }
            strlcpy(infos.board_name, ARDUINO_BOARD, sizeof(infos.board_name));
            strlcpy(infos.compile, compile.c_str(), sizeof(infos.compile));
            infos.has_versions = true;
            strlcpy(infos.versions.domopool, DOMOPOOL_STR(DOMOPOOL_VERSION), sizeof(infos.versions.domopool));
            strlcpy(infos.versions.esp_idf, esp_get_idf_version(), sizeof(infos.versions.esp_idf));
            infos.versions.platformio = PLATFORMIO;
            strlcpy(infos.versions.tft_espi, TFT_ESPI_VERSION, sizeof(infos.versions.tft_espi));
            strlcpy(infos.versions.xtensa, __VERSION__, sizeof(infos.versions.xtensa));
            strlcpy(infos.versions.dallastemp, DALLASTEMPLIBVERSION, sizeof(infos.versions.dallastemp));
            strlcpy(infos.versions.ads1115, "0.6.2", sizeof(infos.versions.ads1115));
            infos.versions.ads1115[sizeof(infos.versions.ads1115) - 1] = '\0';
            strlcpy(infos.versions.nanopb, NANOPB_VERSION, sizeof(infos.versions.nanopb));
            strlcpy(infos.versions.mqtt, "3.1.1", sizeof(infos.versions.mqtt));
            strlcpy(infos.versions.arduinojson, ARDUINOJSON_VERSION, sizeof(infos.versions.arduinojson));
            uint8_t buffer[256];
            size_t message_length;
            bool status;
            pb_ostream_t pb_stream = pb_ostream_from_buffer(buffer, sizeof(buffer));
            status = pb_encode(&pb_stream, domopool_Infos_fields, &infos);
            message_length = pb_stream.bytes_written;
            if (status)
            {
                AsyncResponseStream *response = request->beginResponseStream("text/plain");
                response->write(buffer, message_length);
                request->send(response);
            }
            else
            {
                printf("Encoding failed: %s\n", PB_GET_ERROR(&pb_stream));
                request->send(500);
            }
        });

    // favicon
    server.on(
        "/favicon.*",
        HTTP_GET,
        [](AsyncWebServerRequest *request)
        {
            request->send(SPIFFS, "/favicon.png", "image/png");
        });

    // ui
    server.on(
        "/bundle.js",
        HTTP_GET,
        [](AsyncWebServerRequest *request)
        {
            request->redirect("/ui/bundle.js");
        });
    server.serveStatic("/ui/", SPIFFS, "/").setDefaultFile("index.html");
    server.on(
        "/ui/upload",
        HTTP_POST,
        [](AsyncWebServerRequest *request)
        {
            if (!authorizeRequest(request))
            {
                return;
            }
            AsyncWebServerResponse *uploadResponse = request->getResponse();
            if (uploadResponse == nullptr)
            {
                request->send(400);
                return;
            }
            if (uploadResponse->code() != 200)
            {
                return;
            }
            AsyncWebServerResponse *response = request->beginResponse(200, "text/plain", "OK");
            response->addHeader("Connection", "close");
            request->send(response);
        },
        [](AsyncWebServerRequest *request,
           const String &filename,
           size_t index,
           uint8_t *data,
           size_t len, bool final)
        {
            if (!authorizeRequest(request))
            {
                return;
            }
            handleUploadUi(request, filename, index, data, len, final);
        });

    // api
    // relay
    server.on(
        "/api/v1/relay",
        HTTP_POST,
        [](AsyncWebServerRequest *request)
        {
            if (!authorizeRequest(request))
            {
                return;
            }
            if (request->getResponse() == nullptr)
            {
                request->send(400);
            }
        },
        NULL,
        [](AsyncWebServerRequest *request,
           uint8_t *data,
           size_t len,
           size_t index,
           size_t total)
        {
            if (!authorizeRequest(request))
            {
                return;
            }
            handleBodyRelay(request, data, len, index, total);
        });
    server.on(
        "/api/v1/auto/disable",
        HTTP_POST,
        [](AsyncWebServerRequest *request)
        {
            if (!authorizeRequest(request))
            {
                return;
            }
            sendNetworkCommandResponse(request, NetworkCommandType::AutoDisable);
        });

    // pump time
    server.on(
        "/api/v1/pump/time",
        HTTP_POST,
        [](AsyncWebServerRequest *request)
        {
            if (!authorizeRequest(request))
            {
                return;
            }
            if (request->getResponse() == nullptr)
            {
                request->send(400);
            }
        },
        NULL,
        [](AsyncWebServerRequest *request,
           uint8_t *data,
           size_t len,
           size_t index,
           size_t total)
        {
            if (!authorizeRequest(request))
            {
                return;
            }
            handlePumpTime(request, data, len, index, total);
        });

    // mqtt
    server.on(
        "/api/v1/mqtt/set",
        HTTP_POST,
        [](AsyncWebServerRequest *request)
        {
            if (!authorizeRequest(request))
            {
                return;
            }
            if (request->getResponse() == nullptr)
            {
                request->send(400);
            }
        },
        NULL,
        [](AsyncWebServerRequest *request,
           uint8_t *data,
           size_t len,
           size_t index,
           size_t total)
        {
            if (!authorizeRequest(request))
            {
                return;
            }
            handleBodyMqtt(request, data, len, index, total);
        });
    server.on(
        "/api/v1/mqtt/enable",
        HTTP_POST,
        [](AsyncWebServerRequest *request)
        {
            if (!authorizeRequest(request))
            {
                return;
            }
            sendNetworkCommandResponse(request, NetworkCommandType::MqttEnable);
        });
    server.on(
        "/api/v1/mqtt/disable",
        HTTP_POST,
        [](AsyncWebServerRequest *request)
        {
            if (!authorizeRequest(request))
            {
                return;
            }
            sendNetworkCommandResponse(request, NetworkCommandType::MqttDisable);
        });

    // sensors
    server.on(
        "/api/v1/sensors/reset",
        HTTP_POST,
        [](AsyncWebServerRequest *request)
        {
            if (!authorizeRequest(request))
            {
                return;
            }
            sendNetworkCommandResponse(request, NetworkCommandType::ResetSensors);
        });

    // alarms
    server.on(
        "/api/v1/alarms/reset",
        HTTP_POST,
        [](AsyncWebServerRequest *request)
        {
            if (!authorizeRequest(request))
            {
                return;
            }
            sendNetworkCommandResponse(request, NetworkCommandType::ResetAlarms);
        });

    // water pressure
    server.on(
        "/api/v1/wp/set",
        HTTP_POST,
        [](AsyncWebServerRequest *request)
        {
            if (!authorizeRequest(request))
            {
                return;
            }
            if (request->getResponse() == nullptr)
            {
                request->send(400);
            }
        },
        NULL,
        [](AsyncWebServerRequest *request,
           uint8_t *data,
           size_t len,
           size_t index,
           size_t total)
        {
            if (!authorizeRequest(request))
            {
                return;
            }
            handleBodyAnalogSensor(request, data, len, index, total);
        });
    server.on(
        "/api/v1/wp/enable",
        HTTP_POST,
        [](AsyncWebServerRequest *request)
        {
            if (!authorizeRequest(request))
            {
                return;
            }
            sendNetworkCommandResponse(request, NetworkCommandType::WpEnable);
        });
    server.on(
        "/api/v1/wp/disable",
        HTTP_POST,
        [](AsyncWebServerRequest *request)
        {
            if (!authorizeRequest(request))
            {
                return;
            }
            sendNetworkCommandResponse(request, NetworkCommandType::WpDisable);
        });

    // adc
    server.on(
        "/api/v1/adc/set",
        HTTP_POST,
        [](AsyncWebServerRequest *request)
        {
            if (!authorizeRequest(request))
            {
                return;
            }
            if (request->getResponse() == nullptr)
            {
                request->send(400);
            }
        },
        NULL,
        [](AsyncWebServerRequest *request,
           uint8_t *data,
           size_t len,
           size_t index,
           size_t total)
        {
            if (!authorizeRequest(request))
            {
                return;
            }
            handleBodyADC(request, data, len, index, total);
        });

    // limits
    server.on(
        "/api/v1/limits/set",
        HTTP_POST,
        [](AsyncWebServerRequest *request)
        {
            if (!authorizeRequest(request))
            {
                return;
            }
            if (request->getResponse() == nullptr)
            {
                request->send(400);
            }
        },
        NULL,
        [](AsyncWebServerRequest *request,
           uint8_t *data,
           size_t len,
           size_t index,
           size_t total)
        {
            if (!authorizeRequest(request))
            {
                return;
            }
            handleBodyLimits(request, data, len, index, total);
        });

    // reboot
    server.on(
        "/api/v1/reboot",
        HTTP_POST,
        [](AsyncWebServerRequest *request)
        {
            if (!authorizeRequest(request))
            {
                return;
            }
            sendNetworkCommandResponse(request, NetworkCommandType::Reboot);
        });

    // config
    server.on(
        "/api/v1/config",
        HTTP_GET,
        [](AsyncWebServerRequest *request)
        {
            if (!authorizeRequest(request))
            {
                return;
            }
            domopool_Config snapshot;
            if (!takeConfigSnapshotMutex())
            {
                request->send(503);
                return;
            }
            snapshot = configSnapshot;
            xSemaphoreGive(configSnapshotMutex);
            uint8_t buffer[2048];
            size_t message_length;
            bool status;
            pb_ostream_t pb_stream = pb_ostream_from_buffer(buffer, sizeof(buffer));
            status = pb_encode(&pb_stream, domopool_Config_fields, &snapshot);
            message_length = pb_stream.bytes_written;
            if (status)
            {
                AsyncResponseStream *response = request->beginResponseStream("text/plain");
                response->write(buffer, message_length);
                request->send(response);
            }
            else
            {
                printf("Encoding failed: %s\n", PB_GET_ERROR(&pb_stream));
                request->send(500);
            }
        });
    server.on(
        "/api/v1/config/reset",
        HTTP_POST,
        [](AsyncWebServerRequest *request)
        {
            if (!authorizeRequest(request))
            {
                return;
            }
            sendNetworkCommandResponse(request, NetworkCommandType::ResetConfig);
        });

    server.onNotFound(
        [](AsyncWebServerRequest *request)
        {
            if (request->method() == HTTP_OPTIONS)
            {
                request->send(200);
            }
            else
            {
                request->send(404);
            }
        });
    server.begin();
}

bool startNetwork(const char *ssid, const char *password, domopool_Config &config)
{
    // SPIFFS only holds the web UI. Losing it must not take down the API, MQTT
    // or OTA, which are the remote ways to stop the pumps and to repair it.
    uiStorageReady = SPIFFS.begin(false);
    if (uiStorageReady)
    {
        static bool uploadsRecovered = false;
        if (!uploadsRecovered)
        {
            recoverUiUploads();
            uploadsRecovered = true;
        }
    }
    else
    {
        Serial.println("[FS] error on opening SPIFFS, web UI unavailable");
    }
    Serial.print(F("[WiFi] Connecting "));
    WiFi.begin(ssid, password);

    if (WiFi.waitForConnectResult() == WL_CONNECTED)
    {
        Serial.println("");
        Serial.println(F("[WiFi] Connected"));
        Serial.print(F("[WiFi] IP address: "));
        Serial.println(WiFi.localIP());

        String ip = WiFi.localIP().toString();
        String gateway = WiFi.gatewayIP().toString();
        String dns = WiFi.dnsIP().toString();
        String netmask = WiFi.subnetMask().toString();
        strlcpy(config.network.ip, ip.c_str(), sizeof(config.network.ip));
        strlcpy(config.network.gateway, gateway.c_str(), sizeof(config.network.gateway));
        strlcpy(config.network.dns, dns.c_str(), sizeof(config.network.dns));
        strlcpy(config.network.netmask, netmask.c_str(), sizeof(config.network.netmask));

        startServer(config);

        startOTA();

        Serial.println("[WiFi] Ready");

        mqttClient.setServer(config.network.mqtt.server, 1883);
        mqttClient.setCallback(callback);
    }
    return WiFi.isConnected();
}

void stopNetwork()
{
    ArduinoOTA.end();
    server.end();
    mqttClient.disconnect();
    WiFi.disconnect();
}

void restartNetwork(const char *ssid, const char *password, domopool_Config &config)
{
    stopNetwork();
    delay(1000);
    config.states.net_active = startNetwork(ssid, password, config);
}

static bool publishMqtt(JsonDocument &doc, const char *topic, char *output, size_t capacity)
{
    const size_t written = serializeJson(doc, output, capacity);
    if (!jsonFitsBuffer(written, capacity))
    {
        return false;
    }
    if (!mqttClient.connected())
    {
        return false;
    }
    return mqttClient.publish(topic, output);
}

void sendMetricsMqtt(domopool_Config &config)
{
    if (!config.network.mqtt.enabled)
    {
        return;
    }
    if (!mqttClient.connected())
    {
        config.alarms.mqtt.metrics = true;
        return;
    }
    static unsigned long lastMetricsMs = 0;
    unsigned long nowMs = millis();
    if (lastMetricsMs != 0 && nowMs - lastMetricsMs < 10000)
    {
        return;
    }
    lastMetricsMs = nowMs == 0 ? 1 : nowMs;
    formatCurrentTime(config.metrics.time, sizeof(config.metrics.time));
    JsonDocument doc;
    metrics2doc(config, doc);
    char output[512];
    config.alarms.mqtt.metrics = !publishMqtt(doc, "domopool/metrics", output, sizeof(output));
}

void sendStatesMqtt(domopool_Config &config)
{
    if (!config.network.mqtt.enabled)
    {
        return;
    }
    if (!mqttClient.connected())
    {
        config.alarms.mqtt.states = true;
        return;
    }
    static char lastPayload[384] = "";
    static unsigned long lastSentMs = 0;
    JsonDocument doc;
    states2doc(config, doc);
    char output[384];
    const size_t written = serializeJson(doc, output, sizeof(output));
    if (!jsonFitsBuffer(written, sizeof(output)))
    {
        config.alarms.mqtt.states = true;
        return;
    }
    unsigned long nowMs = millis();
    if (strcmp(output, lastPayload) == 0 && lastSentMs != 0 && nowMs - lastSentMs < 30000)
    {
        return;
    }
    strlcpy(lastPayload, output, sizeof(lastPayload));
    lastSentMs = nowMs == 0 ? 1 : nowMs;
    config.alarms.mqtt.states = !publishMqtt(doc, "domopool/states", output, sizeof(output));
}

void sendAlarmsMqtt(domopool_Config &config)
{
    if (!config.network.mqtt.enabled)
    {
        return;
    }
    if (!mqttClient.connected())
    {
        config.alarms.mqtt.alarms = true;
        return;
    }
    static char lastPayload[512] = "";
    static unsigned long lastSentMs = 0;
    JsonDocument doc;
    alarms2doc(config, doc);
    char output[512];
    const size_t written = serializeJson(doc, output, sizeof(output));
    if (!jsonFitsBuffer(written, sizeof(output)))
    {
        config.alarms.mqtt.alarms = true;
        return;
    }
    unsigned long nowMs = millis();
    if (strcmp(output, lastPayload) == 0 && lastSentMs != 0 && nowMs - lastSentMs < 30000)
    {
        return;
    }
    strlcpy(lastPayload, output, sizeof(lastPayload));
    lastSentMs = nowMs == 0 ? 1 : nowMs;
    config.alarms.mqtt.alarms = !publishMqtt(doc, "domopool/alarms", output, sizeof(output));
}

void sendTempsMqtt(domopool_Config &config)
{
    if (!config.network.mqtt.enabled)
    {
        return;
    }
    if (!mqttClient.connected())
    {
        config.alarms.mqtt.temps = true;
        return;
    }
    JsonDocument doc;
    temps2doc(config, doc);
    char output[256];
    config.alarms.mqtt.temps = !publishMqtt(doc, "domopool/temps", output, sizeof(output));
}

void reconnect()
{
    Serial.println("[MQTT] Attempting MQTT connection...");
    // Create a random client ID
    String clientId = "domopool-";
    clientId += String(random(0xffff), HEX);
    // Attempt to connect
    if (mqttClient.connect(clientId.c_str()))
    {
        Serial.println("[MQTT] connected");
        // // Once connected, publish an announcement...
        // mqttClient.publish("metrics", "hello world");
        // // ... and resubscribe
        // mqttClient.subscribe("inTopic");
    }
    else
    {
        Serial.print("[MQTT] failed, rc=");
        Serial.print(mqttClient.state());
    }
}

void handleNetwork(domopool_Config &config)
{
    processNetworkCommands(config);
    static char lastAppliedServer[sizeof(config.network.mqtt.server)] = "";
    postEnabled.store(config.network.allow_post, std::memory_order_release);
    if (WiFi.isConnected())
    {
        ArduinoOTA.handle();
        if (config.network.mqtt.enabled)
        {
            if (strcmp(lastAppliedServer, config.network.mqtt.server) != 0)
            {
                mqttClient.setServer(config.network.mqtt.server, 1883);
                strlcpy(lastAppliedServer, config.network.mqtt.server, sizeof(lastAppliedServer));
                if (mqttClient.connected())
                {
                    mqttClient.disconnect();
                }
            }
            if (!mqttClient.connected())
            {
                unsigned long nowMs = millis();
                if (lastMqttReconnectMs == 0 || nowMs - lastMqttReconnectMs >= MQTT_RECONNECT_INTERVAL_MS)
                {
                    lastMqttReconnectMs = nowMs == 0 ? 1 : nowMs;
                    reconnect();
                }
            }
            else
            {
                mqttClient.loop();
            }
        }
        else
        {
            if (mqttClient.connected())
            {
                mqttClient.disconnect();
            }
        }
        config.states.mqtt_connected = mqttClient.connected();
    }
    else
    {
        stopNetwork();
        config.states.net_active = false;
    }
    if (takeConfigSnapshotMutex())
    {
        configSnapshot = config;
        xSemaphoreGive(configSnapshotMutex);
    }
}
