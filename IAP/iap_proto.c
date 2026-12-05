#include "iap_proto.h"

#define ST_SOF0     0U
#define ST_SOF1     1U
#define ST_HEADER   2U
#define ST_PAYLOAD  3U
#define ST_CRC      4U

static uint8_t s_state;
static uint8_t s_header[IAP_HDR_LEN - 2U];
static uint8_t s_header_index;
static uint16_t s_payload_index;
static uint16_t s_payload_length;
static uint8_t s_crc[IAP_CRC_LEN];
static uint8_t s_crc_index;
static uint16_t s_running_crc;
static uint32_t s_dropped;

static uint16_t prvRead16(const uint8_t *data)
{
  return (uint16_t)((uint16_t)data[0] | ((uint16_t)data[1] << 8));
}

static uint16_t prvCrc16Byte(uint16_t crc, uint8_t byte)
{
  uint8_t bit;

  crc ^= (uint16_t)((uint16_t)byte << 8);
  for(bit = 0U; bit < 8U; bit++)
  {
    if((crc & 0x8000U) != 0U)
    {
      crc = (uint16_t)((crc << 1) ^ 0x1021U);
    }
    else
    {
      crc = (uint16_t)(crc << 1);
    }
  }

  return crc;
}

void IAP_ProtoInit(void)
{
  s_state = ST_SOF0;
  s_header_index = 0U;
  s_payload_index = 0U;
  s_payload_length = 0U;
  s_crc_index = 0U;
  s_running_crc = 0xFFFFU;
  s_dropped = 0U;
}

uint16_t IAP_ProtoCrc16(const uint8_t *data, uint32_t length)
{
  uint16_t crc = 0xFFFFU;
  uint32_t index;

  for(index = 0U; index < length; index++)
  {
    crc = prvCrc16Byte(crc, data[index]);
  }

  return crc;
}

int IAP_ProtoPush(uint8_t byte, IAP_Frame_t *frame)
{
  int result = 0;

  switch(s_state)
  {
    case ST_SOF0:
      if(byte == IAP_SOF0)
      {
        s_state = ST_SOF1;
      }
      break;

    case ST_SOF1:
      if(byte == IAP_SOF1)
      {
        s_header_index = 0U;
        s_running_crc = 0xFFFFU;
        s_state = ST_HEADER;
      }
      else if(byte != IAP_SOF0)
      {
        s_state = ST_SOF0;
      }
      break;

    case ST_HEADER:
      s_header[s_header_index] = byte;
      s_header_index++;
      s_running_crc = prvCrc16Byte(s_running_crc, byte);
      if(s_header_index >= (IAP_HDR_LEN - 2U))
      {
        s_payload_length = prvRead16(&s_header[3]);
        if(s_payload_length > IAP_MAX_PAYLOAD)
        {
          s_dropped++;
          s_state = ST_SOF0;
          result = -1;
        }
        else
        {
          s_payload_index = 0U;
          s_crc_index = 0U;
          s_state = (s_payload_length == 0U) ? ST_CRC : ST_PAYLOAD;
        }
      }
      break;

    case ST_PAYLOAD:
      if(frame != NULL)
      {
        frame->aucPayload[s_payload_index] = byte;
      }
      s_running_crc = prvCrc16Byte(s_running_crc, byte);
      s_payload_index++;
      if(s_payload_index >= s_payload_length)
      {
        s_state = ST_CRC;
      }
      break;

    case ST_CRC:
      s_crc[s_crc_index] = byte;
      s_crc_index++;
      if(s_crc_index >= IAP_CRC_LEN)
      {
        if(s_running_crc == prvRead16(s_crc))
        {
          if(frame != NULL)
          {
            frame->ucCmd = s_header[0];
            frame->usSeq = prvRead16(&s_header[1]);
            frame->usLen = s_payload_length;
          }
          result = 1;
        }
        else
        {
          s_dropped++;
          result = -1;
        }
        s_state = ST_SOF0;
      }
      break;

    default:
      s_state = ST_SOF0;
      break;
  }

  return result;
}

uint16_t IAP_ProtoBuild(uint8_t cmd, uint16_t sequence,
                        const uint8_t *payload, uint16_t length,
                        uint8_t *output)
{
  uint32_t index;
  uint16_t crc;

  if((length > IAP_MAX_PAYLOAD) || (output == NULL) ||
     ((length > 0U) && (payload == NULL)))
  {
    return 0U;
  }

  output[0] = IAP_SOF0;
  output[1] = IAP_SOF1;
  output[2] = cmd;
  output[3] = (uint8_t)(sequence & 0xFFU);
  output[4] = (uint8_t)((sequence >> 8) & 0xFFU);
  output[5] = (uint8_t)(length & 0xFFU);
  output[6] = (uint8_t)((length >> 8) & 0xFFU);

  for(index = 0U; index < length; index++)
  {
    output[IAP_HDR_LEN + index] = payload[index];
  }

  crc = IAP_ProtoCrc16(&output[2], 5U + length);
  output[IAP_HDR_LEN + length] = (uint8_t)(crc & 0xFFU);
  output[IAP_HDR_LEN + length + 1U] = (uint8_t)((crc >> 8) & 0xFFU);

  return (uint16_t)(IAP_HDR_LEN + length + IAP_CRC_LEN);
}

uint32_t IAP_ProtoGetDropped(void)
{
  return s_dropped;
}
