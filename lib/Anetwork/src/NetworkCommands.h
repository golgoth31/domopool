#pragma once

#include <cstdint>

#ifdef HOST
#include <FreeRTOS.h>
#include <queue.h>
#include <semphr.h>
#else
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/semphr.h>
#endif

#include <Aconfig.h>
#include <Asensors.h>
#include <SafetyConfigValidation.h>

enum class NetworkCommandType : uint8_t {
    RelayStart,
    RelayStop,
    AutoDisable,
    ResetSensors,
    ResetAlarms,
    Reboot,
    ResetConfig,
    PumpTime,
    MqttSet,
    MqttEnable,
    MqttDisable,
    WpSet,
    WpEnable,
    WpDisable,
    AdcSet,
    LimitsSet
};

union NetworkCommandPayload {
    int8_t pumpTiming;
    domopool_Mqtt mqtt;
    domopool_AnalogSensor analogSensor;
    domopool_Sensors sensors;
    domopool_Limits limits;
};

struct NetworkCommandMessage {
    NetworkCommandType type;
    int8_t relay;
    uint32_t duration;
    NetworkCommandPayload payload;
};

namespace NetworkCommandsDetail {

constexpr UBaseType_t capacity = 8;

inline QueueHandle_t queue()
{
    static QueueHandle_t instance = xQueueCreate(capacity, sizeof(NetworkCommandMessage));
    return instance;
}

inline SemaphoreHandle_t stateMutex()
{
    static SemaphoreHandle_t instance = xSemaphoreCreateMutex();
    return instance;
}

inline bool &rebootPending()
{
    static bool pending = false;
    return pending;
}

inline bool &terminalConsumed()
{
    static bool consumed = false;
    return consumed;
}

// Accept commands again after a terminal command that could not be carried out.
inline void releaseTerminal()
{
    terminalConsumed() = false;
    SemaphoreHandle_t mutex = stateMutex();
    if (mutex != nullptr && xSemaphoreTake(mutex, portMAX_DELAY) == pdPASS)
    {
        rebootPending() = false;
        xSemaphoreGive(mutex);
    }
}

inline bool enqueue(const NetworkCommandMessage &message)
{
    SemaphoreHandle_t mutex = stateMutex();
    if (mutex == nullptr || xSemaphoreTake(mutex, portMAX_DELAY) != pdPASS)
    {
        return false;
    }

    bool accepted = false;
    if (!rebootPending())
    {
        QueueHandle_t queue = NetworkCommandsDetail::queue();
        accepted = queue != nullptr && xQueueSend(queue, &message, 0) == pdPASS;
        if (accepted &&
            (message.type == NetworkCommandType::Reboot ||
             message.type == NetworkCommandType::ResetConfig))
        {
            rebootPending() = true;
        }
    }
    xSemaphoreGive(mutex);
    return accepted;
}

} // namespace NetworkCommandsDetail

inline NetworkCommandMessage makeNetworkCommand(NetworkCommandType type)
{
    NetworkCommandMessage message{};
    message.type = type;
    return message;
}

inline bool enqueueNetworkCommand(NetworkCommandType type, int8_t relay = 0, uint32_t duration = 0)
{
    NetworkCommandMessage message = makeNetworkCommand(type);
    message.relay = relay;
    message.duration = duration;
    return NetworkCommandsDetail::enqueue(message);
}

inline bool enqueueNetworkCommand(NetworkCommandType type, domopool_Pump_timing timing)
{
    NetworkCommandMessage message = makeNetworkCommand(type);
    message.payload.pumpTiming = static_cast<int8_t>(timing);
    return NetworkCommandsDetail::enqueue(message);
}

inline bool enqueueNetworkCommand(NetworkCommandType type, const domopool_Mqtt &mqtt)
{
    NetworkCommandMessage message = makeNetworkCommand(type);
    message.payload.mqtt = mqtt;
    return NetworkCommandsDetail::enqueue(message);
}

