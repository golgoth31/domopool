#pragma once
#include <Arduino.h>
#include <domopool.pb.h>
#define TFT_RED 0
extern "C" const char *esp_get_idf_version();
void displayProgressBarText(String text, uint32_t color);
void displayProgressBar(int percent, uint32_t color);
