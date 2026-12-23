#include "hal/system.h"
#include "hal/zigbee.h"
#include "stub/machine_io.h"
#include <stdio.h>
#include <stdlib.h>

void hal_system_reset(void) {
    io_log("SYSTEM",
           "System reset requested - performing graceful stub shutdown");
    io_log("SYSTEM",
           "In real hardware, this would trigger a complete system reset");
    io_log("SYSTEM", "Stub application exiting with code 0");
    exit(0);
}

void hal_factory_reset(void) {
    io_log("SYSTEM", "Factory reset requested - performing stub factory reset");
    io_log(
        "SYSTEM",
        "In real hardware, this would clear all non-volatile memory to defaults");

    hal_zigbee_leave_network();
}

// Deterministic, so that tests can rely on exact timings. A test that needs
// another value sets it in the environment.
uint32_t hal_random_u32(void) {
    const char *value = getenv("STUB_RANDOM");

    return value != NULL ? (uint32_t)strtoul(value, NULL, 10) : 0;
}
