/**
 * @file   test_selftest.c
 * @brief  Core/Src/selftest.c için host tarafında çalışan birim testleri.
 *
 * @details selftest.c doğrudan include edilir. Hata durumunda fonksiyon sonsuz döngüye girdiği için
 *          döngüden önceki son çağrı olan HAL_TIM_PWM_Stop() callback'inde longjmp() ile testin
 *          akışına dönülür. genx_delay() callback'i bekleme süresini sahte zamana ekler.
 *          Güç kaynağı ve Mono kart aşamalarında ADC değeri testte atanan değerdir,
 *          Bipolar kart devreye girince gAdcBipolarStage olur.
 */

#include "unity.h"

#include <string.h>
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <setjmp.h>

#include "selftest.c"
#include "memory_setup.h"
#include "mock_stm32f4xx_hal.h"
#include "mock_stm32f4xx_hal_gpio.h"
#include "mock_core.h"

/* =========================================================================
 * selftest.c'nin beklediği değişkenler
 * ========================================================================= */
volatile uint16_t gAdc1DmaBuff[ADC_CH_COUNT];
uint32_t gHighVolt;
uint8_t gDusukOncelikAlarm;
uint32_t gDusukAlarmBasla;
UI_Page_e gAcikSayfa;
TIM_HandleTypeDef htim9;

/* =========================================================================
 * Özel değişkenler
 * ========================================================================= */
static uint32_t gFakeTickMs = 0U;
static uint16_t gAdcBipolarStage = 0U;
static float gDacVal = 0.0f;
static jmp_buf gJmpBuf;

static uint8_t gAlarmCalls = 0U;
static uint8_t gDusukOncelikAlarmSeen = 0U;
static UI_Page_e gAcikSayfaSeen = UI_PAGE_BOOT;

static uint8_t gPwmStopCalls = 0U;
static const TIM_HandleTypeDef *pPwmStopHandle = NULL;
static uint32_t gPwmStopChannel = 0U;

/* =========================================================================
 * Yardımcı fonksiyonlar
 * ========================================================================= */

/**
 * @brief alarm_yonet() için test stub'ı
 * @retval None
 */
void alarm_yonet(void) {

    gAlarmCalls++;
    gDusukOncelikAlarmSeen = gDusukOncelikAlarm;
    gAcikSayfaSeen = gAcikSayfa;
}

/**
 * @brief selftest()'i çalıştırır, hata ile sonsuz döngüye girerse longjmp ile geri döner
 * @retval true selftest() döndü, false hata ile durdu
 */
static bool runSelftest(void) {

    volatile bool returned = false;

    if (0 == setjmp(gJmpBuf)) {

        selftest();
        returned = true;
    }

    return returned;
}

/* =========================================================================
 * HAL callback'leri
 * ========================================================================= */

/**
 * @brief HAL_GetTick() için CMock callback'i
 * @param numCalls CMock çağrı sayacı (kullanılmıyor)
 * @retval Ayarlanmış sahte zaman değeri
 */
static uint32_t cbHalGetTick(int numCalls) {

    (void)numCalls;

    return gFakeTickMs;
}

/**
 * @brief HAL_GPIO_WritePin() için CMock callback'i
 * @param pPort GPIO portu
 * @param pin Pin maskesi
 * @param state Yazılan seviye
 * @param numCalls CMock çağrı sayacı (kullanılmıyor)
 * @retval None
 */
static void cbHalGpioWritePin(GPIO_TypeDef *pPort, uint16_t pin, GPIO_PinState state, int numCalls) {

    (void)numCalls;

    if (GPIO_PIN_SET == state) {

        pPort->ODR |= (uint32_t)pin;

    } else {

        pPort->ODR &= ~((uint32_t)pin);
    }

    // Bipolar kart devreye girince ölçülen değer bu karta ait olur
    if (0U != (BIPOLAR_ON_R_GPIO_Port->ODR & BIPOLAR_ON_R_Pin)) {

        gAdc1DmaBuff[ADC_CH_PWR] = gAdcBipolarStage;
    }
}

