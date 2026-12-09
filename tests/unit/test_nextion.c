/**
 * @file   test_nextion.c
 * @brief  common/src/nextion.c için host tarafında çalışan birim testleri.
 *
 * @details RX baytları SR/DR üzerinden yazılıp `nextion_irqHandler()` çağrılarak 
 *          beslenir. TX baytları aynı şekilde TXE bayrağı setlenip 
 *          `nextion_irqHandler()` çağrılarak DR'den okunarak yakalanır.
 *          Durum makinesi testlerinde HAL_GetTick() için CMock Expect'leri kullanılır.
 *          Bloklayan fonksiyonlar (nextion_sendCmdBlocking, nextion_getVarBlocking, nextion_init) için ekranın
 *          cevabı `cbHalGetTick()` içinde simüle edilir.
 */

#include "unity.h"

#include <string.h>
#include <stdint.h>

#include "nextion.c"
#include "memory_setup.h"
#include "mock_stm32f4xx_hal.h"

/* =========================================================================
 * Özel tipler ve sabitler
 * ========================================================================= */

static const Nextion_Config_t gTestCfg = {
    .pUsart = USART3,
    .pGpio_port = GPIOB,
    .rx_pin_num = 11U,
    .tx_pin_num = 10U,
    .gpio_af = 7U,
    .gpio_ahb1_bits = RCC_AHB1ENR_GPIOBEN,
    .apbx_bit = RCC_APB1ENR_USART3EN,
    .is_apb2 = 0U,
    .apb_freq_hz = 42000000U,
    .baud_rate = 115200U,
    .irqn = USART3_IRQn,
    .nvic_priority = 8U,
    .ack_timeout_ms = NEXTION_TIMEOUT_MS
};

// Ekrandan gelen frame'ler
static const uint8_t ACK_OK[] = {0x01U, 0xFFU, 0xFFU, 0xFFU};
static const uint8_t ACK_INVALID_NAME[] = {0x1AU, 0xFFU, 0xFFU, 0xFFU};
static const uint8_t NUMERIC_DATA[] = { 0x71U, 0x78U, 0x56U, 0x34U, 0x12U, 0xFFU, 0xFFU, 0xFFU };
static const uint8_t STRING_DATA[] = { 0x70U, 'a', 'b', 'c', 0xFFU, 0xFFU, 0xFFU };
static const uint8_t TOUCH_EVENT[] = { 0x65U, 0x01U, 0x05U, 0x01U, 0xFFU, 0xFFU, 0xFFU };
static const uint8_t CURR_PAGE_NUM[] = { 0x66U, 0x02U, 0xFFU, 0xFFU, 0xFFU };
static const uint8_t NEXTION_EVENT[] = { 0x88U, 0xFFU, 0xFFU, 0xFFU };
static const uint8_t UNKNOWN_FRAME[] = { 0x99U, 0x01U, 0xFFU, 0xFFU, 0xFFU };

// Ekrana giden beklenen baytlar
static const char gTxGetVal[] = "get n0.val\xFF\xFF\xFF";

static uint32_t gFakeTickMs = 0U;
static uint32_t gFakeTickStepMs = 0U;
static const uint8_t *pRespBytes = NULL;
static uint32_t gRespLen = 0U;

/* =========================================================================
 * Yardımcı fonksiyonlar
 * ========================================================================= */

/**
 * @brief Ekranın vereceği cevabı hazırlar
 * @param pBytes Cevap baytları
 * @param len Bayt sayısı
 * @retval None
 */
static void buildResp(const uint8_t *pBytes, uint32_t len) {

    pRespBytes = pBytes;
    gRespLen = len;
}

/* =========================================================================
 * HAL callback'leri
 * ========================================================================= */

/**
 * @brief HAL_GetTick() için CMock callback'i
 * @param numCalls CMock'un sağladığı çağrı sayacı (kullanılmıyor)
 * @retval Ayarlanmış sahte zaman değeri
 */
static uint32_t cbHalGetTick(int numCalls) {

    uint32_t now = gFakeTickMs;
    (void)numCalls;

    if (true == gTxBusy) {

        gTxBuff.tail = gTxBuff.head;
        gTxBusy = false;

        for (uint32_t i = 0U; i < gRespLen; i++) {
            rxBuff_push(pRespBytes[i]);
        }
    }

    gFakeTickMs += gFakeTickStepMs;
    return now;
}

/**
 * @brief İlk iletimde hata, sonraki iletimlerde başarılı ACK üretir
 * @param numCalls CMock çağrı sayacı (kullanılmıyor)
 * @retval Ayarlanmış sahte zaman değeri
 */
static uint32_t cbHalGetTickErrorThenOk(int numCalls) {

    // gLastRespCode başlangıçta 0, hatadan sonra ACK_INVALID_NAME olur
    if (NEXTION_RESP_INVALID_VAR == gLastRespCode) {

        buildResp(ACK_OK, sizeof(ACK_OK));

    } else {

        buildResp(ACK_INVALID_NAME, sizeof(ACK_INVALID_NAME));
    }

    return cbHalGetTick(numCalls);
}

/**
 * @brief cbHalGetTick() gibi çalışır ama cevap frame'ini tüketilmiş gibi siler
 * @param numCalls CMock çağrı sayacı (kullanılmıyor)
 * @retval Ayarlanmış sahte zaman değeri
 */
static uint32_t cbHalGetTickDropResp(int numCalls) {

    uint32_t now = cbHalGetTick(numCalls);

    gRespFramePending = false;
    return now;
}

/**
 * @brief Baytları RX ring bufferına yazar ve parser'a aktarır
 * @param pData Baytlar
 * @param len Bayt sayısı
 * @retval None
 */
static void injectRx(const uint8_t *pData, uint32_t len) {

    for (uint32_t i = 0U; i < len; i++) {
        rxBuff_push(pData[i]);
    }

    nextion_parseRx();
}

/* =========================================================================
 * setUp / tearDown
 * ========================================================================= */

void setUp(void) {

    virtual_mem_set_all();

    // nextion.c durumu
    gConfig.pUsart = USART3;
    gConfig.pGpio_port = GPIOB;
    gConfig.rx_pin_num = 11U;
    gConfig.tx_pin_num = 10U;
    gConfig.gpio_af = 7U;
    gConfig.gpio_ahb1_bits = RCC_AHB1ENR_GPIOBEN;
    gConfig.apbx_bit = RCC_APB1ENR_USART3EN;
    gConfig.is_apb2 = 0U;
    gConfig.apb_freq_hz = 42000000U;
    gConfig.baud_rate = 115200U;
    gConfig.irqn = USART3_IRQn;
    gConfig.nvic_priority = 8U;
    gConfig.ack_timeout_ms = NEXTION_TIMEOUT_MS;

    (void)memset(&gTxBuff, 0x00U, sizeof(gTxBuff));
    (void)memset(&gRxBuff, 0x00U, sizeof(gRxBuff));
    (void)memset(&gCmdQueue, 0x00U, sizeof(gCmdQueue));
    (void)memset(&gFrameQueue, 0x00U, sizeof(gFrameQueue));
    (void)memset(&gRespFrame, 0x00U, sizeof(gRespFrame));

    gState = NEXTION_STATE_IDLE;
    gTxBusy = false;
    gAckReceived = false;
    gRespFramePending = false;
    gLastRespCode = NEXTION_RESP_SUCCESS;
    gLastCommandStatus = NEXTION_STATUS_OK;
    gAckStartTick = 0U;
    nextion_resetRxParser();

    // Sahte ortam durumu
    gFakeTickMs = 0U;
    gFakeTickStepMs = 0U;
    pRespBytes = NULL;
    gRespLen = 0U;
}

void tearDown(void) {

    gFakeTickStepMs = 0U;
    gRespLen = 0U;
}

/* =========================================================================
 * nextion_hwInit() testleri
 * ========================================================================= */

/**
 * @brief APB1 USART'ın GPIO, saat, baud ve USART kontrol registerları doğru ayarlanmalı
 */
void test_nextion_hwInit_apb1Usart_configuresPeripherals(void) {

    nextion_hwInit();

    TEST_ASSERT_BITS_HIGH(RCC_AHB1ENR_GPIOBEN, RCC->AHB1ENR);
    TEST_ASSERT_BITS_HIGH(RCC_APB1ENR_USART3EN, RCC->APB1ENR);

    TEST_ASSERT_EQUAL_HEX32((2UL << (2 * gConfig.tx_pin_num)) | (2UL << (2 * gConfig.rx_pin_num)), gConfig.pGpio_port->MODER);
    TEST_ASSERT_EQUAL_HEX32((2UL << (2 * gConfig.tx_pin_num)) | (2UL << (2 * gConfig.rx_pin_num)), gConfig.pGpio_port->OSPEEDR);
    
    uint32_t txShift = (gConfig.tx_pin_num % 8U) * 4U;
    uint32_t rxAfr = (gConfig.rx_pin_num >= 8U) ? 1U : 0U;
    uint32_t rxShift = (gConfig.rx_pin_num % 8U) * 4U;
    TEST_ASSERT_EQUAL_HEX32((7UL << txShift) | (7UL << rxShift) , gConfig.pGpio_port->AFR[rxAfr]);
    

    TEST_ASSERT_EQUAL_HEX32(gConfig.apb_freq_hz / gConfig.baud_rate, gConfig.pUsart->BRR);
    TEST_ASSERT_EQUAL_HEX32((USART_CR1_UE | USART_CR1_TE | USART_CR1_RE | USART_CR1_RXNEIE), gConfig.pUsart->CR1);
    TEST_ASSERT_EQUAL_HEX32(0U, gConfig.pUsart->CR2);
    TEST_ASSERT_EQUAL_HEX32(0U, gConfig.pUsart->CR3);

}

