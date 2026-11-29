#include "ina260.h"

#define INA260_TIMEOUT_MS 5U

/**
 * Checks whether an INA260 instance has a valid I2C handle and address.
 *
 * @param sensor the sensor instance to check
 *
 * @return true if the instance is valid, false otherwise
 */
static bool isValidSensor(const ina260 *sensor)
{
    return sensor != NULL && sensor -> hi2c != NULL && sensor -> address <= 0x7F;
}

/**
 * Reads a 16 bit register using the HAL_I2C_Mem_Read function.
 *
 * @param sensor the ina260 to be read from
 * @param register the register to be read from
 * @param value where the value read will be stored
 *
 * @return success if the operation completes successfully, i2c_error if not
 */
static ina260_status readRegister16Bit(ina260 *sensor, uint8_t reg, uint16_t *value)
{
    if (!isValidSensor(sensor) || value == NULL)
    {
        return invalid_argument;
    }

    uint8_t buffer[2] = {0, 0};

    if (HAL_I2C_Mem_Read(sensor -> hi2c, (uint16_t) sensor -> address << 1, reg,
                         I2C_MEMADD_SIZE_8BIT, buffer, 2,
                         INA260_TIMEOUT_MS) != HAL_OK)
    {
        return i2c_error;
    }

    *value = ((uint16_t) buffer[0] << 8) | buffer[1];

    return success;
}

/**
 * Writes to a 16 bit register using the HAL_I2C_Mem_Write function.
 *
 * @param sensor the ina260 to be written to
 * @param register the register to be written to
 * @param value the value to write
 *
 * @return success if the operation completes successfully, i2c_error if not
 */
static ina260_status writeRegister16Bit(ina260 *sensor, uint8_t reg, uint16_t value)
{
    if (!isValidSensor(sensor))
    {
        return invalid_argument;
    }

    uint8_t buffer[2] = {0, 0};

    buffer[0] = (uint8_t)((value >> 8) & 0xFF);
    buffer[1] = (uint8_t)(value & 0xFF);

    if (HAL_I2C_Mem_Write(sensor -> hi2c, (uint16_t) sensor -> address << 1, reg,
                          I2C_MEMADD_SIZE_8BIT, buffer, 2,
                          INA260_TIMEOUT_MS) != HAL_OK)
    {
        return i2c_error;
    }

    return success;
}

/**
 * Initializes an ina260 instance.
 *
 * @param sensor a pointer to the instance of ina 260 to be initialized
 * @param hi2c the peripheral being controlled by this instance
 * @param address the 7-bit I2C address of the chip
 *
 * @return success if the operation completes successfully; otherwise an
 *         error describing invalid arguments, I2C failure, wrong device ID
 */
ina260_status ina260_init(ina260 *sensor, I2C_HandleTypeDef *hi2c, 
                          uint8_t address, float overcurrent_limit_A, 
                          float overvoltage_limit_V)
{
    if (sensor == NULL || hi2c == NULL || address > 0x7F)
    {
        return invalid_argument;
    }

    sensor -> hi2c = hi2c;
    sensor -> address = address;
    sensor -> overcurrent_limit_A = overcurrent_limit_A;
    sensor -> overvoltage_limit_V = overvoltage_limit_V;

    uint16_t mfg_id = 0;
    ina260_status result = readRegister16Bit(sensor, manufacturerIDRegister, &mfg_id);

    if (result != success)
    {
        return result;
    }

    if (mfg_id != manufacturerIDValue)
    {
        return invalid_id;
    }

    return success;
}

/**
 * Configures one INA260 threshold alert (only one at a time is allowed)
 *
 * @param sensor the sensor to configure
 * @param type the alert type to enable
 * @param latch true to keep the alert until its status is read, false for not
 *
 * @return success if the alert is configured, otherwise an error status
 */
ina260_status ina260_configureAlert(ina260 *sensor, ina260_alert_type type,
                                    bool latch)
{
    if (!isValidSensor(sensor))
    {
        return invalid_argument;
    }

    uint16_t limit;
    uint16_t alert_enable;

    switch (type)
    {
        case overcurrent_alert:
            limit = (uint16_t) (sensor -> overcurrent_limit_A /
                               (currentLSB_mA / 1000.0f));
            alert_enable = overcurrentEnable;
            break;

        case overvoltage_alert:
            limit = (uint16_t)(sensor->overvoltage_limit_V /
                               (voltageLSB_mV / 1000.0f));
            alert_enable = overvoltageEnable;
            break;

        default:
            return invalid_argument;
    }

    ina260_status result = writeRegister16Bit(sensor, maskEnableRegister, 0);
    if (result != success)
    {
        return result;
    }

    result = writeRegister16Bit(sensor, alertLimitRegister, limit);
    if (result != success)
    {
        return result;
    }

    uint16_t mask = alert_enable;
    if (latch)
    {
        mask |= latchEnable;
    }

    return writeRegister16Bit(sensor, maskEnableRegister, mask);
}

