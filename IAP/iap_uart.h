#ifndef IAP_UART_H
#define IAP_UART_H

#include <stdint.h>

void IAP_UartInit(void);
void IAP_UartWriteByte(uint8_t byte);
void IAP_UartWrite(const uint8_t *data, uint32_t length);
void IAP_UartPuts(const char *text);
uint32_t IAP_UartRxCount(void);
int IAP_UartReadByte(void);
void IAP_UartRxFlush(void);

#endif
