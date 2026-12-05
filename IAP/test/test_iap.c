#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "iap_crc32.h"
#include "iap_layout.h"
#include "iap_proto.h"
#include "iap_record.h"

static void printHex(const uint8_t *data, uint32_t length)
{
  uint32_t index;
  for(index = 0U; index < length; index++)
  {
    printf("%02X", data[index]);
  }
  printf("\n");
}

static int hexToBin(const char *hex, uint8_t *output, uint32_t capacity)
{
  uint32_t length = (uint32_t)strlen(hex) / 2U;
  uint32_t index;

  if(length > capacity)
  {
    return -1;
  }
  for(index = 0U; index < length; index++)
  {
    unsigned int value;
    if(sscanf(hex + index * 2U, "%2x", &value) != 1)
    {
      return -1;
    }
    output[index] = (uint8_t)value;
  }
  return (int)length;
}

int main(int argc, char **argv)
{
  if(argc < 2)
  {
    printf("usage: test_iap vectors|record|frames|parse <hex>\n");
    return 2;
  }

  if(strcmp(argv[1], "vectors") == 0)
  {
    static const char *patterns[] = {
      "", "a", "abc", "123456789",
      "The quick brown fox jumps over the lazy dog"
    };
    uint32_t index;

    for(index = 0U; index < sizeof(patterns) / sizeof(patterns[0]); index++)
    {
      uint32_t length = (uint32_t)strlen(patterns[index]);
      printf("CRC %08X %u\n",
             IAP_Crc32((const uint8_t *)patterns[index], length), length);
    }
    return 0;
  }

  if(strcmp(argv[1], "record") == 0)
  {
    uint8_t record[IAP_REC_SIZE];
    uint8_t page[4U * IAP_REC_SIZE];
    uint32_t sequence;
    uint32_t state;
    uint32_t size;
    uint32_t crc;
    uint32_t version;

    memset(page, 0xFF, sizeof(page));
    IAP_RecordBuild(record, 7U, IAP_STATE_DL_REQUEST, IAP_APP_MAX_SIZE, 0U, 0U);
    printf("REC_DL ");
    printHex(record, IAP_REC_SIZE);
    memcpy(page, record, IAP_REC_SIZE);

    IAP_RecordBuild(record, 8U, IAP_STATE_APP_VALID, 20132U, 0xDEADBEEFU, 3U);
    printf("REC_APP ");
    printHex(record, IAP_REC_SIZE);
    memcpy(page + IAP_REC_SIZE, record, IAP_REC_SIZE);

    printf("VALID_DL %d\n", IAP_RecordIsValid(page));
    printf("VALID_APP %d\n", IAP_RecordIsValid(page + IAP_REC_SIZE));
    printf("FREE_SLOT %ld\n",
           (long)IAP_RecordFindFreeSlot(page, sizeof(page)));
    if(IAP_RecordScan(page, sizeof(page), &sequence, &state,
                      &size, &crc, &version))
    {
      printf("SCAN %u %u %u %08X %u\n", sequence, state, size, crc, version);
    }
    return 0;
  }

  if(strcmp(argv[1], "frames") == 0)
  {
    uint8_t output[IAP_MAX_FRAME];
    uint8_t payload[5] = {1U, 2U, 3U, 4U, 5U};
    uint16_t length;

    length = IAP_ProtoBuild(IAP_CMD_ENTER, 0x1234U, NULL, 0U, output);
    printf("F0 ");
    printHex(output, length);

    length = IAP_ProtoBuild(IAP_CMD_DATA, 1U, payload, sizeof(payload), output);
    printf("F1 ");
    printHex(output, length);

    length = IAP_ProtoBuild(IAP_CMD_ACK, 0xFFFFU, NULL, 0U, output);
    printf("F2 ");
    printHex(output, length);
    return 0;
  }

  if(strcmp(argv[1], "parse") == 0)
  {
    static uint8_t input[8192];
    IAP_Frame_t frame;
    int length;
    int index;
    int frames = 0;
    int dropped = 0;

    if(argc < 3)
    {
      return 2;
    }

    length = hexToBin(argv[2], input, sizeof(input));
    if(length < 0)
    {
      return 2;
    }

    IAP_ProtoInit();
    for(index = 0; index < length; index++)
    {
      int result = IAP_ProtoPush(input[index], &frame);
      if(result == 1)
      {
        printf("PARSE %u %u %u\n", frame.ucCmd, frame.usSeq, frame.usLen);
        frames++;
      }
      else if(result == -1)
      {
        dropped++;
      }
    }
    printf("SUMMARY %d %d\n", frames, dropped);
    return 0;
  }

  return 2;
}
