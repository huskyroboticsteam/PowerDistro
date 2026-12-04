#include "pdu_monitor.h"

#include <stdbool.h>

// 2 retries allowed
#define MAX_ATTEMPTS 3U

static ina260 ina12v;
static ina260 ina5v;

// initialized ok
static bool ina12v_ok;
static bool ina5v_ok;

// hardwarer alert occured
static volatile bool alert12v;
static volatile bool alert5v;

// rail tripped and should stay off
static bool fault12v;
static bool fault5v;

// how many I2C reads in a row have failed (resets after success)
static uint8_t fail12v;
static uint8_t fail5v;

static ina260_measurements m12;
static ina260_measurements m5;
static pdu_monitor_status monitorStatus;

static void enable12v(void)
{
    HAL_GPIO_WritePin(EN_12v_GPIO_Port, EN_12v_Pin, GPIO_PIN_SET);
}

static void disable12v(void)
{
    HAL_GPIO_WritePin(EN_12v_GPIO_Port, EN_12v_Pin, GPIO_PIN_RESET);
}

static void enable5v(void)
{
    HAL_GPIO_WritePin(EN_5v_GPIO_Port, EN_5v_Pin, GPIO_PIN_SET);
}

static void disable5v(void)
{
    HAL_GPIO_WritePin(EN_5v_GPIO_Port, EN_5v_Pin, GPIO_PIN_RESET);
}

/**
 * Initializes both INA260s and arms their overcurrent alerts.
 *
 * @param hi2c I2C peripheral used by both sensors
 */
void pdu_monitor_init(I2C_HandleTypeDef *hi2c)
{
    ina12v_ok = false;
    ina5v_ok = false;

    fault12v = false;
    fault5v = false;

    fail12v = 0U;
    fail5v = 0U;

    m12 = (ina260_measurements) {0};
    m5 = (ina260_measurements) {0};
    
    monitorStatus.rail12v = m12;
    monitorStatus.rail5v = m5;
    monitorStatus.errors = 0U;

    // double check addresses? I can't remember if I checked already...
    ina260_status stat12v = ina260_init(&ina12v, hi2c, 0x40, 6.5f, 13.2f);
    ina260_status stat5v = ina260_init(&ina5v, hi2c, 0x41, 3.0f, 5.5f);

    ina12v_ok = (stat12v == success);
    ina5v_ok = (stat5v == success);

    if (ina12v_ok)
    {
        ina12v_ok =
            ina260_configureAlert(&ina12v, overcurrent_alert, true) == success;
    }
    if (ina5v_ok)
    {
        ina5v_ok =
            ina260_configureAlert(&ina5v, overcurrent_alert, true) == success;
    }

    if (!ina12v_ok)
    {
        fault12v = true;
        monitorStatus.errors |= sensor_error_12v;
    }
    if (!ina5v_ok)
    {
        fault5v = true;
        monitorStatus.errors |= sensor_error_5v;
    }
}

/**
 * Enables each rail only if its INA260 and overcurrent alert are ready.
 */
void pdu_monitor_enableRails(void)
{
    // Turn on a rail only if its INA260 is initialized and no alert/fault has occured.
    if (ina12v_ok && !fault12v && !alert12v)
    {
        enable12v();
        if (alert12v)
        {
            fault12v = true;
            monitorStatus.errors |= overcurrent12v;
            disable12v();
        }
    }

    if (ina5v_ok && !fault5v && !alert5v)
    {
        enable5v();
        if (alert5v)
        {
            fault5v = true;
            monitorStatus.errors |= overcurrent5v;
            disable5v();
        }
    }
}

/**
 * Latches alert flags and updates the readings for healthy rails.
 */
void pdu_monitor_update(void)
{
    if (alert12v)
    {
        fault12v = true;
        monitorStatus.errors |= overcurrent12v;
    }
    
    if (alert5v)
    {
        fault5v = true;
        monitorStatus.errors |= overcurrent5v;
    }

    if (ina12v_ok && !fault12v)
    {
        if (ina260_readAll(&ina12v, &m12) != success)
        {
            if (++fail12v >= MAX_ATTEMPTS)
            {
                ina12v_ok = false;
                fault12v = true;
                monitorStatus.errors |= sensor_error_12v;
                disable12v();
            }
        }
        else
        {
            fail12v = 0U;
            monitorStatus.rail12v = m12;

            if (m12.overcurrent || m12.overvoltage)
            {
                fault12v = true;
                if (m12.overcurrent)
                {
                    monitorStatus.errors |= overcurrent12v;
                }
                if (m12.overvoltage)
                {
                    monitorStatus.errors |= overvoltage12v;
                }
                disable12v();
            }
        }
    }

    if (ina5v_ok && !fault5v)
    {
        if (ina260_readAll(&ina5v, &m5) != success)
        {
            if (++fail5v >= MAX_ATTEMPTS)
            {
                ina5v_ok = false;
                fault5v = true;
                monitorStatus.errors |= sensor_error_5v;
                disable5v();
            }
        }
        else
        {
            fail5v = 0U;
            monitorStatus.rail5v = m5;

            if (m5.overcurrent || m5.overvoltage)
            {
                fault5v = true;
                if (m5.overcurrent)
                {
                    monitorStatus.errors |= overcurrent5v;
                }
                if (m5.overvoltage)
                {
                    monitorStatus.errors |= overvoltage5v;
                }
                disable5v();
            }
        }
    }
}

/**
 * Shuts off the rail associated with an INA260 alert pin.
 *
 * @param GPIO_Pin pin that triggered the interrupt
 */
void pdu_monitor_handleAlert(uint16_t GPIO_Pin)
{
    if (GPIO_Pin == ALERT_12v_Pin)
    {
        disable12v();
        alert12v = true;
    }
    else if (GPIO_Pin == ALERT_5v_Pin)
    {
        disable5v();
        alert5v = true;
    }
}

/**
 * Emergency stop: disables both rails and latches them off until reset.
 */
void pdu_monitor_estop(void)
{
    disable12v();
    disable5v();
    fault12v = true;
    fault5v = true;
    monitorStatus.errors |= estop_active;
}

/**
 * Returns the latest measurements and latched fault bits.
 *
 * @return pointer to the monitor status
 */
const pdu_monitor_status *pdu_monitor_getStatus(void)
{
    return &monitorStatus;
}