/**
 * @brief APB2 USART'ın APB2 saati açılmalı, pin numarası 8'in altındaysa AFR[0] kullanılmalı
 */
void test_nextion_hwInit_apb2Usart_enablesApb2ClockAndLowAfrPins(void) {
// -- Test için hazırlık adımları ------------------------------
    gConfig.pUsart = USART1;
    gConfig.tx_pin_num = 6U;
    gConfig.rx_pin_num = 7U;
    gConfig.is_apb2 = 1U;
    gConfig.apbx_bit = RCC_APB2ENR_USART1EN;
// -------------------------------------------------------------

    nextion_hwInit();

    TEST_ASSERT_BITS_HIGH(RCC_APB2ENR_USART1EN, RCC->APB2ENR);
    TEST_ASSERT_EQUAL_HEX32(0U, RCC->APB1ENR);
    TEST_ASSERT_EQUAL_HEX32((7UL << 24U) | (7UL << 28U), GPIOB->AFR[0]);
    TEST_ASSERT_EQUAL_HEX32(0U, GPIOB->AFR[1]);
}

/* =========================================================================
 * nextion_init() testleri
 * ========================================================================= */

/**
 * @brief NULL yapılandırma reddedilmeli
 */
void test_nextion_init_nullConfig_returnsInvalidParam(void) {

    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_INVALID_PARAM, nextion_init(NULL));
}

/**
 * @brief Eski kuyruk temizlenmeli, bkcmd=3 gönderilmeli, ACK alınınca sürücü NEXTION_STATE_IDLE olmalı
 */
void test_nextion_init_validConfig_sendsBkcmdAndReturnsOk(void) {
// -- Test için hazırlık adımları ------------------------------
    HAL_GetTick_StubWithCallback(cbHalGetTick);
    buildResp(ACK_OK, sizeof(ACK_OK));
    (void)nextion_sendCmd("eski_komut");
// -------------------------------------------------------------

    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_OK, nextion_init(&gTestCfg));

    TEST_ASSERT_EQUAL_MEMORY("bkcmd=3\xFF\xFF\xFF", gTxBuff.data, sizeof("bkcmd=3\xFF\xFF\xFF") - 1U);
    TEST_ASSERT_EQUAL_UINT8(NEXTION_RESP_SUCCESS, nextion_getLastResponse());
    TEST_ASSERT_EQUAL_UINT32(gTestCfg.baud_rate, gConfig.baud_rate);
    TEST_ASSERT_FALSE(nextion_isBusy());
}

/**
 * @brief İlk bkcmd=3 hata ACK'ı alırsa başarılı olana kadar tekrar gönderilmeli
 */
void test_nextion_init_firstAckError_retriesUntilOk(void) {
// -- Test için hazırlık adımları ------------------------------
    HAL_GetTick_StubWithCallback(cbHalGetTickErrorThenOk);
// -------------------------------------------------------------

    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_OK, nextion_init(&gTestCfg));

    TEST_ASSERT_EQUAL_UINT8(NEXTION_RESP_SUCCESS, nextion_getLastResponse());
}

/* =========================================================================
 * nextion_sendCmd() testleri
 * ========================================================================= */

/**
 * @brief NULL komut reddedilmeli
 */
void test_nextion_sendCmd_nullCmd_returnsInvalidParam(void) {

    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_INVALID_PARAM, nextion_sendCmd(NULL));
}

/**
 * @brief Geçerli komut kuyruğa eklenmeli
 */
void test_nextion_sendCmd_validCmd_isQueued(void) {

    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_OK, nextion_sendCmd("page 1"));

    TEST_ASSERT_EQUAL_STRING("page 1", cmdQueue_peek());
}

/**
 * @brief NEXTION_CMD_MAX_LEN'i aşan komut kuyruğa eklenmemeli
 */
void test_nextion_sendCmd_tooLongCmd_returnsQueueFull(void) {
// -- Test için hazırlık adımları ------------------------------
    char longCmd[NEXTION_CMD_MAX_LEN + 2U];
    (void)memset(longCmd, '!', sizeof(longCmd));
    longCmd[NEXTION_CMD_MAX_LEN + 1U] = '\0';
// -------------------------------------------------------------

    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_QUEUE_FULL, nextion_sendCmd(longCmd));
    TEST_ASSERT_TRUE(cmdQueue_isEmpty());
}

/**
 * @brief Tam NEXTION_CMD_MAX_LEN uzunluğundaki komut kabul edilmeli
 */
void test_nextion_sendCmd_maxLenCmd_isQueued(void) {
// -- Test için hazırlık adımları ------------------------------
    char maxCmd[NEXTION_CMD_MAX_LEN + 1U];
    (void)memset(maxCmd, '$', sizeof(maxCmd));
    maxCmd[NEXTION_CMD_MAX_LEN] = '\0';
// -------------------------------------------------------------

    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_OK, nextion_sendCmd(maxCmd));
    TEST_ASSERT_EQUAL_STRING(maxCmd, cmdQueue_peek());
}

/**
 * @brief Kuyruk dolunca (derinlik - 1 komut) yeni komut reddedilmeli
 */
void test_nextion_sendCmd_queueFull_returnsQueueFull(void) {

    for (uint32_t i = 0U; i < (NEXTION_CMD_QUEUE_DEPTH - 1U); i++) {

        TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_OK, nextion_sendCmd("page 1"));
    }

    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_QUEUE_FULL, nextion_sendCmd("page 1"));
}

/* =========================================================================
 * nextion_sendNum() / nextion_buildNumCmd() testleri
 * ========================================================================= */

/**
 * @brief Pozitif sayı önekin sonuna eklenmeli ve kuyruğa alınmalı
 */
void test_nextion_sendNum_positive_queuesPrefixAndDigits(void) {
// -- Test için hazırlık adımları ------------------------------
    char buf[16];
// -------------------------------------------------------------

    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_OK, nextion_sendNum(buf, sizeof(buf), "n0.val=", 42U));

    TEST_ASSERT_EQUAL_STRING("n0.val=42", cmdQueue_peek());
}

/**
 * @brief Sıfır tek '0' rakamı olarak yazılmalı
 */
void test_nextion_sendNum_zero_writesSingleDigit(void) {
// -- Test için hazırlık adımları ------------------------------
    char buf[16];
// -------------------------------------------------------------

    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_OK, nextion_sendNum(buf, sizeof(buf), "n0.val=", 0));

    TEST_ASSERT_EQUAL_STRING("n0.val=0", cmdQueue_peek());
}

/**
 * @brief Negatif sayıda '-' işareti rakamların önüne yazılmalı
 */
void test_nextion_sendNum_negative_writesMinusSign(void) {
// -- Test için hazırlık adımları ------------------------------
    char buf[16];
// -------------------------------------------------------------

    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_OK, nextion_sendNum(buf, sizeof(buf), "n0.val=", -15));

    TEST_ASSERT_EQUAL_STRING("n0.val=-15", cmdQueue_peek());
}

/**
 * @brief int16_t sınırları doğru yazılmalı
 */
void test_nextion_sendNum_int16Limits_writeCorrectly(void) {
// -- Test için hazırlık adımları ------------------------------
    char buf[16];
// -------------------------------------------------------------

    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_OK, nextion_sendNum(buf, sizeof(buf), "n0.val=", INT16_MIN));
    TEST_ASSERT_EQUAL_STRING("n0.val=-32768", cmdQueue_peek());
    cmdQueue_pop();

    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_OK, nextion_sendNum(buf, sizeof(buf), "n0.val=", INT16_MAX));
    TEST_ASSERT_EQUAL_STRING("n0.val=32767", cmdQueue_peek());
}

/**
 * @brief NULL buffer, NULL prefix ve sıfır boyut reddedilmeli
 */
void test_nextion_sendNum_invalidArguments_returnInvalidParam(void) {
// -- Test için hazırlık adımları ------------------------------
    char buf[16];
// -------------------------------------------------------------

    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_INVALID_PARAM, nextion_sendNum(NULL, sizeof(buf), "n0.val=", 1));
    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_INVALID_PARAM, nextion_sendNum(buf, sizeof(buf), NULL, 1));
    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_INVALID_PARAM, nextion_sendNum(buf, 0U, "n0.val=", 1));
    TEST_ASSERT_TRUE(cmdQueue_isEmpty());
}