/**
 * @brief HAL_TIM_PWM_Start() için test stub
 * @param pHtim Zamanlayıcı handle'ı
 * @param channel Kanal
 * @retval HAL_OK
 */
HAL_StatusTypeDef HAL_TIM_PWM_Start(TIM_HandleTypeDef *htim, uint32_t Channel) {

    (void)htim;
    (void)Channel;

    return HAL_OK;
}

/**
 * @brief HAL_TIM_PWM_Stop() için test stub
 * @param pHtim Zamanlayıcı handle'ı
 * @param channel Kanal
 * @retval HAL_OK
 */
HAL_StatusTypeDef HAL_TIM_PWM_Stop(TIM_HandleTypeDef *pHtim, uint32_t channel) {

    (void)pHtim;
    (void)channel;

    gPwmStopCalls++;
    pPwmStopHandle = pHtim;
    gPwmStopChannel = channel;

    longjmp(gJmpBuf, 1);
}

/**
 * @brief HAL_TIM_Base_Start_IT() için test stub
 * @param pHtim Zamanlayıcı handle'ı
 * @retval HAL_OK
 */
HAL_StatusTypeDef HAL_TIM_Base_Start_IT(TIM_HandleTypeDef *pHtim) {

    (void)pHtim;

    return HAL_OK;
}

/**
 * @brief HAL_TIM_Base_Stop_IT() için test stub
 * @param pHtim Zamanlayıcı handle'ı
 * @retval HAL_OK
 */
HAL_StatusTypeDef HAL_TIM_Base_Stop_IT(TIM_HandleTypeDef *pHtim) {

    (void)pHtim;

    return HAL_OK;
}

/**
 * @brief genx_delay() için CMock callback'i, bekleme süresini sahte zamana ekler
 * @param ms Bekleme süresi
 * @param numCalls CMock çağrı sayacı (kullanılmıyor)
 * @retval None
 */
static void cbGenxDelay(uint32_t ms, int numCalls) {

    (void)numCalls;

    gFakeTickMs += ms;
}

/**
 * @brief genx_dacUygula() için CMock callback'i
 * @param val DAC'a yazılan değer
 * @param numCalls CMock çağrı sayacı (kullanılmıyor)
 * @retval None
 */
static void cbGenxDacUygula(float val, int numCalls) {

    (void)numCalls;

    gDacVal = val;
}

/* =========================================================================
 * setUp / tearDown
 * ========================================================================= */

void setUp(void) {

    virtual_mem_set_all();

    HAL_GetTick_StubWithCallback(cbHalGetTick);
    HAL_GPIO_WritePin_StubWithCallback(cbHalGpioWritePin);
    genx_delay_StubWithCallback(cbGenxDelay);
    genx_dacUygula_StubWithCallback(cbGenxDacUygula);

    // selftest.c durumu
    (void)memset(&htim9, 0x00, sizeof(htim9));
    htim9.Instance = TIM9;
    gHighVolt = 123U;
    gDusukOncelikAlarm = 0U;
    gDusukAlarmBasla = 0U;
    gAcikSayfa = UI_PAGE_MAIN;

    for (uint32_t i = 0U; i < ADC_CH_COUNT; i++) {
        gAdc1DmaBuff[i] = 0U;
    }

    // Sahte ortam durumu
    gFakeTickMs = 0U;
    gAdcBipolarStage = 100U;
    gDacVal = (-1.0f);
    gAlarmCalls = 0U;
    gDusukOncelikAlarmSeen = 0U;
    gAcikSayfaSeen = UI_PAGE_BOOT;
    gPwmStopCalls = 0U;
    pPwmStopHandle = NULL;
    gPwmStopChannel = 0U;
}

