#include "iap_crc32.h"

uint32_t IAP_Crc32Update(uint32_t crc, const uint8_t *data, uint32_t length)
{
  uint32_t value = crc ^ 0xFFFFFFFFUL;
  uint8_t byte;
  uint32_t bit;

  while(length > 0U)
  {
    byte = *data;
    data++;
    length--;
    value ^= (uint32_t)byte;

    for(bit = 0U; bit < 8U; bit++)
    {
      if((value & 1UL) != 0UL)
      {
        value = (value >> 1) ^ 0xEDB88320UL;
      }
      else
      {
        value >>= 1;
      }
    }
  }

  return value ^ 0xFFFFFFFFUL;
}

uint32_t IAP_Crc32(const uint8_t *data, uint32_t length)
{
  return IAP_Crc32Update(0U, data, length);
}

uint32_t IAP_Crc32Flash(uint32_t address, uint32_t length)
{
  return IAP_Crc32Update(0U, (const uint8_t *)(uintptr_t)address, length);
}
