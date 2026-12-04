#ifndef PDU_CAN_H
#define PDU_CAN_H

#include "main.h"
#include "CAN26.h"

// This board's CAN26 identity (assigned by leads)
#define CAN_UUID_PDU            ((CANDeviceUUID_t)0x22)

// Firmware version reported to the Jetson (bump on every release)
#define PDU_FW_NAME             "pdu"
#define PDU_FW_VERSION          1U

/*
 * RailStatus packet (proposed for CAN26, not merged yet).
 * Built locally until CAN26 adds it; then delete this and use the library's.
 *
 * byte: 0     1       2       3-4          5-6          7
 *       cmd   sender  railId  voltage f16  current f16  fault bits
 */
#ifndef CAN_COMMAND_ID__POWER_RAIL_STATUS
#define CAN_COMMAND_ID__POWER_RAIL_STATUS ((CANCommand_t)0x1B)
#endif

#define PDU_RAIL_12V            0U
#define PDU_RAIL_5V             1U

// per-rail fault bits (byte 7 of RailStatus)
#define PDU_RAIL_FAULT_OVERCURRENT  (1u << 0)
#define PDU_RAIL_FAULT_OVERVOLTAGE  (1u << 1)
#define PDU_RAIL_FAULT_SENSOR       (1u << 2)

// heartbeat state byte
#define PDU_STATE_RUNNING       1U
#define PDU_STATE_FAULT         2U
#define PDU_STATE_ESTOPPED      3U

/**
 * Starts CAN26 on the given FDCAN peripheral with this board's UUID.
 *
 * @return 0 on success, CAN26/HAL error code otherwise
 */
uint8_t pdu_can_init(FDCAN_HandleTypeDef *hfdcan);

/**
 * Sends one RailStatus packet per rail to the Jetson.
 */
void pdu_can_sendStatus(void);

/**
 * Sends the universal heartbeat; error = pdu_monitor errors bitmask.
 */
void pdu_can_sendHeartbeat(void);

/**
 * Drains the RX FIFO and handles E-Stop, version requests, status requests
 * and acknowledgements. Call every main loop pass.
 */
void pdu_can_poll(void);

#endif
