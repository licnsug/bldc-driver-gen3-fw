#ifndef BOOT_FLASH_H
#define BOOT_FLASH_H

#include <stdint.h>

#define BOOT_FLASH_OK   0
#define BOOT_FLASH_ERR  1

extern volatile uint32_t g_ulFlashStage;
extern volatile uint32_t g_ulFlashSts;
extern volatile uint32_t g_ulFlashCtrl;

int BOOT_FlashEraseSector(uint32_t address);
int BOOT_FlashWrite(uint32_t address, const uint8_t *data, uint32_t length);

#endif
