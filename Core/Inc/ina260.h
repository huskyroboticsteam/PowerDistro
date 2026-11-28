#ifndef INA260_H
#define INA260_H

#include <stdbool.h>
#include <stdint.h>
#include "main.h"

// register addresses
#define configurationRegister   0x00
#define currentRegister         0x01
#define voltageRegister         0x02
#define powerRegister           0x03
#define maskEnableRegister      0x06
#define alertLimitRegister      0x07
#define manufacturerIDRegister  0xFE

#define manufacturerIDValue 0x5449

// Register scales
#define currentLSB_mA       1.25f
#define voltageLSB_mV       1.25f
#define powerLSB_mW         10.0f

// bits for mask enable register
#define overcurrentEnable       (1u << 15)
#define overvoltageEnable       (1u << 13)
#define alertFunctionFlag       (1u << 4)
#define latchEnable             (1u << 0)

typedef enum
{
    overcurrent_alert,
    overvoltage_alert
} ina260_alert_type;

typedef struct
{
    float current_A;
    float voltage_V;
    float power_W;
} ina260_measurements;

// address is unshifted 7-bit I2C address
typedef struct 
{
    I2C_HandleTypeDef *hi2c;
    uint8_t address;
} ina260;

// holds all possible error types
typedef enum
{
    success,
    i2c_error,
    invalid_id,
    invalid_argument,
    out_of_range
} ina260_status;

// initialize instance of ina260 that holds necessary details
ina260_status ina260_init(ina260 *sensor, I2C_HandleTypeDef *hi2c, uint8_t address);

// configures one hardware alert. thresholds are in amps or volts, as selected
ina260_status ina260_configureAlert(ina260 *sensor, ina260_alert_type type,
                                    float threshold, bool latch);

// reads whether the configured alert function has triggered
ina260_status ina260_readAlertStatus(ina260 *sensor, bool *alert_active);

// reads all three measurements, output is updated only if all succeed
ina260_status ina260_readAll(ina260 *sensor, ina260_measurements *measurements);

ina260_status ina260_readCurrent(ina260 *sensor, float *current);
ina260_status ina260_readVoltage(ina260 *sensor, float *voltage);
ina260_status ina260_readPower(ina260 *sensor, float *power);

#endif