void tearDown(void) {

}

/* =========================================================================
 * Başarılı açılış testleri
 * ========================================================================= */

/**
 * @brief Üç aşama da geçerse fonksiyon dönmeli, röleler kapanmalı, DAC sıfırlanmalı
 */
void test_selftest_allStagesHealthy_returnsAndTurnsOffRelays(void) {
// -- Test için hazırlık adımları ------------------------------
    gAdc1DmaBuff[ADC_CH_PWR] = 100U;
// -------------------------------------------------------------

    TEST_ASSERT_TRUE(runSelftest());

    TEST_ASSERT_EQUAL(0U, gHighVolt);
    TEST_ASSERT_BITS_LOW(PWR_ON_R_Pin, PWR_ON_R_GPIO_Port->ODR);
    TEST_ASSERT_BITS_LOW(BIPOLAR_ON_R_Pin, BIPOLAR_ON_R_GPIO_Port->ODR);
    TEST_ASSERT_EQUAL(0.0f, gDacVal);
    TEST_ASSERT_EQUAL(0U, gAlarmCalls);
    TEST_ASSERT_EQUAL(0U, gPwmStopCalls);
}

/**
 * @brief Kart eşiğinin hemen üstündeki değer (11) tüm aşamaları geçmeli
 */
void test_selftest_voltageAboveBoardThreshold_returns(void) {
// -- Test için hazırlık adımları ------------------------------
    gAdc1DmaBuff[ADC_CH_PWR] = 11U;
    gAdcBipolarStage = 11U;
// -------------------------------------------------------------

    TEST_ASSERT_TRUE(runSelftest());

    TEST_ASSERT_EQUAL(0U, gPwmStopCalls);
}

/**
 * @brief HAL_GetTick() uint32 taşmasında da test tamamlanmalı
 */
void test_selftest_tickWrapAround_returns(void) {
// -- Test için hazırlık adımları ------------------------------
    gFakeTickMs = 0xFFFFFFFFU;
    gAdc1DmaBuff[ADC_CH_PWR] = 100U;
// -------------------------------------------------------------

    TEST_ASSERT_TRUE(runSelftest());

    TEST_ASSERT_EQUAL(0U, gPwmStopCalls);
}

/* =========================================================================
 * Hata testleri
 * ========================================================================= */

/**
 * @brief Güç kaynağı gerilimi 2 ve altındaysa E-14 yazılmalı, röleler hiç açılmamalı
 */
void test_selftest_supplyVoltage2_showsE14AndHalts(void) {
// -- Test için hazırlık adımları ------------------------------
    gAdc1DmaBuff[ADC_CH_PWR] = 2U;
    genx_sendCmd_ExpectAndReturn("S0_acilma.t1.txt=\"DEFAULT E-14\"", GENX_SUCCESS);
// -------------------------------------------------------------

    TEST_ASSERT_FALSE(runSelftest());

    TEST_ASSERT_EQUAL(2U, gHighVolt);
    TEST_ASSERT_BITS_LOW(PWR_ON_R_Pin, PWR_ON_R_GPIO_Port->ODR);
    TEST_ASSERT_BITS_LOW(BIPOLAR_ON_R_Pin, BIPOLAR_ON_R_GPIO_Port->ODR);
}

/**
 * @brief Güç kaynağı gerilimi 3 eşiği geçmeli, test Mono kart aşamasında (E-15) durmalı
 */
void test_selftest_supplyVoltage3_passesSupplyStageAndFailsOnMono(void) {
// -- Test için hazırlık adımları ------------------------------
    gAdc1DmaBuff[ADC_CH_PWR] = 3U;
    genx_sendCmd_ExpectAndReturn("S0_acilma.t1.txt=\"DEFAULT E-15\"", GENX_SUCCESS);
// -------------------------------------------------------------

    TEST_ASSERT_FALSE(runSelftest());

    TEST_ASSERT_EQUAL(3U, gHighVolt);
    TEST_ASSERT_BITS_HIGH(PWR_ON_R_Pin, PWR_ON_R_GPIO_Port->ODR);
    TEST_ASSERT_BITS_LOW(BIPOLAR_ON_R_Pin, BIPOLAR_ON_R_GPIO_Port->ODR);
}

