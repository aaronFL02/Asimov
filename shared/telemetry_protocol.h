#ifndef ASIMOV_TELEMETRY_PROTOCOL_H
#define ASIMOV_TELEMETRY_PROTOCOL_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Fixed 128-bit GATT UUIDs (must match ESP32-C3 firmware exactly) */
#define ASIMOV_SERVICE_UUID      "7a1f0001-4d3e-4c6a-9b2f-a51a0f000001"
#define ASIMOV_CHAR_CMD_UUID     "7a1f0002-4d3e-4c6a-9b2f-a51a0f000001" /* Qt -> ESP32 (Write)  */
#define ASIMOV_CHAR_TELEM_UUID   "7a1f0003-4d3e-4c6a-9b2f-a51a0f000001" /* ESP32 -> Qt (Notify) */

/* Framing constants */
#define ASIMOV_MAGIC_0             0xAAu
#define ASIMOV_MAGIC_1             0x55u
#define ASIMOV_SPI_FRAME_SIZE      256u
#define ASIMOV_SPI_PAYLOAD_MAX     246u
#define ASIMOV_LOG_BATCH_DATA_MAX  240u

/* Message opcodes (shared across SPI & BLE) */
typedef enum {
    /* Robot / ESP32 -> Qt (or STM32 -> ESP32) */
    MSG_SCHEMA_INFO     = 0x01,
    MSG_LOG_BATCH       = 0x02, /* 1 row @ 100 ms basic mode OR N rows @ 1 ms debug mode */
    MSG_RUN_START       = 0x03,
    MSG_RUN_STOP        = 0x04,
    MSG_DUMP_START      = 0x05,
    MSG_DUMP_END        = 0x06,
    MSG_CMD_ACK         = 0x07,
    MSG_NOP_POLL        = 0x08, /* STM32 -> ESP32 idle poll */

    /* Qt -> ESP32 (or forwarded to STM32 via MISO) */
    MSG_CMD_GET_SCHEMA  = 0x10,
    MSG_CMD_START_RUN   = 0x11,
    MSG_CMD_STOP_RUN    = 0x12,
    MSG_CMD_RESET_RUN   = 0x13,
    MSG_CMD_SET_PROFILE = 0x14,
    MSG_CMD_REQ_DUMP    = 0x15,
    MSG_CMD_REQ_CHUNKS  = 0x16,
    MSG_CMD_PING        = 0x1F
} AsimovMsgType;

/* Bitmask for header.flags */
typedef enum {
    FLAG_RUNNING       = (1u << 0),
    FLAG_LIVE_STREAM   = (1u << 1),
    FLAG_PARTIAL_FLUSH = (1u << 2),
    FLAG_STM_OVERRUN   = (1u << 3),
    FLAG_ESP_OVERRUN   = (1u << 4)
} AsimovFrameFlags;

#if defined(_MSC_VER)
#pragma pack(push, 1)
#define ASIMOV_PACKED
#else
#define ASIMOV_PACKED __attribute__((packed))
#endif

/* 8-byte header shared by both SpiFrame256 and variable-length BLE frames:
 *   [magic 2B][msg_type 1B][flags 1B][seq 2B][payload_len 2B][payload N][crc16 2B]
 * All multi-byte fields are little-endian (ARM, RISC-V, x86-64).
 */
typedef struct ASIMOV_PACKED {
    uint8_t  magic[2];
    uint8_t  msg_type;
    uint8_t  flags;
    uint16_t seq;
    uint16_t payload_len;
} AsimovFrameHeader;

/* Fixed 256-byte frame for STM32 <-> ESP32-C3 full-duplex SPI DMA */
typedef struct ASIMOV_PACKED {
    AsimovFrameHeader hdr;
    uint8_t           payload[ASIMOV_SPI_PAYLOAD_MAX];
    uint16_t          crc16;
} SpiFrame256;

/* Payload layout inside payload[] when msg_type == MSG_LOG_BATCH */
typedef struct ASIMOV_PACKED {
    uint32_t first_tick_ms;
    uint8_t  schema_id;
    uint8_t  row_count;
    uint8_t  rows[ASIMOV_LOG_BATCH_DATA_MAX];
} LogBatchPayload;

#if defined(_MSC_VER)
#pragma pack(pop)
#endif

#if defined(__cplusplus)
#define ASIMOV_STATIC_ASSERT(cond, msg) static_assert(cond, msg)
#else
#define ASIMOV_STATIC_ASSERT(cond, msg) _Static_assert(cond, msg)
#endif

ASIMOV_STATIC_ASSERT(sizeof(AsimovFrameHeader) == 8,   "AsimovFrameHeader must be 8 bytes");
ASIMOV_STATIC_ASSERT(sizeof(SpiFrame256)       == 256, "SpiFrame256 must be 256 bytes");
ASIMOV_STATIC_ASSERT(sizeof(LogBatchPayload)   == 246, "LogBatchPayload must be 246 bytes");

/* CRC-16/CCITT-FALSE (poly 0x1021, init 0xFFFF, xorout 0x0000) */
static inline uint16_t asimov_crc16(const uint8_t *data, size_t len)
{
    uint16_t crc = 0xFFFFu;
    for (size_t i = 0; i < len; ++i) {
        crc ^= (uint16_t)((uint16_t)data[i] << 8);
        for (int b = 0; b < 8; ++b) {
            if (crc & 0x8000u)
                crc = (uint16_t)((crc << 1) ^ 0x1021u);
            else
                crc = (uint16_t)(crc << 1);
        }
    }
    return crc;
}

#ifdef __cplusplus
}
#endif

#endif /* ASIMOV_TELEMETRY_PROTOCOL_H */