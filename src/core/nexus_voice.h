#pragma once
#include <Arduino.h>
// Shared exclusively by the UI or the HTTPS worker while a request is reserved.
constexpr size_t primeCapacity = 960000;
inline uint8_t *primeBuffer = nullptr;
inline size_t primeLength = 0;
inline void primeErase() {
    if (primeBuffer && primeLength) memset(primeBuffer, 0, primeLength);
    primeLength = 0;
}