/**
 * @brief Mono kart gerilimi 10 ve altındaysa E-15 yazılmalı
 */
void test_selftest_monoVoltage10_showsE15AndHalts(void) {
// -- Test için hazırlık adımları ------------------------------
    gAdc1DmaBuff[ADC_CH_PWR] = 10U;
    genx_sendCmd_ExpectAndReturn("S0_acilma.t1.txt=\"DEFAULT E-15\"", GENX_SUCCESS);
// -------------------------------------------------------------

    TEST_ASSERT_FALSE(runSelftest());

    TEST_ASSERT_EQUAL(10U, gHighVolt);
    TEST_ASSERT_BITS_HIGH(PWR_ON_R_Pin, PWR_ON_R_GPIO_Port->ODR);
    TEST_ASSERT_BITS_LOW(BIPOLAR_ON_R_Pin, BIPOLAR_ON_R_GPIO_Port->ODR);
}

/**
 * @brief Bipolar kart gerilimi 10 ve altındaysa E-16 yazılmalı, iki röle de açık kalmalı
 */
void test_selftest_bipolarVoltage10_showsE16AndHalts(void) {
// -- Test için hazırlık adımları ------------------------------
    gAdc1DmaBuff[ADC_CH_PWR] = 100U;
    gAdcBipolarStage = 10U;
    genx_sendCmd_ExpectAndReturn("S0_acilma.t1.txt=\"DEFAULT E-16\"", GENX_SUCCESS);
// -------------------------------------------------------------

    TEST_ASSERT_FALSE(runSelftest());

    TEST_ASSERT_EQUAL(10U, gHighVolt);
    TEST_ASSERT_BITS_HIGH(PWR_ON_R_Pin, PWR_ON_R_GPIO_Port->ODR);
    TEST_ASSERT_BITS_HIGH(BIPOLAR_ON_R_Pin, BIPOLAR_ON_R_GPIO_Port->ODR);
}

/**
 * @brief Hata sonrası alarm çalıştırılmalı, alarm bayrakları temizlenmeli, ses kapatılmalı
 */
void test_selftest_error_runsAlarmThenSilencesSound(void) {
// -- Test için hazırlık adımları ------------------------------
    gAdc1DmaBuff[ADC_CH_PWR] = 0U;
    gDusukAlarmBasla = 1234U;
    ALARM_SOUND_R_GPIO_Port->ODR |= ALARM_SOUND_R_Pin;
    genx_sendCmd_ExpectAndReturn("S0_acilma.t1.txt=\"DEFAULT E-14\"", GENX_SUCCESS);
// -------------------------------------------------------------

    TEST_ASSERT_FALSE(runSelftest());

    TEST_ASSERT_EQUAL(1U, gAlarmCalls);
    TEST_ASSERT_EQUAL(1U, gDusukOncelikAlarmSeen);
    TEST_ASSERT_EQUAL_INT(UI_PAGE_ERROR, gAcikSayfaSeen);
    TEST_ASSERT_EQUAL(0U, gDusukOncelikAlarm);
    TEST_ASSERT_EQUAL(0U, gDusukAlarmBasla);
    TEST_ASSERT_BITS_LOW(ALARM_SOUND_R_Pin, ALARM_SOUND_R_GPIO_Port->ODR);
    TEST_ASSERT_EQUAL(1U, gPwmStopCalls);
    TEST_ASSERT_EQUAL_PTR(&htim9, pPwmStopHandle);
    TEST_ASSERT_EQUAL(TIM_CHANNEL_2, gPwmStopChannel);
}