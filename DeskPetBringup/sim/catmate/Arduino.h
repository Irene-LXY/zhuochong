#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" uint32_t millis(void);
#include "../drivers/mocks/Arduino.h"
inline int64_t esp_timer_get_time() { return int64_t(Mock::now) * 1000; }
inline void configTime(long, int, const char*, const char*) {}
#else
uint32_t millis(void);
#endif
