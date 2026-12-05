#include <stddef.h>

#include "iap_uart.h"
#include "at32m412_416.h"

#define IAP_UART_RX_BUFFER_SIZE 512U

static volatile uint8_t s_rx_buffer[IAP_UART_RX_BUFFER_SIZE];
static volatile uint16_t s_rx_head;
static volatile uint16_t s_rx_tail;

void IAP_UartInit(void)
{
  gpio_init_type gpio_init_struct;

  crm_periph_clock_enable(CRM_GPIOA_PERIPH_CLOCK, TRUE);
  crm_periph_clock_enable(CRM_USART2_PERIPH_CLOCK, TRUE);

  gpio_default_para_init(&gpio_init_struct);
  gpio_init_struct.gpio_pins = GPIO_PINS_2 | GPIO_PINS_3;
  gpio_init_struct.gpio_mode = GPIO_MODE_MUX;
  gpio_init_struct.gpio_out_type = GPIO_OUTPUT_PUSH_PULL;
  gpio_init_struct.gpio_pull = GPIO_PULL_UP;
  gpio_init_struct.gpio_drive_strength = GPIO_DRIVE_STRENGTH_STRONGER;
  gpio_init(GPIOA, &gpio_init_struct);

  gpio_pin_mux_config(GPIOA, GPIO_PINS_SOURCE2, GPIO_MUX_7);
  gpio_pin_mux_config(GPIOA, GPIO_PINS_SOURCE3, GPIO_MUX_7);

  s_rx_head = 0U;
  s_rx_tail = 0U;

  usart_reset(USART2);
  usart_init(USART2, 115200U, USART_DATA_8BITS, USART_STOP_1_BIT);
  usart_parity_selection_config(USART2, USART_PARITY_NONE);
  usart_receiver_enable(USART2, TRUE);
  usart_transmitter_enable(USART2, TRUE);
  usart_interrupt_enable(USART2, USART_RDBF_INT, TRUE);
  nvic_priority_group_config(NVIC_PRIORITY_GROUP_4);
  nvic_irq_enable(USART2_IRQn, 6U, 0U);
  usart_enable(USART2, TRUE);
}

void USART2_IRQHandler(void)
{
  if(usart_flag_get(USART2, USART_RDBF_FLAG) == SET)
  {
    uint8_t byte = (uint8_t)usart_data_receive(USART2);
    uint16_t next = (uint16_t)((s_rx_head + 1U) % IAP_UART_RX_BUFFER_SIZE);

    if(next != s_rx_tail)
    {
      s_rx_buffer[s_rx_head] = byte;
      s_rx_head = next;
    }
  }

  if(usart_flag_get(USART2, USART_ROERR_FLAG) == SET)
  {
    usart_flag_clear(USART2, USART_ROERR_FLAG);
  }
}

void IAP_UartWriteByte(uint8_t byte)
{
  uint32_t timeout = 0x00100000UL;

  while((usart_flag_get(USART2, USART_TDBE_FLAG) == RESET) && (timeout > 0U))
  {
    timeout--;
  }
  if(timeout > 0U)
  {
    usart_data_transmit(USART2, byte);
  }
}

void IAP_UartWrite(const uint8_t *data, uint32_t length)
{
  uint32_t index;
  uint32_t timeout = 0x00100000UL;

  if(data == NULL)
  {
    return;
  }

  for(index = 0U; index < length; index++)
  {
    IAP_UartWriteByte(data[index]);
  }

  while((usart_flag_get(USART2, USART_TDC_FLAG) == RESET) && (timeout > 0U))
  {
    timeout--;
  }
}

void IAP_UartPuts(const char *text)
{
  if(text == NULL)
  {
    return;
  }
  while(*text != '\0')
  {
    IAP_UartWriteByte((uint8_t)*text);
    text++;
  }
  IAP_UartWrite((const uint8_t *)"", 0U);
}

uint32_t IAP_UartRxCount(void)
{
  return (uint32_t)((s_rx_head + IAP_UART_RX_BUFFER_SIZE - s_rx_tail) %
                    IAP_UART_RX_BUFFER_SIZE);
}

int IAP_UartReadByte(void)
{
  int result;

  if(s_rx_head == s_rx_tail)
  {
    return -1;
  }

  result = (int)s_rx_buffer[s_rx_tail];
  s_rx_tail = (uint16_t)((s_rx_tail + 1U) % IAP_UART_RX_BUFFER_SIZE);
  return result;
}

void IAP_UartRxFlush(void)
{
  s_rx_tail = s_rx_head;
}
