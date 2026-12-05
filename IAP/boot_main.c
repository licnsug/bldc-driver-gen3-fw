#include <stddef.h>
#include <stdint.h>

#include "at32m412_416.h"
#include "boot_flash.h"
#include "iap_crc32.h"
#include "iap_layout.h"
#include "iap_proto.h"
#include "iap_record.h"
#include "iap_uart.h"

static IAP_Frame_t s_frame;

static void prvTickInit(void)
{
  SysTick->CTRL = 0U;
  SysTick->LOAD = (system_core_clock / 1000U) - 1U;
  SysTick->VAL = 0U;
  SysTick->CTRL = SysTick_CTRL_CLKSOURCE_Msk | SysTick_CTRL_ENABLE_Msk;
}

static void prvDelayMs(uint32_t milliseconds)
{
  while(milliseconds > 0U)
  {
    while((SysTick->CTRL & SysTick_CTRL_COUNTFLAG_Msk) == 0U)
    {
    }
    milliseconds--;
  }
}

static void prvTickStop(void)
{
  SysTick->CTRL = 0U;
  SysTick->LOAD = 0U;
  SysTick->VAL = 0U;
}

static void prvPutU32(uint8_t *buffer, uint32_t value)
{
  buffer[0] = (uint8_t)(value & 0xFFU);
  buffer[1] = (uint8_t)((value >> 8) & 0xFFU);
  buffer[2] = (uint8_t)((value >> 16) & 0xFFU);
  buffer[3] = (uint8_t)((value >> 24) & 0xFFU);
}

static uint32_t prvGetU32(const uint8_t *buffer)
{
  return (uint32_t)buffer[0] |
         ((uint32_t)buffer[1] << 8) |
         ((uint32_t)buffer[2] << 16) |
         ((uint32_t)buffer[3] << 24);
}

static void prvReply(uint8_t command, uint16_t sequence,
                     const uint8_t *payload, uint16_t length)
{
  static uint8_t output[IAP_MAX_FRAME];
  uint16_t output_length = IAP_ProtoBuild(command, sequence, payload, length, output);

  if(output_length > 0U)
  {
    IAP_UartWrite(output, output_length);
  }
}

static void prvReplyAck(uint16_t sequence, const uint8_t *payload, uint16_t length)
{
  prvReply(IAP_CMD_ACK, sequence, payload, length);
}

static void prvReplyNak(uint16_t sequence, uint8_t error)
{
  prvReply(IAP_CMD_NAK, sequence, &error, 1U);
}

static void prvReplyFlashError(uint16_t sequence)
{
  uint8_t payload[10];

  payload[0] = IAP_ERR_FLASH;
  payload[1] = (uint8_t)g_ulFlashStage;
  prvPutU32(&payload[2], g_ulFlashSts);
  prvPutU32(&payload[6], g_ulFlashCtrl);
  prvReply(IAP_CMD_NAK, sequence, payload, sizeof(payload));
}

static int prvAppLooksValid(void)
{
  uint32_t stack_pointer = *(volatile uint32_t *)IAP_APP_BASE;
  uint32_t reset_handler = *(volatile uint32_t *)(IAP_APP_BASE + 4U);
  uint32_t handler_address = reset_handler & ~1UL;

  if((stack_pointer <= 0x20000000UL) || (stack_pointer > 0x20004000UL) ||
     ((stack_pointer & 3UL) != 0UL))
  {
    return 0;
  }

  if((reset_handler & 1UL) == 0UL)
  {
    return 0;
  }

  return ((handler_address >= IAP_APP_BASE) &&
          (handler_address < IAP_APP_END)) ? 1 : 0;
}

static void prvJumpToApp(void)
{
  uint32_t stack_pointer = *(volatile uint32_t *)IAP_APP_BASE;
  uint32_t reset_handler = *(volatile uint32_t *)(IAP_APP_BASE + 4U);
  uint32_t index;

  __disable_irq();
  prvTickStop();
  usart_enable(USART2, FALSE);

  for(index = 0U; index < 8U; index++)
  {
    NVIC->ICER[index] = 0xFFFFFFFFUL;
    NVIC->ICPR[index] = 0xFFFFFFFFUL;
  }

  nvic_vector_table_set(IAP_APP_BASE, 0U);
  __DSB();
  __ISB();
  __set_MSP(stack_pointer);
  __enable_irq();
  ((void (*)(void))reset_handler)();
}

static int prvWriteRecord(uint32_t state, uint32_t size,
                          uint32_t crc32, uint32_t version)
{
  uint8_t record[IAP_REC_SIZE];
  uint32_t sequence = 0U;

  IAP_RecordScan((const uint8_t *)IAP_FLAG_BASE, IAP_FLAG_SIZE,
                 &sequence, NULL, NULL, NULL, NULL);

  if(BOOT_FlashEraseSector(IAP_FLAG_BASE) != BOOT_FLASH_OK)
  {
    return BOOT_FLASH_ERR;
  }

  IAP_RecordBuild(record, sequence + 1U, state, size, crc32, version);
  return BOOT_FlashWrite(IAP_FLAG_BASE, record, sizeof(record));
}

