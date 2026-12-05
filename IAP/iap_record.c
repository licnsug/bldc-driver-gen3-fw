#include <stddef.h>

#include "iap_record.h"
#include "iap_crc32.h"

#define IAP_RECORD_CRC_OFFSET 28U

void IAP_RecordBuild(uint8_t *buffer, uint32_t sequence, uint32_t state,
                     uint32_t size, uint32_t crc32, uint32_t version)
{
  uint32_t *words = (uint32_t *)buffer;

  words[0] = IAP_REC_MAGIC;
  words[1] = sequence;
  words[2] = state;
  words[3] = size;
  words[4] = crc32;
  words[5] = version;
  words[6] = 0xFFFFFFFFUL;
  words[7] = IAP_Crc32(buffer, IAP_RECORD_CRC_OFFSET);
}

int IAP_RecordIsValid(const uint8_t *buffer)
{
  const uint32_t *words = (const uint32_t *)buffer;

  if(words[0] != IAP_REC_MAGIC)
  {
    return 0;
  }

  return (IAP_Crc32(buffer, IAP_RECORD_CRC_OFFSET) == words[7]) ? 1 : 0;
}

int IAP_RecordScan(const uint8_t *page, uint32_t page_size,
                   uint32_t *sequence, uint32_t *state,
                   uint32_t *size, uint32_t *crc32, uint32_t *version)
{
  uint32_t offset;
  uint32_t best_sequence = 0U;
  int found = 0;

  for(offset = 0U; (offset + IAP_REC_SIZE) <= page_size; offset += IAP_REC_SIZE)
  {
    const uint8_t *record = page + offset;
    const uint32_t *words = (const uint32_t *)record;

    if(IAP_RecordIsValid(record) == 0)
    {
      continue;
    }

    if((found == 0) || (words[1] > best_sequence))
    {
      best_sequence = words[1];
      found = 1;
      if(state != NULL) { *state = words[2]; }
      if(size != NULL) { *size = words[3]; }
      if(crc32 != NULL) { *crc32 = words[4]; }
      if(version != NULL) { *version = words[5]; }
    }
  }

  if((found != 0) && (sequence != NULL))
  {
    *sequence = best_sequence;
  }

  return found;
}

int32_t IAP_RecordFindFreeSlot(const uint8_t *page, uint32_t page_size)
{
  uint32_t offset;
  uint32_t index;

  for(offset = 0U; (offset + IAP_REC_SIZE) <= page_size; offset += IAP_REC_SIZE)
  {
    int blank = 1;
    for(index = 0U; index < IAP_REC_SIZE; index++)
    {
      if(page[offset + index] != 0xFFU)
      {
        blank = 0;
        break;
      }
    }
    if(blank != 0)
    {
      return (int32_t)offset;
    }
  }

  return -1;
}
