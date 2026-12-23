#ifndef RESET_H
#define RESET_H

#include <stdint.h>

#define DEFAULT_RESET_DELAY_MS    300

__attribute__((noreturn)) void reset_all();

// Holding a touch button only resets the device shortly after it is powered up,
// so that cleaning the glass or water on it cannot take a device off the network.
#define HOLD_RESET_WINDOW_MS      (2u * 60u * 1000u)

void hold_reset_window_open(void);
void hold_reset_window_update(void);
uint8_t hold_reset_window_is_open(void);

void schedule_full_reset(uint16_t delay_ms);
void schedule_reboot(uint16_t delay_ms);

#endif // RESET_H
