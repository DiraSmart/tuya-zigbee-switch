#include "hal/timer.h"
#pragma pack(push, 1)
#include "tl_common.h"
#pragma pack(pop)
#include <stdint.h>

// clock_time() is a 32-bit counter running at 16 MHz, so it wraps every 268 s.
// Dividing it directly made the millisecond clock jump back to zero on every
// wrap, and any interval that crossed (or was longer than) a wrap was computed
// wrong. Accumulate the elapsed ticks instead: the unsigned subtraction is
// correct across a wrap as long as this runs at least once every 268 s, which
// app_task() guarantees.
//
// Not reentrant: call it from tasks only, never from an interrupt handler.
uint32_t hal_millis() {
    static uint32_t last_ticks = 0;
    static uint32_t rest_ticks = 0;
    static uint32_t millis     = 0;

    uint32_t now     = clock_time();
    uint32_t elapsed = now - last_ticks;

    last_ticks  = now;
    millis     += elapsed / CLOCK_16M_SYS_TIMER_CLK_1MS;
    rest_ticks += elapsed % CLOCK_16M_SYS_TIMER_CLK_1MS;
    if (rest_ticks >= CLOCK_16M_SYS_TIMER_CLK_1MS) {
        rest_ticks -= CLOCK_16M_SYS_TIMER_CLK_1MS;
        millis++;
    }
    return millis;
}