static void prvDownloader(void)
{
  uint32_t erased_pages[4] = {0U, 0U, 0U, 0U};
  uint32_t maximum_end = 0U;

  IAP_ProtoInit();
  IAP_UartRxFlush();
  IAP_UartPuts("\r\n[IAP] download mode, waiting for host\r\n");

  for(;;)
  {
    int byte = IAP_UartReadByte();

    if(byte < 0)
    {
      continue;
    }

    if(IAP_ProtoPush((uint8_t)byte, &s_frame) != 1)
    {
      continue;
    }

    switch(s_frame.ucCmd)
    {
      case IAP_CMD_ENTER:
      {
        uint8_t payload[16];
        prvPutU32(&payload[0], IAP_APP_BASE);
        prvPutU32(&payload[4], IAP_APP_MAX_SIZE);
        prvPutU32(&payload[8], IAP_PAGE_SIZE);
        prvPutU32(&payload[12], IAP_BOOT_VERSION);
        prvReplyAck(s_frame.usSeq, payload, sizeof(payload));
        break;
      }

      case IAP_CMD_ERASE:
      {
        uint32_t size;
        uint32_t page;
        int ok = 1;

        if(s_frame.usLen < 4U)
        {
          prvReplyNak(s_frame.usSeq, IAP_ERR_RANGE);
          break;
        }

        size = prvGetU32(s_frame.aucPayload);
        if((size == 0U) || (size > IAP_APP_MAX_SIZE))
        {
          prvReplyNak(s_frame.usSeq, IAP_ERR_RANGE);
          break;
        }

        for(page = 0U; page < ((size + IAP_PAGE_SIZE - 1U) / IAP_PAGE_SIZE); page++)
        {
          if(BOOT_FlashEraseSector(IAP_APP_BASE + page * IAP_PAGE_SIZE) != BOOT_FLASH_OK)
          {
            ok = 0;
            break;
          }
          erased_pages[page >> 5U] |= (1UL << (page & 31U));
        }

        if(ok == 0)
        {
          prvReplyFlashError(s_frame.usSeq);
        }
        else
        {
          maximum_end = 0U;
          prvReplyAck(s_frame.usSeq, NULL, 0U);
        }
        break;
      }

      case IAP_CMD_DATA:
      {
        uint32_t offset;
        uint32_t data_length;
        uint32_t first_page;
        uint32_t last_page;
        uint32_t page;
        int erase_ok = 1;

        if(s_frame.usLen < 5U)
        {
          prvReplyNak(s_frame.usSeq, IAP_ERR_RANGE);
          break;
        }

        offset = prvGetU32(s_frame.aucPayload);
        data_length = (uint32_t)s_frame.usLen - 4U;
        if((offset >= IAP_APP_MAX_SIZE) ||
           ((offset + data_length) > IAP_APP_MAX_SIZE) ||
           ((offset & 7UL) != 0UL))
        {
          prvReplyNak(s_frame.usSeq, IAP_ERR_RANGE);
          break;
        }

        first_page = offset / IAP_PAGE_SIZE;
        last_page = (offset + data_length - 1U) / IAP_PAGE_SIZE;
        for(page = first_page; page <= last_page; page++)
        {
          if((erased_pages[page >> 5U] & (1UL << (page & 31U))) == 0U)
          {
            if(BOOT_FlashEraseSector(IAP_APP_BASE + page * IAP_PAGE_SIZE) != BOOT_FLASH_OK)
            {
              erase_ok = 0;
              break;
            }
            erased_pages[page >> 5U] |= (1UL << (page & 31U));
          }
          if(page == last_page)
          {
            break;
          }
        }

        if(erase_ok == 0)
        {
          prvReplyFlashError(s_frame.usSeq);
          break;
        }

        if(BOOT_FlashWrite(IAP_APP_BASE + offset, &s_frame.aucPayload[4],
                           data_length) != BOOT_FLASH_OK)
        {
          prvReplyFlashError(s_frame.usSeq);
          break;
        }

        if((offset + data_length) > maximum_end)
        {
          maximum_end = offset + data_length;
        }

        {
          uint8_t payload[4];
          prvPutU32(payload, maximum_end);
          prvReplyAck(s_frame.usSeq, payload, sizeof(payload));
        }
        break;
      }

      case IAP_CMD_VERIFY:
      {
        uint32_t size;
        uint32_t expected_crc;
        uint32_t actual_crc;
        uint8_t payload[4];

        if(s_frame.usLen < 8U)
        {
          prvReplyNak(s_frame.usSeq, IAP_ERR_RANGE);
          break;
        }

        size = prvGetU32(s_frame.aucPayload);
        expected_crc = prvGetU32(&s_frame.aucPayload[4]);
        if((size == 0U) || (size > IAP_APP_MAX_SIZE))
        {
          prvReplyNak(s_frame.usSeq, IAP_ERR_RANGE);
          break;
        }

        actual_crc = IAP_Crc32Flash(IAP_APP_BASE, size);
        prvPutU32(payload, actual_crc);
        if(actual_crc == expected_crc)
        {
          prvReplyAck(s_frame.usSeq, payload, sizeof(payload));
        }
        else
        {
          prvReplyNak(s_frame.usSeq, IAP_ERR_VERIFY);
        }
        break;
      }

      case IAP_CMD_GO:
      {
        uint32_t size;
        uint32_t expected_crc;
        uint32_t version;
        uint32_t actual_crc;

        if(s_frame.usLen < 12U)
        {
          prvReplyNak(s_frame.usSeq, IAP_ERR_RANGE);
          break;
        }

        size = prvGetU32(&s_frame.aucPayload[0]);
        expected_crc = prvGetU32(&s_frame.aucPayload[4]);
        version = prvGetU32(&s_frame.aucPayload[8]);
        if((size == 0U) || (size > IAP_APP_MAX_SIZE))
        {
          prvReplyNak(s_frame.usSeq, IAP_ERR_RANGE);
          break;
        }

        actual_crc = IAP_Crc32Flash(IAP_APP_BASE, size);
        if(actual_crc != expected_crc)
        {
          prvReplyNak(s_frame.usSeq, IAP_ERR_VERIFY);
          break;
        }

        if(prvWriteRecord(IAP_STATE_APP_VALID, size, actual_crc, version) != BOOT_FLASH_OK)
        {
          prvReplyFlashError(s_frame.usSeq);
          break;
        }

        prvReplyAck(s_frame.usSeq, NULL, 0U);
        IAP_UartPuts("[IAP] flashing done, rebooting\r\n");
        prvDelayMs(200U);
        nvic_system_reset();
        break;
      }

      case IAP_CMD_CANCEL:
        if(BOOT_FlashEraseSector(IAP_FLAG_BASE) != BOOT_FLASH_OK)
        {
          prvReplyFlashError(s_frame.usSeq);
          break;
        }
        prvReplyAck(s_frame.usSeq, NULL, 0U);
        IAP_UartPuts("[IAP] cancelled, rebooting\r\n");
        prvDelayMs(100U);
        nvic_system_reset();
        break;

      default:
        prvReplyNak(s_frame.usSeq, IAP_ERR_CMD);
        break;
    }
  }
}

