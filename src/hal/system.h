#ifndef _HAL_SYSTEM_H_
#define _HAL_SYSTEM_H_

#include <stdint.h>

/**
 * Reset the system/microcontroller
 */
void __attribute__((noreturn)) hal_system_reset(void);

void hal_factory_reset(void);

/**
 * Pseudo-random number, used to spread periodic traffic so that all the devices
 * of a house do not transmit at the same moment (they all boot together after a
 * power cut). Not suitable for cryptography.
 */
uint32_t hal_random_u32(void);

#endif /* _HAL_SYSTEM_H_ */
