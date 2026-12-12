#include "buttons.h"
#include "settings.h"
#include "cfg.h"

namespace {

const uint32_t DEBOUNCE_MS = 25;

struct Key {
  uint8_t pin;
  bool raw;          // last raw reading
  bool pressed;      // debounced state
  bool longSent;     // long press already reported for this press
  uint32_t changedAt;
  uint32_t downAt;
};

Key s_upper = {0, false, false, false, 0, 0};   // pins set in begin(), after cfg is loaded
Key s_lower = {0, false, false, false, 0, 0};

// 0 = nothing, 1 = short press (on release), 2 = long press (while held)
uint8_t update(Key& k, uint32_t now) {
  const bool raw = digitalRead(k.pin) == LOW;     // active low, pull-up
  if (raw != k.raw) {
    k.raw = raw;
    k.changedAt = now;
  }
  if (k.raw != k.pressed && now - k.changedAt >= DEBOUNCE_MS) {
    k.pressed = k.raw;
    if (k.pressed) {
      k.downAt = now;
      k.longSent = false;
    } else if (!k.longSent) {
      return 1;
    }
  }
  if (k.pressed && !k.longSent && now - k.downAt >= LONG_PRESS_MS) {
    k.longSent = true;                             // fire immediately, not on release
    return 2;
  }
  return 0;
}

}  // namespace

namespace buttons {

void begin() {
  s_upper.pin = cfg_store::upperButtonPin();     // swapped when the board is rotated
  s_lower.pin = cfg_store::lowerButtonPin();
  pinMode(s_upper.pin, INPUT_PULLUP);
  pinMode(s_lower.pin, INPUT_PULLUP);
}

Btn poll() {
  const uint32_t now = millis();
  const uint8_t u = update(s_upper, now);
  const uint8_t l = update(s_lower, now);
  if (u == 2) return Btn::UpperLong;
  if (l == 2) return Btn::LowerLong;
  if (u == 1) return Btn::UpperShort;
  if (l == 1) return Btn::LowerShort;
  return Btn::None;
}

uint32_t upperHeldMs() { return s_upper.pressed ? millis() - s_upper.downAt : 0; }

}  // namespace buttons
