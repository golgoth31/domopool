#pragma once

#include <cstdint>

#ifdef HOST
#include <FreeRTOS.h>
#include <queue.h>
#else
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#endif

#include <Aconfig.h>
#include <Asensors.h>

enum class NetworkCommandType : uint8_t {
    RelayStart,
    RelayStop,
    AutoDisable,
    ResetSensors,
    ResetAlarms,
    Reboot,
    ResetConfig
};

struct NetworkCommandMessage {
    NetworkCommandType type;
    int8_t relay;
    uint32_t duration;
};

namespace NetworkCommandsDetail {

inline QueueHandle_t queue()
{
    static QueueHandle_t instance = xQueueCreate(8, sizeof(NetworkCommandMessage));
    return instance;
}

} // namespace NetworkCommandsDetail

inline bool enqueueNetworkCommand(NetworkCommandType type, int8_t relay, uint32_t duration)
{
    const NetworkCommandMessage message{type, relay, duration};
    QueueHandle_t queue = NetworkCommandsDetail::queue();
    return queue != nullptr && xQueueSend(queue, &message, 0) == pdPASS;
}

inline void processNetworkCommands(domopool_Config &config)
{
    QueueHandle_t queue = NetworkCommandsDetail::queue();
    if (queue == nullptr)
    {
        return;
    }

    NetworkCommandMessage message{};
    while (xQueueReceive(queue, &message, 0) == pdPASS)
    {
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
        case NetworkCommandType::Reboot:
            saveConfiguration(config);
            reboot();
            break;
        case NetworkCommandType::ResetConfig:
            resetConfig();
            reboot();
            break;
        }
    }
}