inline bool enqueueNetworkCommand(NetworkCommandType type, const domopool_AnalogSensor &sensor)
{
    NetworkCommandMessage message = makeNetworkCommand(type);
    message.payload.analogSensor = sensor;
    return NetworkCommandsDetail::enqueue(message);
}

inline bool enqueueNetworkCommand(NetworkCommandType type, const domopool_Sensors &sensors)
{
    NetworkCommandMessage message = makeNetworkCommand(type);
    message.payload.sensors = sensors;
    return NetworkCommandsDetail::enqueue(message);
}

inline bool enqueueNetworkCommand(NetworkCommandType type, const domopool_Limits &limits)
{
    NetworkCommandMessage message = makeNetworkCommand(type);
    message.payload.limits = limits;
    return NetworkCommandsDetail::enqueue(message);
}

inline void reloadConfigIfDirty(domopool_Config &config)
{
    if (configNeedsReload())
    {
        pref2config(config);
    }
}

inline void processNetworkCommands(domopool_Config &config)
{
    reloadConfigIfDirty(config);
    if (NetworkCommandsDetail::terminalConsumed())
    {
        return;
    }

    QueueHandle_t queue = NetworkCommandsDetail::queue();
    if (queue == nullptr)
    {
        return;
    }

    NetworkCommandMessage message{};
    for (UBaseType_t processed = 0; processed < NetworkCommandsDetail::capacity; ++processed)
    {
        if (xQueueReceive(queue, &message, 0) != pdPASS)
        {
            break;
        }
        switch (message.type)
        {
        case NetworkCommandType::RelayStart:
            startRelay(message.relay, message.duration);
            break;
        case NetworkCommandType::RelayStop:
            stopRelay(message.relay);
            break;
        case NetworkCommandType::AutoDisable:
            unsetRelayAuto();
            break;
        case NetworkCommandType::ResetSensors:
            reloadConfigIfDirty(config);
            resetSensorsTempAddr(config);
            saveConfiguration(config);
            break;
        case NetworkCommandType::ResetAlarms:
            config.alarms = domopool_Alarms_init_default;
            config.alarms.has_ads1115 = true;
            config.alarms.has_mqtt = true;
            config.alarms.mqtt = domopool_MqttAlarms_init_default;
            config.alarms.ads1115 = domopool_Ads115Alarms_init_default;
            break;
        case NetworkCommandType::PumpTime:
            setPumpTime(message.payload.pumpTiming);
            break;
        case NetworkCommandType::MqttSet:
            setMqtt(message.payload.mqtt.server);
            break;
        case NetworkCommandType::MqttEnable:
            startMqtt();
            break;
        case NetworkCommandType::MqttDisable:
            stopMqtt();
            break;
        case NetworkCommandType::WpSet:
            keepOmittedWpFields(message.payload.analogSensor, config.sensors.wp);
            setWP(message.payload.analogSensor);
            break;
        case NetworkCommandType::WpEnable:
            enableWP();
            break;
        case NetworkCommandType::WpDisable:
            disableWP();
            break;
        case NetworkCommandType::AdcSet:
            setADC(message.payload.sensors);
            break;
        case NetworkCommandType::LimitsSet:
            keepOmittedLimits(message.payload.limits, config.limits);
            setLimits(message.payload.limits);
            break;
        case NetworkCommandType::Reboot:
            NetworkCommandsDetail::terminalConsumed() = true;
            reloadConfigIfDirty(config);
            saveConfiguration(config);
            reboot();
            return;
        case NetworkCommandType::ResetConfig:
            NetworkCommandsDetail::terminalConsumed() = true;
            if (!resetConfig())
            {
                // Rebooting now would silently keep the old configuration. The
                // storage alarm reports the failure; the client can retry.
                NetworkCommandsDetail::releaseTerminal();
                return;
            }
            reboot();
            return;
        }
        // Setters persist to NVS. Reload immediately so a later full save in
        // the same drain cannot overwrite their acknowledged values with a
        // stale in-memory configuration.
        reloadConfigIfDirty(config);
    }
}
