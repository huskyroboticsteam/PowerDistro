#ifndef PDU_MONITOR_H
#define PDU_MONITOR_H

#include "ina260.h"
#include <stdint.h>

/* Fault bits recorded for the PDU rails. */
enum
{
    overcurrent12v    = 1u << 0,
    overvoltage12v    = 1u << 1,
    sensor_error_12v  = 1u << 2,
    overcurrent5v     = 1u << 3,
    overvoltage5v     = 1u << 4,
    sensor_error_5v   = 1u << 5,
    estop_active      = 1u << 6
};

/* Latest rail measurements and latched faults.
 *
 * errors records why a rail tripped
 */
typedef struct
{
    ina260_measurements rail12v;
    ina260_measurements rail5v;
    uint32_t errors;
} pdu_monitor_status;

/**
 * Initializes both INA260 sensors and leaves both rails disabled.
 *
 * @param hi2c I2C peripheral used by both sensors
 */
void pdu_monitor_init(I2C_HandleTypeDef *hi2c);

/**
 * Reads both sensors and disables a rail if it reports a fault.
 */
void pdu_monitor_update(void);

/**
 * Enables each rail only if its sensor is ready and no fault is latched.
 */
void pdu_monitor_enableRails(void);

/**
 * Handles an INA260 alert interrupt and immediately disables its rail.
 *
 * @param gpio_pin GPIO pin that triggered the interrupt
 */
void pdu_monitor_handleAlert(uint16_t gpio_pin);

/**
 * Emergency stop: disables both rails and latches them off.
 */
void pdu_monitor_estop(void);

/**
 * Returns the current measurements and latched fault flags.
 *
 * @return pointer to the monitor's status
 */
const pdu_monitor_status *pdu_monitor_getStatus(void);

#endif