/**
 * @brief Prefix buffera sığmıyorsa reddedilmeli
 */
void test_nextion_sendNum_prefixDoesNotFitBuffer_returnsInvalidParam(void) {
// -- Test için hazırlık adımları ------------------------------
    char buf[4];
// -------------------------------------------------------------

    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_INVALID_PARAM, nextion_sendNum(buf, sizeof(buf), "n0.val=", 1));
    TEST_ASSERT_TRUE(cmdQueue_isEmpty());
}

/**
 * @brief Prefix + rakamlar + NULL buffera sığmıyorsa reddedilmeli
 */
void test_nextion_sendNum_digitsDoNotFitBuffer_returnsInvalidParam(void) {
// -- Test için hazırlık adımları ------------------------------
    char buf[9];    // "n0.val=" + "42" + '\0' -> 10 bayt gerekir
// -------------------------------------------------------------

    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_INVALID_PARAM, nextion_sendNum(buf, sizeof(buf), "n0.val=", 42));
    TEST_ASSERT_TRUE(cmdQueue_isEmpty());
}

/**
 * @brief Sonuç NEXTION_CMD_MAX_LEN'i aşıyorsa reddedilmeli
 */
void test_nextion_sendNum_resultExceedsCmdMaxLen_returnsInvalidParam(void) {
// -- Test için hazırlık adımları ------------------------------
    char buf[NEXTION_CMD_MAX_LEN + 16U];
    char prefix[NEXTION_CMD_MAX_LEN];
    (void)memset(prefix, 'a', sizeof(prefix));
    prefix[NEXTION_CMD_MAX_LEN - 1U] = '\0';   // 63 karakter + "42" = 65
// -------------------------------------------------------------

    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_INVALID_PARAM, nextion_sendNum(buf, sizeof(buf), prefix, 42));
    TEST_ASSERT_TRUE(cmdQueue_isEmpty());
}

/**
 * @brief Komut kuyruğu doluysa sendNum() NEXTION_STATUS_QUEUE_FULL dönmeli
 */
void test_nextion_sendNum_queueFull_returnsQueueFull(void) {
// -- Test için hazırlık adımları ------------------------------
    char buf[16];

    for (uint32_t i = 0U; i < (NEXTION_CMD_QUEUE_DEPTH - 1U); i++) {
        (void)nextion_sendCmd("test_komut");
    }
// -------------------------------------------------------------

    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_QUEUE_FULL, nextion_sendNum(buf, sizeof(buf), "n0.val=", 1));
}

/* =========================================================================
 * nextion_sendCmdBlocking() testleri
 * ========================================================================= */

/**
 * @brief NULL komut reddedilmeli
 */
void test_nextion_sendCmdBlocking_nullCmd_returnsInvalidParam(void) {

    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_INVALID_PARAM, nextion_sendCmdBlocking(NULL, NEXTION_TIMEOUT_MS));
}

/**
 * @brief Kuyruk doluysa NEXTION_STATUS_QUEUE_FULL dönmeli
 */
void test_nextion_sendCmdBlocking_queueFull_returnsQueueFull(void) {
// -- Test için hazırlık adımları ------------------------------
    for (uint32_t i = 0U; i < (NEXTION_CMD_QUEUE_DEPTH - 1U); i++) {
        (void)nextion_sendCmd("page 1");
    }
// -------------------------------------------------------------

    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_QUEUE_FULL, nextion_sendCmdBlocking("page 1", NEXTION_TIMEOUT_MS));
}

/**
 * @brief Başarılı ACK gelince OK dönmeli, komut ekrana gitmeli, cevap deposu boşaltılmalı
 */
void test_nextion_sendCmdBlocking_ackOk_returnsOk(void) {
// -- Test için hazırlık adımları ------------------------------
    HAL_GetTick_StubWithCallback(cbHalGetTick);
    buildResp(ACK_OK, sizeof(ACK_OK));
// -------------------------------------------------------------

    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_OK, nextion_sendCmdBlocking("page 1", NEXTION_TIMEOUT_MS));

    TEST_ASSERT_EQUAL_MEMORY("page 1\xFF\xFF\xFF", gTxBuff.data, sizeof("page 1\xFF\xFF\xFF") - 1U);
    TEST_ASSERT_EQUAL_UINT8(NEXTION_RESP_SUCCESS, nextion_getLastResponse());
    TEST_ASSERT_FALSE(gRespFramePending);
    TEST_ASSERT_EQUAL_INT(NEXTION_STATE_IDLE, nextion_getState());
}

/**
 * @brief Hata ACK'ı gelince NEXTION_STATUS_ERROR dönmeli ve yanıt kodu saklanmalı
 */
void test_nextion_sendCmdBlocking_ackError_returnsError(void) {
// -- Test için hazırlık adımları ------------------------------
    HAL_GetTick_StubWithCallback(cbHalGetTick);
    buildResp(ACK_INVALID_NAME, sizeof(ACK_INVALID_NAME));
// -------------------------------------------------------------

    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_ERROR, nextion_sendCmdBlocking("n0.val=1", NEXTION_TIMEOUT_MS));

    TEST_ASSERT_EQUAL_UINT8(NEXTION_RESP_INVALID_VAR, nextion_getLastResponse());
    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_ERROR, nextion_getLastCommandStatus());
}

/**
 * @brief Ekran cevap vermezse süre dolunca NEXTION_STATUS_TIMEOUT dönmeli
 */
void test_nextion_sendCmdBlocking_noResponse_returnsTimeout(void) {
// -- Test için hazırlık adımları ------------------------------
    HAL_GetTick_StubWithCallback(cbHalGetTick);
    gFakeTickStepMs = 1U;
// -------------------------------------------------------------

    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_TIMEOUT, nextion_sendCmdBlocking("page 1", NEXTION_TIMEOUT_MS));
}

/* =========================================================================
 * nextion_isBusy() / durum okuma fonksiyonları testleri
 * ========================================================================= */

/**
 * @brief NEXTION_STATE_IDLE, kuyruk boş ve TX yokken meşgul olmamalı
 */
void test_nextion_isBusy_idleAndEmpty_returnsFalse(void) {

    TEST_ASSERT_FALSE(nextion_isBusy());
}

/**
 * @brief Komut kuyruğu boş değilse meşgul olmalı
 */
void test_nextion_isBusy_queuedCommand_returnsTrue(void) {

    (void)nextion_sendCmd("page 1");

    TEST_ASSERT_TRUE(nextion_isBusy());
}

/**
 * @brief Durum NEXTION_STATE_IDLE değilse meşgul olmalı
 */
void test_nextion_isBusy_stateNotIdle_returnsTrue(void) {

    gState = NEXTION_STATE_WAIT_ACK;

    TEST_ASSERT_TRUE(nextion_isBusy());
}

/**
 * @brief TX sürüyorsa meşgul olmalı
 */
void test_nextion_isBusy_txBusy_returnsTrue(void) {

    gTxBusy = true;

    TEST_ASSERT_TRUE(nextion_isBusy());
}

/**
 * @brief Durum, son yanıt kodu ve son komut durumu dahili değişkenlerden dönmeli
 */
void test_nextion_getters_returnInternalState(void) {

    gState = NEXTION_STATE_FAULTED;
    gLastRespCode = NEXTION_RESP_INVALID_PAGE_ID;
    gLastCommandStatus = NEXTION_STATUS_TIMEOUT;

    TEST_ASSERT_EQUAL_INT(NEXTION_STATE_FAULTED, nextion_getState());
    TEST_ASSERT_EQUAL_UINT8(NEXTION_RESP_INVALID_PAGE_ID, nextion_getLastResponse());
    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_TIMEOUT, nextion_getLastCommandStatus());
}

/* =========================================================================
 * nextion_readFrame() testleri
 * ========================================================================= */

/**
 * @brief NULL çıkış yapısı reddedilmeli
 */
void test_nextion_readFrame_nullFrame_returnsInvalidParam(void) {

    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_INVALID_PARAM, nextion_readFrame(NULL));
}

/**
 * @brief Kuyruk boşken NEXTION_STATUS_EMPTY dönmeli
 */
void test_nextion_readFrame_emptyQueue_returnsEmpty(void) {
// -- Test için hazırlık adımları ------------------------------
    Nextion_Frame_t frame;
// -------------------------------------------------------------

    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_EMPTY, nextion_readFrame(&frame));
}

/**
 * @brief Kuyruktaki frame içeriğiyle birlikte döndürülmeli ve kuyruktan çıkarılmalı
 */
