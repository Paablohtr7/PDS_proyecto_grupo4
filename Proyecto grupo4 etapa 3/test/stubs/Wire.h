#pragma once
#include <stdint.h>
struct WireT { void begin(int,int); void setClock(int); void beginTransmission(uint8_t); void write(uint8_t); int endTransmission(bool=true); int requestFrom(uint8_t,uint8_t); int read(); };
extern WireT Wire;
