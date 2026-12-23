#include "reset.h"
#include "hal/nvm.h"
#include "hal/printf_selector.h"
#include "hal/system.h"
#include "hal/tasks.h"
#include "hal/timer.h"
#include <stdint.h>

static hal_task_t reset_task;

static uint8_t  hold_reset_open      = 0;
static uint32_t hold_reset_opened_ms = 0;

void hold_reset_window_open(void) {
    hold_reset_open      = 1;
    hold_reset_opened_ms = hal_millis();
}

// Runs all the time and closes the window for good. Comparing the clock only when
// the button is held would open it again each time the clock wraps (49 days).
void hold_reset_window_update(void) {
    if (hold_reset_open &&
        (uint32_t)(hal_millis() - hold_reset_opened_ms) >= HOLD_RESET_WINDOW_MS) {
        hold_reset_open = 0;
    }
}

uint8_t hold_reset_window_is_open(void) {
    return hold_reset_open;
}

__attribute__((noreturn)) void reset_all() {
    printf("RESET ALL!\r\n");
    hal_nvm_clear_all();
    hal_factory_reset();
    hal_system_reset();
}

void reset_all_handler(void *arg) {
    reset_all();
}

void reboot_handler(void *arg) {
    hal_system_reset();
}

void schedule_full_reset(uint16_t delay_ms) {
    reset_task.handler = reset_all_handler;
    hal_tasks_init(&reset_task);
    hal_tasks_schedule(&reset_task,
                       delay_ms != 0 ? delay_ms : DEFAULT_RESET_DELAY_MS);
}

void schedule_reboot(uint16_t delay_ms) {
    reset_task.handler = reboot_handler;
    hal_tasks_init(&reset_task);
    hal_tasks_schedule(&reset_task,
                       delay_ms != 0 ? delay_ms : DEFAULT_RESET_DELAY_MS);
}
