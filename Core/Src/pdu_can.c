#include "pdu_can.h"
#include "pdu_monitor.h"

static FDCAN_HandleTypeDef *can;

static CANDevice_t self = {
    .powerDomain = true,
    .deviceUUID = CAN_UUID_PDU
};

static CANDevice_t jetson = {
    .deviceUUID = CAN_UUID_JETSON
};

static bool estopped;

/**
 * Builds a RailStatus packet (see pdu_can.h for the byte layout).
 */
static CANPacket_t railStatusPacket(uint8_t railId, float voltage, float current, uint8_t faults)
{
    CANPacket_t result = {
        .device = jetson,
        .contentsLength = 6,
        .command = CAN_COMMAND_ID__POWER_RAIL_STATUS,
        .senderUUID = (CANDeviceUUID_t)self.deviceUUID
    };
    result.contents[0] = railId;
    CANStoreFloat16(result.contents + 1, voltage);
    CANStoreFloat16(result.contents + 3, current);
    result.contents[5] = faults;
    return result;
}

/**
 * Converts the pdu_monitor error bits of one rail into RailStatus fault bits.
 */
static uint8_t railFaults(uint32_t errors, uint32_t oc, uint32_t ov, uint32_t sensor)
{
    uint8_t faults = 0U;
    if (errors & oc)     faults |= PDU_RAIL_FAULT_OVERCURRENT;
    if (errors & ov)     faults |= PDU_RAIL_FAULT_OVERVOLTAGE;
    if (errors & sensor) faults |= PDU_RAIL_FAULT_SENSOR;
    return faults;
}

uint8_t pdu_can_init(FDCAN_HandleTypeDef *hfdcan)
{
    can = hfdcan;
    estopped = false;
    return CANInit(can, &self);
}

void pdu_can_sendStatus(void)
{
    const pdu_monitor_status *s = pdu_monitor_getStatus();
    CANPacket_t p;

    p = railStatusPacket(PDU_RAIL_12V, s->rail12v.voltage_V, s->rail12v.current_A,
                         railFaults(s->errors, overcurrent12v, overvoltage12v, sensor_error_12v));
    CANSend(can, &p);

    p = railStatusPacket(PDU_RAIL_5V, s->rail5v.voltage_V, s->rail5v.current_A,
                         railFaults(s->errors, overcurrent5v, overvoltage5v, sensor_error_5v));
    CANSend(can, &p);
}

void pdu_can_sendHeartbeat(void)
{
    uint32_t errors = pdu_monitor_getStatus()->errors;
    uint8_t state = estopped ? PDU_STATE_ESTOPPED
                  : (errors ? PDU_STATE_FAULT : PDU_STATE_RUNNING);

    CANPacket_t p = CANUniversalPacket_HeartBeat(self, jetson, errors, state);
    CANSend(can, &p);
}

/**
 * Handles one received packet.
 */
static void handlePacket(const CANPacket_t *rx)
{
    CANCommand_t cmd = rx->command & 0x7F;          // strip ACK-request bit
    bool ackRequested = (rx->command & 0x80) != 0;
    CANDevice_t replyTo = { .deviceUUID = rx->senderUUID };
    CANPacket_t tx;

    switch (cmd)
    {
        case CAN_COMMAND_ID__E_STOP:
            estopped = true;
            pdu_monitor_estop();
            break;

        case CAN_COMMAND_ID__VERSION_GET:
            tx = CANUniversalPacket_FirmwareVersion(self, replyTo, PDU_FW_NAME, PDU_FW_VERSION);
            CANSend(can, &tx);
            return;                                 // version reply is the ack

        case CAN_COMMAND_ID__POWER_STATUS_GET:
            pdu_can_sendStatus();
            return;                                 // status reply is the ack

        default:
            if (ackRequested)
            {
                // unknown command: ack with failure = true
                tx = CANUniversalPacket_Acknowledge(self, replyTo, true, cmd);
                CANSend(can, &tx);
            }
            return;
    }

    if (ackRequested)
    {
        tx = CANUniversalPacket_Acknowledge(self, replyTo, false, cmd);
        CANSend(can, &tx);
    }
}

void pdu_can_poll(void)
{
    CANPacket_t rx;
    while (CANPollAndReceive(can, &rx) == 1)
    {
        handlePacket(&rx);
    }
}
