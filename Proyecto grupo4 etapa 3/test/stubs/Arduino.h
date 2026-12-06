#pragma once
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <stddef.h>
#define ESP_ARDUINO_VERSION_MAJOR 3
#define configMAX_PRIORITIES 25
#define portMAX_DELAY 0xFFFFFFFFu
#define constrain(a,lo,hi) ((a)<(lo)?(lo):((a)>(hi)?(hi):(a)))
typedef int esp_err_t; enum { ESP_OK = 0 };
uint32_t micros(); uint32_t millis(); void delay(uint32_t); void vTaskDelay(int);
int xTaskCreatePinnedToCore(void(*)(void*), const char*, int, void*, int, void*, int);
struct SerialT { void begin(int); operator bool() const; int available(); int read(); void println(const char*); void printf(const char*, ...) __attribute__((format(printf,2,3))); };
extern SerialT Serial;