void test_nextion_readFrame_queuedFrame_returnsFrameAndRemovesIt(void) {
// -- Test için hazırlık adımları ------------------------------
    Nextion_Frame_t in;
    Nextion_Frame_t out;
    (void)memset(&in, 0x00U, sizeof(in));
    in.type = NEXTION_FRAME_TOUCH;
    in.code = 0x65U;
    in.length = 3U;
    in.data[0] = 1U;
    in.data[1] = 2U;
    in.data[2] = 3U;
    nextion_frameQueuePush(&in);
// -------------------------------------------------------------

    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_OK, nextion_readFrame(&out));

    TEST_ASSERT_EQUAL_INT(NEXTION_FRAME_TOUCH, out.type);
    TEST_ASSERT_EQUAL_UINT8(0x65U, out.code);
    TEST_ASSERT_EQUAL_UINT16(3U, out.length);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(in.data, out.data, 3U);
    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_EMPTY, nextion_readFrame(&out));
}

/**
 * @brief Frame kuyruğu dolunca en eski frame atılmalı
 */
void test_nextion_frameQueue_overflow_dropsOldestFrame(void) {
// -- Test için hazırlık adımları ------------------------------
    Nextion_Frame_t frame;
    Nextion_Frame_t out;
    (void)memset(&frame, 0x00U, sizeof(frame));

    // kapasite derinlik - 1, bir frame fazla yazılıyor
    for (uint8_t i = 0U; i < NEXTION_FRAME_QUEUE_DEPTH; i++) {

        frame.code = i;
        nextion_frameQueuePush(&frame);
    }
// -------------------------------------------------------------

    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_OK, nextion_readFrame(&out));
    TEST_ASSERT_EQUAL_UINT8(1U, out.code);
}

/* =========================================================================
 * nextion_getVarBlocking() testleri
 * ========================================================================= */

/**
 * @brief Geçersiz argümanlar reddedilmeli
 */
void test_nextion_getVarBlocking_invalidArguments_returnInvalidParam(void) {
// -- Test için hazırlık adımları ------------------------------
    uint32_t value = 0U;
// -------------------------------------------------------------

    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_INVALID_PARAM, nextion_getVarBlocking(&value, NULL, sizeof(value)));
    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_INVALID_PARAM, nextion_getVarBlocking(NULL, "n0.val", sizeof(value)));
    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_INVALID_PARAM, nextion_getVarBlocking(&value, "n0.val", 0U));
    TEST_ASSERT_TRUE(cmdQueue_isEmpty());
}

/**
 * @brief "get " öneki yoksa eklenmeli ve sayısal cevap okunmalı
 */
void test_nextion_getVarBlocking_numeric_addsGetPrefixAndReadsValue(void) {
// -- Test için hazırlık adımları ------------------------------
    uint32_t value = 0U;
    HAL_GetTick_StubWithCallback(cbHalGetTick);
    buildResp(NUMERIC_DATA, sizeof(NUMERIC_DATA));
// -------------------------------------------------------------

    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_OK, nextion_getVarBlocking(&value, "n0.val", sizeof(value)));

    TEST_ASSERT_EQUAL_MEMORY(gTxGetVal, gTxBuff.data, sizeof(gTxGetVal) - 1U);
    TEST_ASSERT_EQUAL_HEX32(0x12345678U, value);
}

/**
 * @brief "get " ile başlayan komut olduğu gibi gönderilmeli
 */
void test_nextion_getVarBlocking_cmdWithGetPrefix_isSentAsIs(void) {
// -- Test için hazırlık adımları ------------------------------
    uint32_t value = 0U;
    HAL_GetTick_StubWithCallback(cbHalGetTick);
    buildResp(NUMERIC_DATA, sizeof(NUMERIC_DATA));
// -------------------------------------------------------------

    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_OK, nextion_getVarBlocking(&value, "get n0.val", sizeof(value)));

    TEST_ASSERT_EQUAL_MEMORY(gTxGetVal, gTxBuff.data, sizeof(gTxGetVal) - 1U);
    TEST_ASSERT_EQUAL_HEX32(0x12345678U, value);
}

/**
 * @brief "get " eklenince NEXTION_CMD_MAX_LEN'i aşacak komut reddedilmeli
 */
void test_nextion_getVarBlocking_cmdTooLongForPrefix_returnsInvalidParam(void) {
// -- Test için hazırlık adımları ------------------------------
    uint32_t value = 0U;
    char longCmd[61U];
    (void)memset(longCmd, 'a', sizeof(longCmd));
    longCmd[60U] = '\0';
// -------------------------------------------------------------

    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_INVALID_PARAM, nextion_getVarBlocking(&value, longCmd, sizeof(value)));
    TEST_ASSERT_TRUE(cmdQueue_isEmpty());
}

/**
 * @brief Kuyruk doluysa NEXTION_STATUS_QUEUE_FULL dönmeli
 */
void test_nextion_getVarBlocking_queueFull_returnsQueueFull(void) {
// -- Test için hazırlık adımları ------------------------------
    uint32_t value = 0U;

    for (uint32_t i = 0U; i < (NEXTION_CMD_QUEUE_DEPTH - 1U); i++) {
        (void)nextion_sendCmd("page 1");
    }
// -------------------------------------------------------------

    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_QUEUE_FULL, nextion_getVarBlocking(&value, "n0.val", sizeof(value)));
}

/**
 * @brief Ekran cevap vermezse NEXTION_STATUS_TIMEOUT dönmeli
 */
void test_nextion_getVarBlocking_noResponse_returnsTimeout(void) {
// -- Test için hazırlık adımları ------------------------------
    uint32_t value = 0U;
    HAL_GetTick_StubWithCallback(cbHalGetTick);
    gFakeTickStepMs = NEXTION_TIMEOUT_MS;
// -------------------------------------------------------------

    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_TIMEOUT, nextion_getVarBlocking(&value, "n0.val", sizeof(value)));
}

/**
 * @brief Sayısal cevap için buffer 4 bayttan küçükse reddedilmeli
 */
void test_nextion_getVarBlocking_numericBufferTooSmall_returnsInvalidParam(void) {
// -- Test için hazırlık adımları ------------------------------
    uint32_t value = 0U;
    HAL_GetTick_StubWithCallback(cbHalGetTick);
    buildResp(NUMERIC_DATA, sizeof(NUMERIC_DATA));
// -------------------------------------------------------------

    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_INVALID_PARAM, nextion_getVarBlocking(&value, "n0.val", 2U));
    TEST_ASSERT_EQUAL_HEX32(0U, value);
}

/**
 * @brief Metin cevabı NULL ile sonlandırılarak buffera kopyalanmalı
 */
void test_nextion_getVarBlocking_string_copiesAndTerminates(void) {
// -- Test için hazırlık adımları ------------------------------
    char text[8];
    (void)memset(text, 'q', sizeof(text));
    HAL_GetTick_StubWithCallback(cbHalGetTick);
    buildResp(STRING_DATA, sizeof(STRING_DATA));
// -------------------------------------------------------------

    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_OK, nextion_getVarBlocking(text, "t0.txt", sizeof(text)));

    TEST_ASSERT_EQUAL_STRING("abc", text);
}

/**
 * @brief Metin cevabı '\0' dahil buffera sığmıyorsa reddedilmeli
 */
void test_nextion_getVarBlocking_stringBufferTooSmall_returnsInvalidParam(void) {
// -- Test için hazırlık adımları ------------------------------
    char text[3];
    HAL_GetTick_StubWithCallback(cbHalGetTick);
    buildResp(STRING_DATA, sizeof(STRING_DATA));
// -------------------------------------------------------------

    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_INVALID_PARAM, nextion_getVarBlocking(text, "t0.txt", sizeof(text)));
}

/**
 * @brief Cevap olarak yalnızca ACK gelirse reddedilmeli
 */
void test_nextion_getVarBlocking_ackOnlyResponse_returnsInvalidParam(void) {
// -- Test için hazırlık adımları ------------------------------
    uint32_t value = 0U;
    HAL_GetTick_StubWithCallback(cbHalGetTick);
    buildResp(ACK_OK, sizeof(ACK_OK));
// -------------------------------------------------------------

    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_INVALID_PARAM, nextion_getVarBlocking(&value, "n0.val", sizeof(value)));
}

/**
 * @brief ACK alındığı halde cevap deposu boşsa NEXTION_STATUS_EMPTY dönmeli
 */
void test_nextion_getVarBlocking_ackWithoutStoredResponse_returnsEmpty(void) {
// -- Test için hazırlık adımları ------------------------------
    uint32_t value = 0U;
    HAL_GetTick_StubWithCallback(cbHalGetTickDropResp);
    buildResp(NUMERIC_DATA, sizeof(NUMERIC_DATA));
// -------------------------------------------------------------

    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_EMPTY, nextion_getVarBlocking(&value, "n0.val", sizeof(value)));
}

/* =========================================================================
 * nextion_process() testleri
 * ========================================================================= */

/**
 * @brief NEXTION_STATE_IDLE ve komut yokken durum değişmemeli
 */
void test_nextion_process_idleEmptyQueue_staysIdle(void) {

    nextion_process();

    TEST_ASSERT_EQUAL_INT(NEXTION_STATE_IDLE, gState);
    TEST_ASSERT_FALSE(gTxBusy);
}

