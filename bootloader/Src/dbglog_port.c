/**
 * @file    dbglog_port.c
 * @brief   Bootloader transport of the debug log: polled USART1 TX on PA9, registers only
 *
 * @author  destrocore
 * @date    2026
 */

#include "dbglog.h"

#if defined(DEBUG)

#define DBGLOG_BAUD     230400U     // same as MX_USART1_UART_Init() of the app

/**
  * @brief Configures PA9 (AF7) and USART1 TX at the current PCLK2
  * @retval None
  */
void dbgLogPort_init(void) {

    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN;
    RCC->APB2ENR |= RCC_APB2ENR_USART1EN;
    (void)RCC->APB2ENR;

    GPIOA->MODER = (GPIOA->MODER & ~(0x3UL << 18U)) | (0x2UL << 18U);
    GPIOA->OSPEEDR = (GPIOA->OSPEEDR & ~(0x3UL << 18U)) | (0x2UL << 18U);
    GPIOA->AFR[1] = (GPIOA->AFR[1] & ~(0xFUL << 4U)) | (0x7UL << 4U);

    USART1->CR1 = 0U;
    USART1->CR2 = 0U;
    USART1->CR3 = 0U;
    USART1->BRR = (HAL_RCC_GetPCLK2Freq() + (DBGLOG_BAUD / 2U)) / DBGLOG_BAUD;
    USART1->CR1 = USART_CR1_UE | USART_CR1_TE;
}

/**
  * @brief Sends one character synchronously
  * @param c Character
  * @retval None
  */
void dbgLogPort_putc(int c) {

    while (0U == (USART1->SR & USART_SR_TXE)) {
        // wait for the data register
    }

    USART1->DR = (uint32_t)(uint8_t)c;
}

/**
  * @brief Waits until the last frame has left the wire
  * @retval None
  */
void dbgLogPort_flush(void) {

    while (0U == (USART1->SR & USART_SR_TC)) {
        // wait for the shift register
    }
}

/**
  * @brief Polled output never runs out of room
  * @retval Always UINT32_MAX
  */
uint32_t dbgLogPort_free(void) {

    return UINT32_MAX;
}

#endif /* DEBUG */
