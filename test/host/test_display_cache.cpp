#include "display_test_stubs.h"

#include "../../lib/Adisplay/src/Adisplay.cpp"

#include <iostream>

bool stopRelay(const int8_t) { return true; }
bool startRelay(const int8_t, uint32_t) { return true; }
void setPumpTime(const int8_t) {}
void disableWP() {}
void enableWP() {}
int minute() { return 0; }
int day() { return 1; }
void formatDate(char *buffer, size_t size) { snprintf(buffer, size, "date"); }
void formatTime(char *buffer, size_t size, bool) { snprintf(buffer, size, "time"); }

namespace
{
int failures = 0;

void expect(bool condition, const char *message)
{
    if (!condition)
    {
        std::cerr << "FAIL: " << message << '\n';
        ++failures;
    }
}

std::string pressureText()
{
    for (auto it = tft.draws.rbegin(); it != tft.draws.rend(); ++it)
    {
        if (it->x == 180 && it->y == 87)
        {
            return it->text;
        }
    }
    return "";
}

void forceBaseline(domopool_Config &config)
{
    displayForceRedraw = true;
    displaySensors(config);
    displayForceRedraw = false;
}
}

int main()
{
    domopool_Config config{};
    config.metrics.saved_twater = 20.0f;
    config.metrics.twater = 20.0f;
    config.metrics.tamb = 21.0f;
    config.metrics.ph = 7.4f;
    config.metrics.wp = 1000;
    config.states.filter_on = true;
    config.sensors.wp.enabled = true;
    config.sensors.wp.v_accuracy = 1000;
    config.limits.wp_min = 500;
    config.limits.wp_max = 1500;
    config.limits.tw_min = 2.0f;
    config.limits.tw_max = 30.0f;
    snprintf(config.network.ip, sizeof(config.network.ip), "127.0.0.1");

    forceBaseline(config);
    const std::string pressure = pressureText();
    expect(!pressure.empty(), "pressure value is rendered");
    expect(pressure.size() > 0 && pressure[0] == ' ', "pressure value has a space prefix");
    expect(pressure.size() < 2 || pressure[1] != ' ', "pressure value has exactly one space prefix");

    size_t before = tft.draws.size();
    displaySensors(config);
    expect(tft.draws.size() == before, "unchanged inputs do not redraw");

    const char *names[] = {"metrics.twater", "limits.wp_min", "limits.wp_max", "limits.tw_min", "limits.tw_max"};
    for (int field = 0; field < 5; ++field)
    {
        forceBaseline(config);
        before = tft.draws.size();
        switch (field)
        {
        case 0:
            config.metrics.twater += 1.0f;
            break;
        case 1:
            config.limits.wp_min += 1;
            break;
        case 2:
            config.limits.wp_max += 1;
            break;
        case 3:
            config.limits.tw_min += 1.0f;
            break;
        case 4:
            config.limits.tw_max += 1.0f;
            break;
        }
        displaySensors(config);
        if (tft.draws.size() == before)
        {
            std::cerr << "FAIL: changing " << names[field] << " does not invalidate the display cache\n";
            ++failures;
        }
    }

    forceBaseline(config);
    before = tft.draws.size();
    expect(pressureText() == " 1.00 Bar", "pressure baseline uses the initial accuracy");
    config.sensors.wp.v_accuracy = 500;
    displaySensors(config);
    expect(tft.draws.size() > before, "changing only sensors.wp.v_accuracy invalidates the display cache");
    expect(pressureText() == " 2.00 Bar", "pressure display is rescaled after changing only v_accuracy");

    config.sensors.wp.v_accuracy = 0;
    displaySensors(config);
    expect(pressureText() == " invalid",
           "zero v_accuracy never reaches the pressure-display divisor");

    if (failures == 0)
    {
        std::cout << "OK: display cache invalidation, pressure rescaling, and prefix checks passed\n";
    }
    return failures == 0 ? 0 : 1;
}
