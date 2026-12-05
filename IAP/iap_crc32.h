/**
  ******************************************************************************
  * @file    iap_crc32.h
  * @brief   CRC-32/ISO-HDLC matching Python zlib.crc32.
  ******************************************************************************
  */
#ifndef IAP_CRC32_H
#define IAP_CRC32_H

#include <stdint.h>

uint32_t IAP_Crc32Update(uint32_t crc, const uint8_t *data, uint32_t length);
uint32_t IAP_Crc32(const uint8_t *data, uint32_t length);
uint32_t IAP_Crc32Flash(uint32_t address, uint32_t length);

#endif