/**
 * @brief NEXTION_STATE_IDLE'da komut varsa TX buffera sonlandırıcılarıyla yazılmalı, TXEIE açılmalı, 
 *      NEXTION_STATE_SENDING'e geçilmeli
 */
void test_nextion_process_idleWithCommand_startsTransmission(void) {
// -- Test için hazırlık adımları ------------------------------
    (void)nextion_sendCmd("page 1");
// -------------------------------------------------------------

    nextion_process();

    TEST_ASSERT_EQUAL_INT(NEXTION_STATE_SENDING, gState);
    TEST_ASSERT_TRUE(gTxBusy);
    TEST_ASSERT_BITS_HIGH(USART_CR1_TXEIE, gConfig.pUsart->CR1);
    TEST_ASSERT_EQUAL_MEMORY("page 1\xFF\xFF\xFF", gTxBuff.data, sizeof("page 1\xFF\xFF\xFF") - 1U);
    TEST_ASSERT_TRUE(cmdQueue_isEmpty());
}

/**
 * @brief Önceki TX bitmediyse yeni komut başlatılmamalı
 */
void test_nextion_process_idleTxBusy_doesNotStartTransmission(void) {
// -- Test için hazırlık adımları ------------------------------
    (void)nextion_sendCmd("page 1");
    gTxBusy = true;
// -------------------------------------------------------------

    nextion_process();

    TEST_ASSERT_EQUAL_INT(NEXTION_STATE_IDLE, gState);
    TEST_ASSERT_FALSE(cmdQueue_isEmpty());
}

/**
 * @brief TX buffer'da yer yoksa komut kuyrukta kalmalı ve durum IDLE olmalı
 */
void test_nextion_process_txBufferFull_keepsCommandQueued(void) {
// -- Test için hazırlık adımları ------------------------------
    (void)nextion_sendCmd("page 1");
    gTxBuff.head = NEXTION_RING_BUFF_SIZE - 1U; // boş yer 0
// -------------------------------------------------------------

    nextion_process();

    TEST_ASSERT_EQUAL_INT(NEXTION_STATE_IDLE, gState);
    TEST_ASSERT_FALSE(cmdQueue_isEmpty());
    TEST_ASSERT_BITS_LOW(USART_CR1_TXEIE, gConfig.pUsart->CR1);
}

/**
 * @brief En uzun komut sonlandırıcılarıyla birlikte TX buffera yazılmalı
 */
void test_nextion_process_maxLenCommand_startsTransmission(void) {
// -- Test için hazırlık adımları ------------------------------
    char maxCmd[NEXTION_CMD_MAX_LEN + 1U];
    (void)memset(maxCmd, '|', sizeof(maxCmd));
    maxCmd[NEXTION_CMD_MAX_LEN] = '\0';
    (void)nextion_sendCmd(maxCmd);
// -------------------------------------------------------------

    nextion_process();

    TEST_ASSERT_EQUAL_INT(NEXTION_STATE_SENDING, gState);
    TEST_ASSERT_EQUAL_UINT8('|', gTxBuff.data[NEXTION_CMD_MAX_LEN - 1U]);
    TEST_ASSERT_EQUAL_UINT8(NEXTION_TERM_BYTE, gTxBuff.data[NEXTION_CMD_MAX_LEN]);
    TEST_ASSERT_EQUAL_UINT8(NEXTION_TERM_BYTE, gTxBuff.data[NEXTION_CMD_MAX_LEN + 2U]);
}

/**
 * @brief Komut kuyruğu boşken nextion_startTx() false dönmeli
 */
void test_nextion_startTx_emptyQueue_returnsFalse(void) {

    TEST_ASSERT_FALSE(nextion_startTx());
    TEST_ASSERT_FALSE(gTxBusy);
}

/**
 * @brief Bozuk komut slotu iletilmemeli
 */
void test_nextion_startTx_unterminatedSlot_returnsFalse(void) {
// -- Test için hazırlık adımları ------------------------------
    (void)memset(gCmdQueue.slots[0], 'a', sizeof(gCmdQueue.slots[0])); // '\0' ile bitmiyor
    gCmdQueue.head = 1U;
// -------------------------------------------------------------

    TEST_ASSERT_FALSE(nextion_startTx());
    TEST_ASSERT_FALSE(gTxBusy);
    TEST_ASSERT_TRUE(txBuff_isEmpty());
    TEST_ASSERT_FALSE(cmdQueue_isEmpty());
}

/**
 * @brief NEXTION_STATE_SENDING'de TX sürerken durum değişmemeli
 */
void test_nextion_process_sendingTxBusy_staysSending(void) {
// -- Test için hazırlık adımları ------------------------------
    gState = NEXTION_STATE_SENDING;
    gTxBusy = true;
// -------------------------------------------------------------

    nextion_process();

    TEST_ASSERT_EQUAL_INT(NEXTION_STATE_SENDING, gState);
}

/**
 * @brief NEXTION_STATE_SENDING'de TX bitti ve ACK yoksa NEXTION_STATE_WAIT_ACK'e 
 *      geçilip bekleme başlangıcı kaydedilmeli
 */
void test_nextion_process_sendingTxDoneNoAck_entersWaitAck(void) {
// -- Test için hazırlık adımları ------------------------------
    gState = NEXTION_STATE_SENDING;
    HAL_GetTick_ExpectAndReturn(500U);
// -------------------------------------------------------------

    nextion_process();

    TEST_ASSERT_EQUAL_INT(NEXTION_STATE_WAIT_ACK, gState);
    TEST_ASSERT_EQUAL_UINT32(500U, gAckStartTick);
    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_BUSY, gLastCommandStatus);
}

/**
 * @brief NEXTION_STATE_SENDING'de TX biterken ACK zaten gelmişse NEXTION_STATE_IDLE'a dönülmeli
 */
void test_nextion_process_sendingAckOk_returnsToIdle(void) {
// -- Test için hazırlık adımları ------------------------------
    gState = NEXTION_STATE_SENDING;
    gAckReceived = true;
    gLastCommandStatus = NEXTION_STATUS_OK;
// -------------------------------------------------------------

    nextion_process();

    TEST_ASSERT_EQUAL_INT(NEXTION_STATE_IDLE, gState);
    TEST_ASSERT_FALSE(gAckReceived);
}

/**
 * @brief NEXTION_STATE_SENDING'de hata ACK'ı gelmişse NEXTION_STATE_FAULTED'a geçilmeli
 */
void test_nextion_process_sendingAckError_entersFaulted(void) {
// -- Test için hazırlık adımları ------------------------------
    gState = NEXTION_STATE_SENDING;
    gAckReceived = true;
    gLastCommandStatus = NEXTION_STATUS_ERROR;
// -------------------------------------------------------------

    nextion_process();

    TEST_ASSERT_EQUAL_INT(NEXTION_STATE_FAULTED, gState);
    TEST_ASSERT_FALSE(gAckReceived);
}

/**
 * @brief NEXTION_STATE_WAIT_ACK'te başarılı ACK gelince NEXTION_STATE_IDLE'a dönülmeli
 */
void test_nextion_process_waitAckOk_returnsToIdle(void) {
// -- Test için hazırlık adımları ------------------------------
    gState = NEXTION_STATE_WAIT_ACK;
    gAckReceived = true;
    gLastCommandStatus = NEXTION_STATUS_OK;
// -------------------------------------------------------------

    nextion_process();

    TEST_ASSERT_EQUAL_INT(NEXTION_STATE_IDLE, gState);
    TEST_ASSERT_FALSE(gAckReceived);
}

/**
 * @brief NEXTION_STATE_WAIT_ACK'te hata ACK'ı gelince NEXTION_STATE_FAULTED'a geçilmeli
 */
void test_nextion_process_waitAckError_entersFaulted(void) {
// -- Test için hazırlık adımları ------------------------------
    gState = NEXTION_STATE_WAIT_ACK;
    gAckReceived = true;
    gLastCommandStatus = NEXTION_STATUS_ERROR;
// -------------------------------------------------------------

    nextion_process();

    TEST_ASSERT_EQUAL_INT(NEXTION_STATE_FAULTED, gState);
}

/**
 * @brief NEXTION_STATE_WAIT_ACK zaman aşımı sınırı
 */
void test_nextion_process_waitAckTimeout_boundary(void) {
// -- Test için hazırlık adımları ------------------------------
    gState = NEXTION_STATE_WAIT_ACK;
    gAckStartTick = 1000U;
    gLastCommandStatus = NEXTION_STATUS_BUSY;
// -------------------------------------------------------------

    HAL_GetTick_ExpectAndReturn(999U + NEXTION_TIMEOUT_MS); // NEXTION_TIMEOUT_MS - 1'de timeout yok
    nextion_process();
    TEST_ASSERT_EQUAL_INT(NEXTION_STATE_WAIT_ACK, gState);
    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_BUSY, gLastCommandStatus);

    HAL_GetTick_ExpectAndReturn(1000U + NEXTION_TIMEOUT_MS);
    nextion_process();
    TEST_ASSERT_EQUAL_INT(NEXTION_STATE_TIMEOUT, gState);
    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_TIMEOUT, gLastCommandStatus);
}

