#include <stddef.h>

#include "boot_flash.h"
#include "at32m412_416.h"
#include "iap_layout.h"

volatile uint32_t g_ulFlashStage;
volatile uint32_t g_ulFlashSts;
volatile uint32_t g_ulFlashCtrl;

static int prvRangeAllowed(uint32_t address, uint32_t length)
{
  if(length == 0U)
  {
    return 0;
  }

  if((address >= IAP_APP_BASE) &&
     ((address + length) <= IAP_APP_END) &&
     ((address + length) >= address))
  {
    return 1;
  }

  if((address >= IAP_FLAG_BASE) &&
     ((address + length) <= (IAP_FLAG_BASE + IAP_FLAG_SIZE)) &&
     ((address + length) >= address))
  {
    return 1;
  }

  return 0;
}

static void prvClearFlashFlags(void)
{
  flash_flag_clear(FLASH_ODF_FLAG | FLASH_PRGMERR_FLAG | FLASH_EPPERR_FLAG);
}

int BOOT_FlashEraseSector(uint32_t address)
{
  flash_status_type status;

  g_ulFlashStage = 1U;
  g_ulFlashSts = 0U;
  g_ulFlashCtrl = 0U;

  if(((address & (IAP_PAGE_SIZE - 1U)) != 0U) ||
     ((address < IAP_APP_BASE) && (address != IAP_FLAG_BASE)) ||
     (address >= IAP_APP_END))
  {
    return BOOT_FLASH_ERR;
  }

  prvClearFlashFlags();
  flash_unlock();
  status = flash_sector_erase(address);
  flash_lock();

  if(status != FLASH_OPERATE_DONE)
  {
    g_ulFlashSts = FLASH->sts;
    g_ulFlashCtrl = FLASH->ctrl;
    prvClearFlashFlags();
    return BOOT_FLASH_ERR;
  }

  prvClearFlashFlags();
  g_ulFlashStage = 0U;
  return BOOT_FLASH_OK;
}

int BOOT_FlashWrite(uint32_t address, const uint8_t *data, uint32_t length)
{
  uint32_t offset = 0U;

  g_ulFlashStage = 2U;
  g_ulFlashSts = 0U;
  g_ulFlashCtrl = 0U;

  if((data == NULL) || ((address & 3U) != 0U) ||
     (prvRangeAllowed(address, length) == 0))
  {
    return BOOT_FLASH_ERR;
  }

  prvClearFlashFlags();
  flash_unlock();

  while(offset < length)
  {
    uint32_t word = 0xFFFFFFFFUL;
    uint32_t index;

    for(index = 0U; index < 4U; index++)
    {
      if((offset + index) < length)
      {
        word &= ~(0xFFUL << (index * 8U));
        word |= ((uint32_t)data[offset + index] << (index * 8U));
      }
    }

    if(flash_word_program(address + offset, word) != FLASH_OPERATE_DONE)
    {
      g_ulFlashSts = FLASH->sts;
      g_ulFlashCtrl = FLASH->ctrl;
      flash_lock();
      prvClearFlashFlags();
      return BOOT_FLASH_ERR;
    }
    offset += 4U;
  }

  flash_lock();
  prvClearFlashFlags();
  g_ulFlashStage = 0U;
  return BOOT_FLASH_OK;
}
