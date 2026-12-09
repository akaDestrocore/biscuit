/**
 * @file    dbglog_port.c
 * @brief   Debug log'unun uygulama düzeyinde taşınma aracı: USART, kesmeli TX ve RX ring bufferları
 *
 * @author  destrocore
 * @date    2026
 */

#include "dbglog.h"

#if defined(DEBUG)

#define LOG_TX_SIZE     2048U
#define LOG_RX_SIZE     64U  
#define LOG_NVIC_PRIO   10U

_Static_assert((0U == (LOG_TX_SIZE & (LOG_TX_SIZE - 1U))), "LOG_TX_SIZE must be a power of two");
_Static_assert((0U == (LOG_RX_SIZE & (LOG_RX_SIZE - 1U))), "LOG_RX_SIZE must be a power of two");

static volatile uint8_t gTxBuff[LOG_TX_SIZE];
static volatile uint32_t gTxHead = 0U;
static volatile uint32_t gTxTail = 0U;
static volatile uint8_t gRxBuff[LOG_RX_SIZE];
static volatile uint32_t gRxHead = 0U;
static volatile uint32_t gRxTail = 0U;

/**
 * @brief RX kesmesini ve NVIC'i etkinleştirir. Saat, GPIO ve baud hızı ayarları 
 *      MX_USART*_UART_Init() fonksiyonundan gelir.
 * @retval None
 */
void dbgPort_init(void) {

    gTxHead = 0U;
    gTxTail = 0U;
    gRxHead = 0U;
    gRxTail = 0U;

    (void)USART1->SR;
    (void)USART1->DR;
    USART1->CR1 |= USART_CR1_RXNEIE;
    NVIC_SetPriority(USART1_IRQn, LOG_NVIC_PRIO);
    NVIC_EnableIRQ(USART1_IRQn);
}

/**
 * @brief Bir karakteri kuyruğa ekler. Ring buffer doluysa karakter atılır
 * @param c Karakter
 * @retval None
 */
void dbgPort_putc(int c) {

    uint32_t head = gTxHead;

    if ((head - gTxTail) < LOG_TX_SIZE) {
        gTxBuff[head & (LOG_TX_SIZE - 1U)] = (uint8_t)c;
        gTxHead = head + 1U;
    }
}

/**
 * @brief Sırada ne varsa onun iletimini başlatır
 * @retval None
 */
void dbgPort_flush(void) {

    USART1->CR1 |= USART_CR1_TXEIE;
}

/**
  * @brief TX ring bufferın içindeki boş alan
  * @retval Bayt cinsinden boş alan
  */
uint32_t dbgPort_free(void) {

    return LOG_TX_SIZE - (gTxHead - gTxTail);
}

/**
 * @brief Bir sonraki alınan bayt
 * @retval Bayt değeri veya hiçbir şey alınmadıysa -1
 */
int32_t dbgPort_read(void) {

    int32_t byte = -1;

    if (gRxHead != gRxTail) {
        byte = (int32_t)gRxBuff[gRxTail & (LOG_RX_SIZE - 1U)];
        gRxTail = gRxTail + 1U;
    }

    return byte;
}

/**
  * @brief USART kesme işleyicesi
  * @retval None
  */
void dbg_irqHandler(void) {

    uint32_t sr = USART1->SR;

    // DR kaydının bir kez okunması, RXNE bayrağını ve hata bayraklarını temizler
    if (0U != (sr & (USART_SR_RXNE | USART_SR_ORE))) {

        uint8_t byte = (uint8_t)(USART1->DR & 0xFFU);
        uint32_t head = gRxHead;

        if ((0U == (sr & (USART_SR_ORE | USART_SR_NE | USART_SR_FE | USART_SR_PE))) && ((head - gRxTail) < LOG_RX_SIZE)) {
            gRxBuff[head & (LOG_RX_SIZE - 1U)] = byte;
            gRxHead = head + 1U;
        }
    }

    if ((0U != (USART1->CR1 & USART_CR1_TXEIE)) && (0U != (sr & USART_SR_TXE))) {

        if (gTxHead != gTxTail) {
            USART1->DR = (uint32_t)gTxBuff[gTxTail & (LOG_TX_SIZE - 1U)];
            gTxTail = gTxTail + 1U;
        } else {
            USART1->CR1 &= ~USART_CR1_TXEIE;
        }
    }
}

#endif /* DEBUG */