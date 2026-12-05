/**
  ******************************************************************************
  * @file    iap_layout.h
  * @brief   AT32M412KBT7 serial IAP flash layout shared by Boot and App.
  ******************************************************************************
  */
#ifndef IAP_LAYOUT_H
#define IAP_LAYOUT_H

#include <stdint.h>

#define IAP_FLASH_BASE         0x08000000UL
#define IAP_PAGE_SIZE          0x400UL

/* Boot program is limited to 15 KB. The final 1 KB sector stores records. */
#define IAP_BOOT_CODE_BASE     0x08000000UL
#define IAP_BOOT_CODE_SIZE     0x00003C00UL
#define IAP_FLAG_BASE          0x08003C00UL
#define IAP_FLAG_SIZE          IAP_PAGE_SIZE

/* App uses the remaining 112 KB of main flash. */
#define IAP_APP_BASE           0x08004000UL
#define IAP_APP_MAX_SIZE       0x0001C000UL
#define IAP_APP_END            0x08020000UL

#define IAP_REC_MAGIC          0x49415001UL
#define IAP_REC_SIZE           32U
#define IAP_REC_MAX            ( IAP_FLAG_SIZE / IAP_REC_SIZE )

#define IAP_STATE_DL_REQUEST   0x00000001UL
#define IAP_STATE_APP_VALID    0x00000002UL

#define IAP_BOOT_VERSION       1U

typedef struct
{
  uint32_t ulMagic;
  uint32_t ulSeq;
  uint32_t ulState;
  uint32_t ulSize;
  uint32_t ulCrc32;
  uint32_t ulVersion;
  uint32_t ulReserved;
  uint32_t ulRecCrc;
} IAP_Record_t;

_Static_assert(IAP_APP_BASE + IAP_APP_MAX_SIZE == IAP_APP_END,
               "App flash layout must end at the top of main flash");
_Static_assert(IAP_FLAG_BASE + IAP_FLAG_SIZE == IAP_APP_BASE,
               "Flag sector must be directly before App");
_Static_assert(IAP_BOOT_CODE_BASE + IAP_BOOT_CODE_SIZE == IAP_FLAG_BASE,
               "Boot code and flag sector must not overlap");
_Static_assert(sizeof(IAP_Record_t) == IAP_REC_SIZE,
               "IAP record must be exactly 32 bytes");

#endif