/**
 * @brief NEXTION_STATE_TIMEOUT, NEXTION_STATE_FAULTED ve tanımsız durumlar 
 *      bir sonraki çağrıda NEXTION_STATE_IDLE'a dönmeli
 */
void test_nextion_process_timeoutFaultedAndUnknownState_returnToIdle(void) {

    gState = NEXTION_STATE_TIMEOUT;
    nextion_process();
    TEST_ASSERT_EQUAL_INT(NEXTION_STATE_IDLE, gState);

    gState = NEXTION_STATE_FAULTED;
    nextion_process();
    TEST_ASSERT_EQUAL_INT(NEXTION_STATE_IDLE, gState);

    gState = (Nextion_State_e)99U;
    nextion_process();
    TEST_ASSERT_EQUAL_INT(NEXTION_STATE_IDLE, gState);
}

/**
 * @brief nextion_process() her çağrıda önce RX ring bufferındaki baytları parser'a aktarmalı
 */
void test_nextion_process_rxBytesPending_areParsed(void) {
// -- Test için hazırlık adımları ------------------------------
    Nextion_Frame_t frame;

    for (uint32_t i = 0U; i < sizeof(TOUCH_EVENT); i++) {
        rxBuff_push(TOUCH_EVENT[i]);
    }
// -------------------------------------------------------------

    nextion_process();

    TEST_ASSERT_TRUE(rxBuff_isEmpty());
    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_OK, nextion_readFrame(&frame));
}

/* =========================================================================
 * nextion_parseRx() testleri
 * ========================================================================= */

/**
 * @brief Başarılı ACK cevap deposuna yazılmalı, yanıt kodu ve durum güncellenmeli, WAIT_ACK bayrağı setlenmeli
 */
void test_nextion_parseRx_ackOk_storesResponseAndSetsAckFlag(void) {
// -- Test için hazırlık adımları ------------------------------
    gState = NEXTION_STATE_WAIT_ACK;
    gLastCommandStatus = NEXTION_STATUS_BUSY;
// -------------------------------------------------------------

    injectRx(ACK_OK, sizeof(ACK_OK));

    TEST_ASSERT_TRUE(gAckReceived);
    TEST_ASSERT_TRUE(gRespFramePending);
    TEST_ASSERT_EQUAL_INT(NEXTION_FRAME_ACK, gRespFrame.type);
    TEST_ASSERT_EQUAL_UINT8(NEXTION_RESP_SUCCESS, gLastRespCode);
    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_OK, gLastCommandStatus);
    TEST_ASSERT_TRUE(nextion_frameQueueIsEmpty());
}

/**
 * @brief Hata yanıt kodu saklanmalı, status ERROR olmalı
 */
void test_nextion_parseRx_ackError_setsErrorStatus(void) {
// -- Test için hazırlık adımları ------------------------------
    gState = NEXTION_STATE_WAIT_ACK;
// -------------------------------------------------------------

    injectRx(ACK_INVALID_NAME, sizeof(ACK_INVALID_NAME));

    TEST_ASSERT_TRUE(gAckReceived);
    TEST_ASSERT_EQUAL_UINT8(NEXTION_RESP_INVALID_VAR, gLastRespCode);
    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_ERROR, gLastCommandStatus);
}

/**
 * @brief Sürücü NEXTION_STATE_IDLE iken gelen ACK cevap deposuna yazılmalı ama ACK bayrağı setlenmemeli
 */
void test_nextion_parseRx_ackWhileIdle_doesNotSetAckFlag(void) {

    injectRx(ACK_OK, sizeof(ACK_OK));

    TEST_ASSERT_FALSE(gAckReceived);
    TEST_ASSERT_TRUE(gRespFramePending);
}

/**
 * @brief NUMERIC frame cevap deposuna yazılmalı, veri baytları ayrıştırılmalı
 */
void test_nextion_parseRx_numeric_storesResponse(void) {
// -- Test için hazırlık adımları ------------------------------
    gState = NEXTION_STATE_WAIT_ACK;
// -------------------------------------------------------------

    injectRx(NUMERIC_DATA, sizeof(NUMERIC_DATA));

    TEST_ASSERT_TRUE(gAckReceived);
    TEST_ASSERT_EQUAL_INT(NEXTION_FRAME_NUMERIC, gRespFrame.type);
    TEST_ASSERT_EQUAL_UINT16(4U, gRespFrame.length);
    TEST_ASSERT_EQUAL_UINT8(0x78U, gRespFrame.data[0]);
    TEST_ASSERT_EQUAL_UINT8(0x12U, gRespFrame.data[3]);
    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_OK, gLastCommandStatus);
}

/**
 * @brief Metin frame'i cevap deposuna yazılmalı
 */
void test_nextion_parseRx_string_storesResponse(void) {
// -- Test için hazırlık adımları ------------------------------
    gState = NEXTION_STATE_WAIT_ACK;
// -------------------------------------------------------------

    injectRx(STRING_DATA, sizeof(STRING_DATA));

    TEST_ASSERT_TRUE(gAckReceived);
    TEST_ASSERT_EQUAL_INT(NEXTION_FRAME_STRING, gRespFrame.type);
    TEST_ASSERT_EQUAL_UINT16(3U, gRespFrame.length);
    TEST_ASSERT_EQUAL_UINT8_ARRAY("abc", gRespFrame.data, 3U);
}

/**
 * @brief TOUCH, PAGE, EVENT ve UNKNOWN frame'leri cevap deposuna değil frame kuyruğuna yazılmalı
 */
void test_nextion_parseRx_asyncFrames_goToFrameQueue(void) {
// -- Test için hazırlık adımları ------------------------------
    Nextion_Frame_t frame;
    gState = NEXTION_STATE_WAIT_ACK;
// -------------------------------------------------------------

    injectRx(TOUCH_EVENT, sizeof(TOUCH_EVENT));
    injectRx(CURR_PAGE_NUM, sizeof(CURR_PAGE_NUM));
    injectRx(NEXTION_EVENT, sizeof(NEXTION_EVENT));
    injectRx(UNKNOWN_FRAME, sizeof(UNKNOWN_FRAME));

    TEST_ASSERT_FALSE(gRespFramePending);
    TEST_ASSERT_FALSE(gAckReceived);

    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_OK, nextion_readFrame(&frame));
    TEST_ASSERT_EQUAL_INT(NEXTION_FRAME_TOUCH, frame.type);
    TEST_ASSERT_EQUAL_UINT16(3U, frame.length);
    TEST_ASSERT_EQUAL_UINT8(0x01U, frame.data[0]);  // sayfa
    TEST_ASSERT_EQUAL_UINT8(0x05U, frame.data[1]);  // nesne
    TEST_ASSERT_EQUAL_UINT8(0x01U, frame.data[2]);  // olay

    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_OK, nextion_readFrame(&frame));
    TEST_ASSERT_EQUAL_INT(NEXTION_FRAME_PAGE, frame.type);

    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_OK, nextion_readFrame(&frame));
    TEST_ASSERT_EQUAL_INT(NEXTION_FRAME_EVENT, frame.type);
    TEST_ASSERT_EQUAL_UINT16(0U, frame.length);

    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_OK, nextion_readFrame(&frame));
    TEST_ASSERT_EQUAL_INT(NEXTION_FRAME_UNKNOWN, frame.type);
}

/**
 * @brief İkiye bölünmüş frame, tamamı gelene kadar işlenmemeli
 */
void test_nextion_parseRx_splitFrame_isProcessedWhenComplete(void) {
// -- Test için hazırlık adımları ------------------------------
    Nextion_Frame_t frame;
// -------------------------------------------------------------

    injectRx(TOUCH_EVENT, 3U);
    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_EMPTY, nextion_readFrame(&frame));

    injectRx(&TOUCH_EVENT[3U], sizeof(TOUCH_EVENT) - 3U);
    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_OK, nextion_readFrame(&frame));
    TEST_ASSERT_EQUAL_INT(NEXTION_FRAME_TOUCH, frame.type);
}

/**
 * @brief Yalnızca '\0'dan oluşan frame yok sayılmalı
 */
void test_nextion_parseRx_terminatorOnly_isIgnored(void) {
// -- Test için hazırlık adımları ------------------------------
    static const uint8_t onlyTerm[] = {0xFFU, 0xFFU, 0xFFU};
// -------------------------------------------------------------

    injectRx(onlyTerm, sizeof(onlyTerm));

    TEST_ASSERT_FALSE(gRespFramePending);
    TEST_ASSERT_TRUE(nextion_frameQueueIsEmpty());
}

/**
 * @brief 3 tane 0xFF sonlandırıcı uzunluğundan kısa olan frame saklanmamalı
 */
