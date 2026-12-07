/**
 * @file    dbglog_port.c
 * @brief   Application transport of the debug log: USART1, interrupt driven TX and RX rings
 *
 * @author  destrocore
 * @date    2026
 */

#include "dbglog.h"

#if defined(DEBUG)

#define DBGLOG_TX_SIZE      2048U   // power of two
#define DBGLOG_RX_SIZE      64U     // power of two
#define DBGLOG_NVIC_PRIO    10U     // below Nextion (8) and the RF timers

_Static_assert((0U == (DBGLOG_TX_SIZE & (DBGLOG_TX_SIZE - 1U))), "DBGLOG_TX_SIZE must be a power of two");
_Static_assert((0U == (DBGLOG_RX_SIZE & (DBGLOG_RX_SIZE - 1U))), "DBGLOG_RX_SIZE must be a power of two");

static volatile uint8_t gTxBuff[DBGLOG_TX_SIZE];
static volatile uint32_t gTxHead = 0U;      // main context only
static volatile uint32_t gTxTail = 0U;      // ISR only
static volatile uint8_t gRxBuff[DBGLOG_RX_SIZE];
static volatile uint32_t gRxHead = 0U;      // ISR only
static volatile uint32_t gRxTail = 0U;      // main context only

/**
  * @brief Enables RX interrupt and NVIC. Clock, GPIO and baud rate come from MX_USART1_UART_Init()
  * @retval None
  */
void dbgLogPort_init(void) {

    gTxHead = 0U;
    gTxTail = 0U;
    gRxHead = 0U;
    gRxTail = 0U;

    (void)USART1->SR;
    (void)USART1->DR;
    USART1->CR1 |= USART_CR1_RXNEIE;
    NVIC_SetPriority(USART1_IRQn, DBGLOG_NVIC_PRIO);
    NVIC_EnableIRQ(USART1_IRQn);
}

/**
  * @brief Queues one character; dropped if the ring is full
  * @param c Character
  * @retval None
  */
void dbgLogPort_putc(int c) {

    uint32_t head = gTxHead;

    if ((head - gTxTail) < DBGLOG_TX_SIZE) {
        gTxBuff[head & (DBGLOG_TX_SIZE - 1U)] = (uint8_t)c;
        gTxHead = head + 1U;
    }
}

/**
  * @brief Starts transmission of whatever is queued
  * @retval None
  */
void dbgLogPort_flush(void) {

    USART1->CR1 |= USART_CR1_TXEIE;
}

/**
  * @brief Free space in the TX ring
  * @retval Free bytes
  */
uint32_t dbgLogPort_free(void) {

    return DBGLOG_TX_SIZE - (gTxHead - gTxTail);
}

/**
  * @brief Next received byte (shell input)
  * @retval Byte value or -1 if nothing was received
  */
int32_t dbgLogPort_read(void) {

    int32_t byte = -1;

    if (gRxHead != gRxTail) {
        byte = (int32_t)gRxBuff[gRxTail & (DBGLOG_RX_SIZE - 1U)];
        gRxTail = gRxTail + 1U;
    }

    return byte;
}

/**
  * @brief USART1 interrupt handler
  * @retval None
  */
void dbgLogPort_irqHandler(void) {

    uint32_t sr = USART1->SR;

    // One DR read clears RXNE and the error flags; a byte received with an error is discarded
    if (0U != (sr & (USART_SR_RXNE | USART_SR_ORE))) {

        uint8_t byte = (uint8_t)(USART1->DR & 0xFFU);
        uint32_t head = gRxHead;

        if ((0U == (sr & (USART_SR_ORE | USART_SR_NE | USART_SR_FE | USART_SR_PE))) && ((head - gRxTail) < DBGLOG_RX_SIZE)) {
            gRxBuff[head & (DBGLOG_RX_SIZE - 1U)] = byte;
            gRxHead = head + 1U;
        }
    }

    if ((0U != (USART1->CR1 & USART_CR1_TXEIE)) && (0U != (sr & USART_SR_TXE))) {

        if (gTxHead != gTxTail) {
            USART1->DR = (uint32_t)gTxBuff[gTxTail & (DBGLOG_TX_SIZE - 1U)];
            gTxTail = gTxTail + 1U;
        } else {
            USART1->CR1 &= ~USART_CR1_TXEIE;
        }
    }
}

#endif /* DEBUG */
