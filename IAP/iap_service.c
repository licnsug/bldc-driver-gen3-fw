#include "iap_service.h"

#include <stddef.h>
#include <stdint.h>

#include "at32m412_416.h"
#include "iap_crc32.h"
#include "iap_layout.h"
#include "iap_record.h"
#include "iap_uart.h"

#define IAP_COMMAND_BUFFER_SIZE 32U
#define IAP_COMMAND_TOKEN       "@iap"

static uint8_t s_command_buffer[IAP_COMMAND_BUFFER_SIZE];
static uint16_t s_command_length;

static void prvClearFlashFlags(void)
{
  flash_flag_clear(FLASH_ODF_FLAG | FLASH_PRGMERR_FLAG | FLASH_EPPERR_FLAG);
}

static int prvWriteRecord(uint32_t state, uint32_t size,
                          uint32_t crc32, uint32_t version)
{
  uint8_t record[IAP_REC_SIZE];
  uint32_t sequence = 0U;
  int32_t slot;
  uint32_t index;
  int result = 0;

  IAP_RecordScan((const uint8_t *)IAP_FLAG_BASE, IAP_FLAG_SIZE,
                 &sequence, NULL, NULL, NULL, NULL);
  slot = IAP_RecordFindFreeSlot((const uint8_t *)IAP_FLAG_BASE, IAP_FLAG_SIZE);

  prvClearFlashFlags();
  flash_unlock();

  if(slot < 0)
  {
    if(flash_sector_erase(IAP_FLAG_BASE) != FLASH_OPERATE_DONE)
    {
      result = -1;
    }
    slot = 0;
  }

  if(result == 0)
  {
    IAP_RecordBuild(record, sequence + 1U, state, size, crc32, version);
    for(index = 0U; index < IAP_REC_SIZE; index += 4U)
    {
      uint32_t word = (uint32_t)record[index] |
                      ((uint32_t)record[index + 1U] << 8) |
                      ((uint32_t)record[index + 2U] << 16) |
                      ((uint32_t)record[index + 3U] << 24);
      if(flash_word_program(IAP_FLAG_BASE + (uint32_t)slot + index,
                            word) != FLASH_OPERATE_DONE)
      {
        result = -1;
        break;
      }
    }
  }

  flash_lock();
  prvClearFlashFlags();
  return result;
}

static char prvLower(char value)
{
  if((value >= 'A') && (value <= 'Z'))
  {
    return (char)(value - 'A' + 'a');
  }
  return value;
}

static int prvBufferContainsToken(void)
{
  static const char token[] = IAP_COMMAND_TOKEN;
  uint16_t token_length = (uint16_t)(sizeof(token) - 1U);
  uint16_t offset;

  if(s_command_length < token_length)
  {
    return 0;
  }

  for(offset = 0U; offset <= (s_command_length - token_length); offset++)
  {
    uint16_t index;
    int matches = 1;
    for(index = 0U; index < token_length; index++)
    {
      if(prvLower((char)s_command_buffer[offset + index]) != token[index])
      {
        matches = 0;
        break;
      }
    }
    if(matches)
    {
      return 1;
    }
  }

  return 0;
}

void iap_service_init(void)
{
  s_command_length = 0U;
  IAP_UartInit();
}

void iap_service_request_upgrade(void)
{
  if(prvWriteRecord(IAP_STATE_DL_REQUEST, IAP_APP_MAX_SIZE, 0U, 0U) != 0)
  {
    IAP_UartPuts("[IAP] write upgrade request failed\r\n");
    return;
  }

  IAP_UartPuts("[IAP] rebooting into bootloader\r\n");
  {
    volatile uint32_t delay = 0x00300000UL;
    while(delay > 0U)
    {
      delay--;
    }
  }
  nvic_system_reset();
}

void iap_service_poll(void)
{
  int byte;

  while((byte = IAP_UartReadByte()) >= 0)
  {
    if(s_command_length >= IAP_COMMAND_BUFFER_SIZE)
    {
      uint16_t index;
      for(index = 1U; index < IAP_COMMAND_BUFFER_SIZE; index++)
      {
        s_command_buffer[index - 1U] = s_command_buffer[index];
      }
      s_command_length = IAP_COMMAND_BUFFER_SIZE - 1U;
    }

    s_command_buffer[s_command_length] = (uint8_t)byte;
    s_command_length++;

    if(prvBufferContainsToken())
    {
      s_command_length = 0U;
      iap_service_request_upgrade();
      return;
    }
  }
}