void test_nextion_storeFrameFromRxBuffer_frameShorterThanTerminator_isIgnored(void) {
// -- Test için hazırlık adımları ------------------------------
    gRxFrameLen = NEXTION_TERM_LEN - 1U;
// -------------------------------------------------------------

    nextion_storeFrameFromRxBuffer();

    TEST_ASSERT_FALSE(gRespFramePending);
    TEST_ASSERT_TRUE(nextion_frameQueueIsEmpty());
}

/**
 * @brief NEXTION_RX_FRAME_MAX_LEN'i aşan frame atılmalı, sonraki frame normal işlenmeli
 */
void test_nextion_parseRx_overflowFrame_isDiscardedAndParserRecovers(void) {
// -- Test için hazırlık adımları ------------------------------
    static const uint8_t term[] = {0xFFU, 0xFFU, 0xFFU};
    gState = NEXTION_STATE_WAIT_ACK;

    // RX ring buffer 255 bayt aldığı için parçalar halinde yazılır
    for (uint32_t chunk = 0U; chunk < 3U; chunk++) {

        for (uint32_t i = 0U; i < 100U; i++) {
            rxBuff_push(0x5AU);
        }

        nextion_parseRx();
    }
// -------------------------------------------------------------

    injectRx(term, sizeof(term));
    TEST_ASSERT_FALSE(gRespFramePending);
    TEST_ASSERT_TRUE(nextion_frameQueueIsEmpty());

    injectRx(ACK_OK, sizeof(ACK_OK));
    TEST_ASSERT_TRUE(gRespFramePending);
    TEST_ASSERT_TRUE(gAckReceived);
}

/**
 * @brief Frame kod ve uzunluk sınırları
 */
void test_nextion_determineFrame_codeAndLengthBoundaries(void) {

    TEST_ASSERT_EQUAL_INT(NEXTION_FRAME_ACK, nextion_determineFrame(0x01U, 1U));

    TEST_ASSERT_EQUAL_INT(NEXTION_FRAME_UNKNOWN, nextion_determineFrame(0x65U, 3U));
    TEST_ASSERT_EQUAL_INT(NEXTION_FRAME_TOUCH, nextion_determineFrame(0x65U, 4U));

    TEST_ASSERT_EQUAL_INT(NEXTION_FRAME_EVENT, nextion_determineFrame(0x66U, 1U));
    TEST_ASSERT_EQUAL_INT(NEXTION_FRAME_PAGE, nextion_determineFrame(0x66U, 2U));

    TEST_ASSERT_EQUAL_INT(NEXTION_FRAME_UNKNOWN, nextion_determineFrame(0x71U, 4U));
    TEST_ASSERT_EQUAL_INT(NEXTION_FRAME_NUMERIC, nextion_determineFrame(0x71U, 5U));

    TEST_ASSERT_EQUAL_INT(NEXTION_FRAME_STRING, nextion_determineFrame(0x70U, 1U));
    TEST_ASSERT_EQUAL_INT(NEXTION_FRAME_STRING, nextion_determineFrame(0x70U, 20U));

    TEST_ASSERT_EQUAL_INT(NEXTION_FRAME_EVENT, nextion_determineFrame(0x88U, 1U));
    TEST_ASSERT_EQUAL_INT(NEXTION_FRAME_UNKNOWN, nextion_determineFrame(0x88U, 2U));
}

/**
 * @brief Tanımlı tüm yanıt kodları ACK sayılmalı, diğerleri sayılmamalı
 */
void test_nextion_isAckCode_definedCodesOnly(void) {
// -- Test için hazırlık adımları ------------------------------
    static const uint8_t ackCodes[] = {
        NEXTION_RESP_INVALID_INSTR, NEXTION_RESP_SUCCESS, 
        NEXTION_RESP_INVALID_CMP_ID, NEXTION_RESP_INVALID_PAGE_ID,
        NEXTION_RESP_INVALID_PIC_ID, NEXTION_RESP_INVALID_FONT_ID, 
        NEXTION_RESP_INVALID_FILE_OP, NEXTION_RESP_INVALID_CRC,
        NEXTION_RESP_INVALID_BAUD, NEXTION_RESP_INVALID_WAVEFORM, 
        NEXTION_RESP_INVALID_VAR, NEXTION_RESP_INVALID_VAR_OP,
        NEXTION_RESP_ASSIGN_FAIL, NEXTION_RESP_EEPROM_FAIL, 
        NEXTION_RESP_PARAM_CNT_INVALID, NEXTION_RESP_PARAM_IO_FAIL,
        NEXTION_RESP_ESCAPE_INVALID, NEXTION_RESP_VAR_TOO_LONG, 
        NEXTION_RESP_SERIAL_BUF_OVF
    };
// -------------------------------------------------------------

    for (uint32_t i = 0U; i < (sizeof(ackCodes) / sizeof(ackCodes[0])); i++) {

        TEST_ASSERT_TRUE(nextion_isAckCode(ackCodes[i]));
    }

    TEST_ASSERT_FALSE(nextion_isAckCode(0x07U));
    TEST_ASSERT_FALSE(nextion_isAckCode(0x65U));
    TEST_ASSERT_FALSE(nextion_isAckCode(0x71U));
    TEST_ASSERT_FALSE(nextion_isAckCode(0xFFU));
}

/* =========================================================================
 * Ring buffer ve komut kuyruğu testleri
 * ========================================================================= */

/**
 * @brief Baytlar RX ring bufferından yazıldığı sırayla çıkmalı
 */
void test_nextion_rxBuff_pushPop_keepsOrder(void) {

    TEST_ASSERT_TRUE(rxBuff_isEmpty());

    rxBuff_push(0x11U);
    rxBuff_push(0x22U);

    TEST_ASSERT_FALSE(rxBuff_isEmpty());
    TEST_ASSERT_EQUAL_UINT8(0x11U, rxBuff_pop());
    TEST_ASSERT_EQUAL_UINT8(0x22U, rxBuff_pop());
    TEST_ASSERT_TRUE(rxBuff_isEmpty());
}

/**
 * @brief RX ring buffer dolunca fazla bayt atılmalı, mevcut veri bozulmamalı
 */
void test_nextion_rxBuff_full_dropsExtraByte(void) {

    for (uint32_t i = 0U; i < (NEXTION_RING_BUFF_SIZE - 1U); i++) {
        
        rxBuff_push((uint8_t)i);
    }

    TEST_ASSERT_TRUE(rxBuff_isFull());

    rxBuff_push(0xA5U);

    for (uint32_t i = 0U; i < (NEXTION_RING_BUFF_SIZE - 1U); i++) {
        TEST_ASSERT_EQUAL_UINT8((uint8_t)i, rxBuff_pop());
    }

    TEST_ASSERT_TRUE(rxBuff_isEmpty());
}

/**
 * @brief TX ring buffera baytlar yazıldığı sırayla çıkmalı, boş alan doğru hesaplanmalı
 */
void test_nextion_txBuff_pushPop_keepsOrderAndFreeSpace(void) {

    TEST_ASSERT_TRUE(txBuff_isEmpty());
    TEST_ASSERT_EQUAL_UINT32(NEXTION_RING_BUFF_SIZE - 1U, txBuff_freeSpace());

    TEST_ASSERT_TRUE(txBuff_push(0x11U));
    TEST_ASSERT_TRUE(txBuff_push(0x22U));

    TEST_ASSERT_FALSE(txBuff_isEmpty());
    TEST_ASSERT_EQUAL_UINT32(NEXTION_RING_BUFF_SIZE - 3U, txBuff_freeSpace());
    TEST_ASSERT_EQUAL_UINT8(0x11U, txBuff_pop());
    TEST_ASSERT_EQUAL_UINT8(0x22U, txBuff_pop());
    TEST_ASSERT_TRUE(txBuff_isEmpty());
}

/**
 * @brief TX ring bufferın başlangıç ve bitiş indeksi sona geldiğinde başa sarmalı
 */
void test_nextion_txBuff_indexWrapsAround(void) {
// -- Test için hazırlık adımları ------------------------------
    gTxBuff.head = NEXTION_RING_BUFF_SIZE - 1U;
    gTxBuff.tail = NEXTION_RING_BUFF_SIZE - 1U;
// -------------------------------------------------------------

    TEST_ASSERT_TRUE(txBuff_push(0xB1U));
    TEST_ASSERT_TRUE(txBuff_push(0xB2U));

    TEST_ASSERT_EQUAL_UINT32(1U, gTxBuff.head);
    TEST_ASSERT_EQUAL_UINT8(0xB1U, txBuff_pop());
    TEST_ASSERT_EQUAL_UINT8(0xB2U, txBuff_pop());
}

/**
 * @brief TX ring buffer dolunca yazma reddedilmeli
 */
void test_nextion_txBuff_full_rejectsPush(void) {

    for (uint32_t i = 0U; i < (NEXTION_RING_BUFF_SIZE - 1U); i++) {
        TEST_ASSERT_TRUE(txBuff_push((uint8_t)i));
    }

    TEST_ASSERT_TRUE(txBuff_isFull());
    TEST_ASSERT_EQUAL_UINT32(0U, txBuff_freeSpace());
    TEST_ASSERT_FALSE(txBuff_push(0x5AU));
}