/**
 * Reads which configured INA260 alert function has triggered.
 *
 * @param sensor the sensor to read from
 * @param overcurrent_active where the overcurrent alert state will be stored
 * @param overvoltage_active where the overvoltage alert state will be stored
 *
 * @return success if the status is read, otherwise an error status
 */
ina260_status ina260_readAlertStatus(ina260 *sensor, bool *overcurrent_active,
                                     bool *overvoltage_active)
{
    if (overcurrent_active == NULL || overvoltage_active == NULL)
    {
        return invalid_argument;
    }

    uint16_t raw_status = 0;
    ina260_status result = readRegister16Bit(sensor, maskEnableRegister,
                                              &raw_status);
    if (result != success)
    {
        return result;
    }

    bool alert_active = (raw_status & alertFunctionFlag) != 0;
    *overcurrent_active = alert_active && (raw_status & overcurrentEnable) != 0;
    *overvoltage_active = alert_active && (raw_status & overvoltageEnable) != 0;

    return success;
}

/**
 * Reads the current of an INA260 instance in amps.
 *
 * @param sensor the sensor to be read from
 * @param current where the current reading will be stored
 *
 * @return success if the operation completes successfully, i2c_error if not
 */
ina260_status ina260_readCurrent(ina260 *sensor, float *current)
{
    if (current == NULL)
    {
        return invalid_argument;
    }

    uint16_t rawCurrent = 0;
    ina260_status result = readRegister16Bit(sensor, currentRegister, &rawCurrent);
    if (result != success)
    {
        return result;
    }

    *current = ((int16_t) rawCurrent * currentLSB_mA) / 1000.0f; // convert to Amps

    return success;
}

/**
 * Reads the bus voltage of an INA260 instance in volts.
 *
 * @param sensor the sensor to be read from
 * @param voltage where the voltage reading will be stored
 *
 * @return success if the operation completes successfully, i2c_error if not
 */
ina260_status ina260_readVoltage(ina260 *sensor, float *voltage)
{
    if (voltage == NULL)
    {
        return invalid_argument;
    }

    uint16_t rawVoltage = 0;
    ina260_status result = readRegister16Bit(sensor, voltageRegister, &rawVoltage);
    if (result != success)
    {
        return result;
    }

    *voltage = (rawVoltage * voltageLSB_mV) / 1000.0f; // convert to Volts

    return success;
}

/**
 * Reads the power of an INA260 instance in watts.
 *
 * @param sensor the sensor to be read from
 * @param power where the power reading will be stored
 *
 * @return success if the operation completes successfully, i2c_error if not
 */
ina260_status ina260_readPower(ina260 *sensor, float *power)
{
    if (power == NULL)
    {
        return invalid_argument;
    }

    uint16_t rawPower = 0;
    ina260_status result = readRegister16Bit(sensor, powerRegister, &rawPower);
    if (result != success)
    {
        return result;
    }

    *power = (rawPower * powerLSB_mW) / 1000.0f; // convert to Watts

    return success;
}

/**
 * Reads current, bus voltage, and power from an INA260 instance.
 *
 * @param sensor the sensor to read from
 * @param measurements where the readings will be stored
 *
 * @return success if all readings are collected, otherwise an error status
 */
ina260_status ina260_readAll(ina260 *sensor, ina260_measurements *measurements)
{
    if (measurements == NULL)
    {
        return invalid_argument;
    }

    ina260_measurements values;
    ina260_status result = ina260_readCurrent(sensor, &values.current_A);
    if (result != success)
    {
        return result;
    }

    result = ina260_readVoltage(sensor, &values.voltage_V);
    if (result != success)
    {
        return result;
    }

    result = ina260_readPower(sensor, &values.power_W);
    if (result != success)
    {
        return result;
    }

    result = ina260_readAlertStatus(sensor, &values.overcurrent,
                                    &values.overvoltage);
    if (result != success)
    {
        return result;
    }

    // redundant, just in case something else goes wrong (fail-safe)
    if (sensor -> overcurrent_limit_A > 0.0f && values.current_A > sensor -> overcurrent_limit_A)
    {
        values.overcurrent = true;
    }

    if (sensor -> overvoltage_limit_V > 0.0f && values.voltage_V > sensor -> overvoltage_limit_V)
    {
        values.overvoltage = true;
    }

    *measurements = values;
    return success;
}