static int prvListenForEnter(uint32_t milliseconds)
{
  uint32_t elapsed;

  IAP_ProtoInit();
  for(elapsed = 0U; elapsed < milliseconds; elapsed++)
  {
    int byte;
    while((byte = IAP_UartReadByte()) >= 0)
    {
      if((IAP_ProtoPush((uint8_t)byte, &s_frame) == 1) &&
         (s_frame.ucCmd == IAP_CMD_ENTER))
      {
        return 1;
      }
    }
    prvDelayMs(1U);
  }

  return 0;
}

int main(void)
{
  uint32_t state = 0U;
  uint32_t size = 0U;
  uint32_t crc32 = 0U;
  int has_record;

  prvTickInit();
  IAP_UartInit();
  IAP_UartPuts("\r\n[IAP] boot v1\r\n");

  has_record = IAP_RecordScan((const uint8_t *)IAP_FLAG_BASE, IAP_FLAG_SIZE,
                              NULL, &state, &size, &crc32, NULL);

  if(has_record && (state == IAP_STATE_DL_REQUEST))
  {
    IAP_UartPuts("[IAP] app requested upgrade\r\n");
    prvDownloader();
  }

  if(prvListenForEnter(500U) != 0)
  {
    IAP_UartPuts("[IAP] host requested download\r\n");
    (void)prvWriteRecord(IAP_STATE_DL_REQUEST, IAP_APP_MAX_SIZE, 0U, 0U);
    prvDownloader();
  }

  if(has_record && (state == IAP_STATE_APP_VALID))
  {
    if((size == 0U) || (size > IAP_APP_MAX_SIZE) ||
       (IAP_Crc32Flash(IAP_APP_BASE, size) != crc32))
    {
      IAP_UartPuts("[IAP] app crc bad\r\n");
      prvDownloader();
    }
  }

  if(prvAppLooksValid() == 0)
  {
    IAP_UartPuts("[IAP] no valid app\r\n");
    prvDownloader();
  }

  IAP_UartPuts("[IAP] jump to app\r\n");
  prvDelayMs(20U);
  prvJumpToApp();

  for(;;)
  {
  }
}