/**
 * @brief Komut kuyruğu boşken peek NULL dönmeli, pop kuyruğu bozmamalı
 */
void test_nextion_cmdQueue_empty_peekReturnsNullAndPopIsSafe(void) {

    TEST_ASSERT_TRUE(cmdQueue_isEmpty());
    TEST_ASSERT_NULL(cmdQueue_peek());

    cmdQueue_pop();

    TEST_ASSERT_TRUE(cmdQueue_isEmpty());
}

/**
 * @brief Komut kuyruğu FIFO çalışmalı ve indeksler başa sarmalı
 */
void test_nextion_cmdQueue_fifoOrderAndWrapAround(void) {
// -- Test için hazırlık adımları ------------------------------
    gCmdQueue.head = NEXTION_CMD_QUEUE_DEPTH - 1U;
    gCmdQueue.tail = NEXTION_CMD_QUEUE_DEPTH - 1U;
// -------------------------------------------------------------

    TEST_ASSERT_TRUE(cmdQueue_push("ilk"));
    TEST_ASSERT_TRUE(cmdQueue_push("ikinci"));

    TEST_ASSERT_EQUAL_UINT32(1U, gCmdQueue.head);
    TEST_ASSERT_EQUAL_STRING("ilk", cmdQueue_peek());
    cmdQueue_pop();
    TEST_ASSERT_EQUAL_STRING("ikinci", cmdQueue_peek());
    cmdQueue_pop();
    TEST_ASSERT_TRUE(cmdQueue_isEmpty());
}

/* =========================================================================
 * nextion_irqHandler() testleri
 * ========================================================================= */

/**
 * @brief DR'deki bayt RX ring bufferına yazılmalı
 */
void test_nextion_irqHandler_rxne_pushesByteToRxBuffer(void) {
// -- Test için hazırlık adımları ------------------------------
    gConfig.pUsart->SR = USART_SR_RXNE;
    gConfig.pUsart->DR = 0x5AU;
// -------------------------------------------------------------

    nextion_irqHandler();

    TEST_ASSERT_EQUAL_UINT8(0x5AU, rxBuff_pop());
    TEST_ASSERT_TRUE(rxBuff_isEmpty());
}

/**
 * @brief Hata bayrakları RX ring bufferına bayt eklememeli
 */
void test_nextion_irqHandler_errorFlags_doNotPushByte(void) {

    gConfig.pUsart->SR = USART_SR_ORE;
    nextion_irqHandler();
    TEST_ASSERT_TRUE(rxBuff_isEmpty());

    gConfig.pUsart->SR = USART_SR_NE;
    nextion_irqHandler();
    TEST_ASSERT_TRUE(rxBuff_isEmpty());

    gConfig.pUsart->SR = USART_SR_FE;
    nextion_irqHandler();
    TEST_ASSERT_TRUE(rxBuff_isEmpty());
}

/**
 * @brief TX ring bufferdaki sıradaki bayt DR'ye yazılmalı
 */
void test_nextion_irqHandler_txe_writesNextByteToDr(void) {
// -- Test için hazırlık adımları ------------------------------
    (void)txBuff_push(0x42U);
    gConfig.pUsart->CR1 = USART_CR1_TXEIE;
    gConfig.pUsart->SR = USART_SR_TXE;
// -------------------------------------------------------------

    nextion_irqHandler();

    TEST_ASSERT_EQUAL_HEX32(0x42U, gConfig.pUsart->DR);
    TEST_ASSERT_TRUE(txBuff_isEmpty());
    TEST_ASSERT_BITS_HIGH(USART_CR1_TXEIE, gConfig.pUsart->CR1);
}

/**
 * @brief TXE ve TX ring buffer boşsa TXEIE kapanmalı, TCIE açılmalı
 */
void test_nextion_irqHandler_txeBufferEmpty_switchesToTcInterrupt(void) {
// -- Test için hazırlık adımları ------------------------------
    gConfig.pUsart->CR1 = USART_CR1_TXEIE;
    gConfig.pUsart->SR = USART_SR_TXE;
// -------------------------------------------------------------

    nextion_irqHandler();

    TEST_ASSERT_BITS_LOW(USART_CR1_TXEIE, gConfig.pUsart->CR1);
    TEST_ASSERT_BITS_HIGH(USART_CR1_TCIE, gConfig.pUsart->CR1);
}

/**
 * @brief TXEIE açık ama TXE bayrağı yokken bayt gönderilmemeli
 */
void test_nextion_irqHandler_txeieWithoutTxeFlag_doesNotSend(void) {
// -- Test için hazırlık adımları ------------------------------
    (void)txBuff_push(0x42U);
    gConfig.pUsart->CR1 = USART_CR1_TXEIE;
    gConfig.pUsart->SR = 0U;
    gConfig.pUsart->DR = 0U;
// -------------------------------------------------------------

    nextion_irqHandler();

    TEST_ASSERT_EQUAL_HEX32(0U, gConfig.pUsart->DR);
    TEST_ASSERT_FALSE(txBuff_isEmpty());
}

/**
 * @brief TXEIE kapalıyken TXE bayrağı bayt göndermemeli
 */
void test_nextion_irqHandler_txeWithoutTxeie_doesNotSend(void) {
// -- Test için hazırlık adımları ------------------------------
    (void)txBuff_push(0x41U);
    gConfig.pUsart->CR1 = 0U;
    gConfig.pUsart->SR = USART_SR_TXE;
    gConfig.pUsart->DR = 0U;
// -------------------------------------------------------------

    nextion_irqHandler();

    TEST_ASSERT_EQUAL_HEX32(0U, gConfig.pUsart->DR);
    TEST_ASSERT_FALSE(txBuff_isEmpty());
}

/**
 * @brief TC bayrağı ve TCIE temizlenmeli, TX bitmiş sayılmalı
 */
void test_nextion_irqHandler_tc_clearsTxBusy(void) {
// -- Test için hazırlık adımları ------------------------------
    gTxBusy = true;
    gConfig.pUsart->CR1 = USART_CR1_TCIE;
    gConfig.pUsart->SR = USART_SR_TC;
// -------------------------------------------------------------

    nextion_irqHandler();

    TEST_ASSERT_FALSE(gTxBusy);
    TEST_ASSERT_BITS_LOW(USART_CR1_TCIE, gConfig.pUsart->CR1);
    TEST_ASSERT_BITS_LOW(USART_SR_TC, gConfig.pUsart->SR);
}

/**
 * @brief TCIE kapalıyken TC bayrağı TX'i bitmiş saymamalı
 */
void test_nextion_irqHandler_tcWithoutTcie_keepsTxBusy(void) {
// -- Test için hazırlık adımları ------------------------------
    gTxBusy = true;
    gConfig.pUsart->CR1 = 0U;
    gConfig.pUsart->SR = USART_SR_TC;
// -------------------------------------------------------------

    nextion_irqHandler();

    TEST_ASSERT_TRUE(gTxBusy);
}

/**
 * @brief TCIE açık ama TC bayrağı yokken TX bitmiş sayılmamalı
 */
void test_nextion_irqHandler_tcieWithoutTcFlag_keepsTxBusy(void) {
// -- Test için hazırlık adımları ------------------------------
    gTxBusy = true;
    gConfig.pUsart->CR1 = USART_CR1_TCIE;
    gConfig.pUsart->SR = 0U;
// -------------------------------------------------------------

    nextion_irqHandler();

    TEST_ASSERT_TRUE(gTxBusy);
    TEST_ASSERT_BITS_HIGH(USART_CR1_TCIE, gConfig.pUsart->CR1);
}

/**
 * @brief Komut ve sonlandırıcılar bayt bayt DR'ye yazılmalı, TC ile durum WAIT_ACK'e geçmeli
 */
void test_nextion_txFlow_commandReachesWireAndWaitsForAck(void) {
// -- Test için hazırlık adımları ------------------------------
    (void)nextion_sendCmd("page 1");
    nextion_process();
// -------------------------------------------------------------

    for (uint32_t i = 0U; i < (sizeof("page 1\xFF\xFF\xFF") - 1U); i++) {

        gConfig.pUsart->SR = USART_SR_TXE;
        nextion_irqHandler();
        TEST_ASSERT_EQUAL_HEX32((uint8_t)"page 1\xFF\xFF\xFF"[i], gConfig.pUsart->DR);
    }

    // buffer boşaldı: TXEIE -> TCIE
    gConfig.pUsart->SR = USART_SR_TXE;
    nextion_irqHandler();
    TEST_ASSERT_TRUE(gTxBusy);

    // son bayt hatta çıktı
    gConfig.pUsart->SR = USART_SR_TC;
    nextion_irqHandler();
    TEST_ASSERT_FALSE(gTxBusy);

    HAL_GetTick_ExpectAndReturn(100U);
    nextion_process();
    TEST_ASSERT_EQUAL_INT(NEXTION_STATE_WAIT_ACK, gState);
}