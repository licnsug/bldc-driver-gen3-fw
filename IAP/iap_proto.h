/**
  ******************************************************************************
  * @file    iap_proto.h
  * @brief   A5 5A framed serial IAP protocol.
  ******************************************************************************
  */
#ifndef IAP_PROTO_H
#define IAP_PROTO_H

#include <stddef.h>
#include <stdint.h>

#define IAP_SOF0              0xA5U
#define IAP_SOF1              0x5AU
#define IAP_MAX_PAYLOAD       1024U
#define IAP_HDR_LEN           7U
#define IAP_CRC_LEN           2U
#define IAP_MAX_FRAME         (IAP_HDR_LEN + IAP_MAX_PAYLOAD + IAP_CRC_LEN)

#define IAP_CMD_ENTER         0x01U
#define IAP_CMD_ERASE         0x02U
#define IAP_CMD_DATA          0x03U
#define IAP_CMD_VERIFY        0x04U
#define IAP_CMD_GO            0x05U
#define IAP_CMD_CANCEL        0x06U
#define IAP_CMD_ACK           0x81U
#define IAP_CMD_NAK           0x7FU

#define IAP_ERR_NONE          0x00U
#define IAP_ERR_CMD           0x01U
#define IAP_ERR_CRC           0x02U
#define IAP_ERR_RANGE         0x03U
#define IAP_ERR_FLASH         0x04U
#define IAP_ERR_VERIFY        0x05U
#define IAP_ERR_STATE         0x06U

typedef struct
{
  uint8_t ucCmd;
  uint16_t usSeq;
  uint16_t usLen;
  uint8_t aucPayload[IAP_MAX_PAYLOAD];
} IAP_Frame_t;

void IAP_ProtoInit(void);
int IAP_ProtoPush(uint8_t byte, IAP_Frame_t *frame);
uint16_t IAP_ProtoBuild(uint8_t cmd, uint16_t sequence,
                        const uint8_t *payload, uint16_t length,
                        uint8_t *output);
uint16_t IAP_ProtoCrc16(const uint8_t *data, uint32_t length);
uint32_t IAP_ProtoGetDropped(void);

#endif
