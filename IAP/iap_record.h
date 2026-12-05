#ifndef IAP_RECORD_H
#define IAP_RECORD_H

#include <stdint.h>
#include "iap_layout.h"

void IAP_RecordBuild(uint8_t *buffer, uint32_t sequence, uint32_t state,
                     uint32_t size, uint32_t crc32, uint32_t version);
int IAP_RecordIsValid(const uint8_t *buffer);
int IAP_RecordScan(const uint8_t *page, uint32_t page_size,
                   uint32_t *sequence, uint32_t *state,
                   uint32_t *size, uint32_t *crc32, uint32_t *version);
int32_t IAP_RecordFindFreeSlot(const uint8_t *page, uint32_t page_size);

#endif
