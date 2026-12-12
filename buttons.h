// Debounced buttons with short / long press detection (polled from loop()).
#pragma once
#include <Arduino.h>

enum class Btn : uint8_t { None, UpperShort, LowerShort, UpperLong, LowerLong };

namespace buttons {
void begin();
Btn poll();   // at most one event per call
uint32_t upperHeldMs();   // how long the upper button is held right now, 0 = not pressed
}
