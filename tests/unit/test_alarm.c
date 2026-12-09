/**
 * @file   test_alarm.c
 * @brief  Core/Src/alarm.c için host tarafında çalışan birim testleri.
 *
 * @details alarm.c doğrudan include edilir (beyaz kutu): statik alarm_tonDegistir() ve
 *          modül değişkenleri testler tarafından okunup değiştirilebilir.
 */

#include "unity.h"

#include <string.h>
#include <stdint.h>
#include <stdbool.h>

#include "alarm.c"
#include "memory_setup.h"
#include "mock_stm32f4xx_hal.h"
#include "mock_stm32f4xx_hal_gpio.h"

/* =========================================================================
 * alarm.c'nin beklediği değişkenler
 * ========================================================================= */
uint8_t gMonopolarCutSes;
uint8_t gMonopolarCoagSes;
uint8_t gBipolarCutSes;
uint8_t gBipolarCoagSes;
uint8_t gAlarmPlate;
uint8_t gDusukOncelikAlarm;
uint32_t gDusukAlarmBasla;
volatile uint16_t gBeepTick;
volatile bool gBeepAktif;

TIM_HandleTypeDef htim9;
TIM_HandleTypeDef htim5;

/* =========================================================================
 * Özel değişkenler
 * ========================================================================= */
static uint32_t gFakeTickMs = 0U;
static uint32_t gFakeTickStepMs = 0U;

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

    gFakeTickMs += gFakeTickStepMs;
    return now;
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

    return HAL_OK;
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

/* =========================================================================
 * setUp / tearDown
 * ========================================================================= */

void setUp(void) {

    virtual_mem_set_all();

    HAL_GetTick_StubWithCallback(cbHalGetTick);
    HAL_GPIO_WritePin_StubWithCallback(cbHalGpioWritePin);

    (void)memset(&htim9, 0x00U, sizeof(htim9));
    (void)memset(&htim5, 0x00U, sizeof(htim5));
    htim9.Instance = TIM9;
    htim5.Instance = TIM5;

    // alarm.c durumu
    gMonopolarCutSes = 0U;
    gMonopolarCoagSes = 0U;
    gBipolarCutSes = 0U;
    gBipolarCoagSes = 0U;
    gAlarmPlate = ALARM_PLATE_OFF;
    gDusukOncelikAlarm = 0U;
    gDusukAlarmBasla = 0U;
    gBeepTick = 0U;
    gBeepAktif = false;

    // Sahte ortam durumu
    gFakeTickMs = 0U;
    gFakeTickStepMs = 0U;
}

void tearDown(void) {

    gFakeTickStepMs = 0U;
}

/* =========================================================================
 * alarm_yonet() testleri
 * ========================================================================= */

/**
 * @brief Hiçbir bayrak yokken hiçbir çağrı yapılmamalı, çıkışlar değişmemeli
 */
void test_alarm_yonet_noFlags_doesNothing(void) {

    alarm_yonet();

    TEST_ASSERT_EQUAL_HEX32(0U, SOUND_RELAY_GPIO_Port->ODR);
    TEST_ASSERT_EQUAL_HEX32(0U, ALARM_SOUND_R_GPIO_Port->ODR);
    TEST_ASSERT_EQUAL_INT(ALARM_PLATE_OFF, gAlarmPlate);
}

/**
 * @brief Mono CUT sesi 210 prescaler ile başlamalı, ses rölesi açılmalı
 */
void test_alarm_yonet_monoCutSes_startsMonoCutTone(void) {
// -- Test için hazırlık adımları ------------------------------
    gMonopolarCutSes = 1U;
// -------------------------------------------------------------

    alarm_yonet();

    TEST_ASSERT_EQUAL_UINT32(210U, htim9.Instance->PSC);
    TEST_ASSERT_BITS_HIGH(SOUND_RELAY_Pin, SOUND_RELAY_GPIO_Port->ODR);
    TEST_ASSERT_EQUAL(1U, gMonopolarCutSes);
}

/**
 * @brief Mono COAG sesi 280 prescaler ile başlamalı
 */
void test_alarm_yonet_monoCoagSes_startsMonoCoagTone(void) {
// -- Test için hazırlık adımları ------------------------------
    gMonopolarCoagSes = 1U;
// -------------------------------------------------------------

    alarm_yonet();

    TEST_ASSERT_EQUAL_UINT32(280U, htim9.Instance->PSC);
    TEST_ASSERT_BITS_HIGH(SOUND_RELAY_Pin, SOUND_RELAY_GPIO_Port->ODR);
    TEST_ASSERT_EQUAL(1U, gMonopolarCoagSes);
}

/**
 * @brief Bipolar CUT sesi 320 prescaler ile başlamalı
 */
void test_alarm_yonet_bipolarCutSes_startsBipolarCutTone(void) {
// -- Test için hazırlık adımları ------------------------------
    gBipolarCutSes = 1U;
// -------------------------------------------------------------

    alarm_yonet();

    TEST_ASSERT_EQUAL_UINT32(320U, htim9.Instance->PSC);
    TEST_ASSERT_BITS_HIGH(SOUND_RELAY_Pin, SOUND_RELAY_GPIO_Port->ODR);
    TEST_ASSERT_EQUAL(1U, gBipolarCutSes);
}

/**
 * @brief Bipolar COAG sesi 390 prescaler ile başlamalı
 */
void test_alarm_yonet_bipolarCoagSes_startsBipolarCoagTone(void) {
// -- Test için hazırlık adımları ------------------------------
    gBipolarCoagSes = 1U;
// -------------------------------------------------------------

    alarm_yonet();

    TEST_ASSERT_EQUAL_UINT32(390U, htim9.Instance->PSC);
    TEST_ASSERT_BITS_HIGH(SOUND_RELAY_Pin, SOUND_RELAY_GPIO_Port->ODR);
    TEST_ASSERT_EQUAL(1U, gBipolarCoagSes);
}

/**
 * @brief Dört ses bayrağı birlikte açıksa tonlar sırayla uygulanmalı, son uygulanan ton kalmalı
 */
void test_alarm_yonet_allToneFlags_lastToneWins(void) {
// -- Test için hazırlık adımları ------------------------------
    gMonopolarCutSes = 1U;
    gMonopolarCoagSes = 1U;
    gBipolarCutSes = 1U;
    gBipolarCoagSes = 1U;
// -------------------------------------------------------------

    alarm_yonet();

    TEST_ASSERT_EQUAL_UINT32(390U, htim9.Instance->PSC);
}

/**
 * @brief Mono CUT bayrağı 2 olunca ses durdurulmalı, röle kapanmalı, bayrak temizlenmeli
 */
void test_alarm_yonet_monoCutSes2_stopsToneAndClearsFlag(void) {
// -- Test için hazırlık adımları ------------------------------
    SOUND_RELAY_GPIO_Port->ODR |= SOUND_RELAY_Pin;
    gMonopolarCutSes = 2U;
// -------------------------------------------------------------

    alarm_yonet();

    TEST_ASSERT_BITS_LOW(SOUND_RELAY_Pin, SOUND_RELAY_GPIO_Port->ODR);
    TEST_ASSERT_EQUAL(0U, gMonopolarCutSes);
}

/**
 * @brief Mono COAG bayrağı 2 olunca ses durdurulmalı, röle kapanmalı, bayrak temizlenmeli
 */
void test_alarm_yonet_monoCoagSes2_stopsToneAndClearsFlag(void) {
// -- Test için hazırlık adımları ------------------------------
    SOUND_RELAY_GPIO_Port->ODR |= SOUND_RELAY_Pin;
    gMonopolarCoagSes = 2U;
// -------------------------------------------------------------

    alarm_yonet();

    TEST_ASSERT_BITS_LOW(SOUND_RELAY_Pin, SOUND_RELAY_GPIO_Port->ODR);
    TEST_ASSERT_EQUAL(0U, gMonopolarCoagSes);
}

/**
 * @brief Bipolar COAG bayrağı 2 olunca ses durdurulmalı, röle kapanmalı, bayrak temizlenmeli
 */
void test_alarm_yonet_bipolarCoagSes2_stopsToneAndClearsFlag(void) {
// -- Test için hazırlık adımları ------------------------------
    SOUND_RELAY_GPIO_Port->ODR |= SOUND_RELAY_Pin;
    gBipolarCoagSes = 2U;
// -------------------------------------------------------------

    alarm_yonet();

    TEST_ASSERT_BITS_LOW(SOUND_RELAY_Pin, SOUND_RELAY_GPIO_Port->ODR);
    TEST_ASSERT_EQUAL(0U, gBipolarCoagSes);
}

/**
 * @brief Plate alarmı açılınca alarm sesi başlamalı, bip deseni başlatılmalı
 */
void test_alarm_yonet_plateEnable_startsAlarmAndBeep(void) {
// -- Test için hazırlık adımları ------------------------------
    SOUND_RELAY_GPIO_Port->ODR |= SOUND_RELAY_Pin;
    gAlarmPlate = ALARM_PLATE_ENABLE;
    gBeepTick = 40U;
// -------------------------------------------------------------

    alarm_yonet();

    TEST_ASSERT_BITS_LOW(SOUND_RELAY_Pin, SOUND_RELAY_GPIO_Port->ODR);
    TEST_ASSERT_BITS_HIGH(ALARM_SOUND_R_Pin, ALARM_SOUND_R_GPIO_Port->ODR);
    TEST_ASSERT_EQUAL_UINT32(160U, htim9.Instance->PSC);
    TEST_ASSERT_TRUE(gBeepAktif);
    TEST_ASSERT_EQUAL_UINT16(0U, gBeepTick);
    TEST_ASSERT_BITS_HIGH(ALARM_PWM_S_Pin, ALARM_PWM_S_GPIO_Port->ODR);
    TEST_ASSERT_EQUAL_INT(ALARM_PLATE_ENABLE, gAlarmPlate);
}

/**
 * @brief Bip deseni zaten çalışıyorsa yeniden başlatılmamalı, sayaç sıfırlanmamalı
 */
void test_alarm_yonet_plateEnable_beepAlreadyActive_doesNotRestart(void) {
// -- Test için hazırlık adımları ------------------------------
    gAlarmPlate = ALARM_PLATE_ENABLE;
    gBeepAktif = true;
    gBeepTick = 40U;
// -------------------------------------------------------------

    alarm_yonet();

    TEST_ASSERT_TRUE(gBeepAktif);
    TEST_ASSERT_EQUAL_UINT16(40U, gBeepTick);
}

/**
 * @brief Plate alarmı açıkken çalışma sesi bayrakları yok sayılmalı, alarm tonu kalmalı
 */
void test_alarm_yonet_plateEnable_ignoresToneFlags(void) {
// -- Test için hazırlık adımları ------------------------------
    gAlarmPlate = ALARM_PLATE_ENABLE;
    gMonopolarCutSes = 1U;
// -------------------------------------------------------------

    alarm_yonet();

    TEST_ASSERT_EQUAL_UINT32(160U, htim9.Instance->PSC);
    TEST_ASSERT_EQUAL(1U, gMonopolarCutSes);
}

/**
 * @brief Plate alarmı kapatılınca ses ve bip durdurulmalı, durum ALARM_PLATE_OFF olmalı
 */
void test_alarm_yonet_plateDisable_stopsAlarmAndBeep(void) {
// -- Test için hazırlık adımları ------------------------------
    ALARM_SOUND_R_GPIO_Port->ODR |= ALARM_SOUND_R_Pin;
    ALARM_PWM_S_GPIO_Port->ODR |= ALARM_PWM_S_Pin;
    gBeepAktif = true;
    gBeepTick = 100U;
    gAlarmPlate = ALARM_PLATE_DISABLE;
// -------------------------------------------------------------

    alarm_yonet();

    TEST_ASSERT_BITS_LOW(ALARM_SOUND_R_Pin, ALARM_SOUND_R_GPIO_Port->ODR);
    TEST_ASSERT_BITS_LOW(ALARM_PWM_S_Pin, ALARM_PWM_S_GPIO_Port->ODR);
    TEST_ASSERT_FALSE(gBeepAktif);
    TEST_ASSERT_EQUAL_UINT16(0U, gBeepTick);
    TEST_ASSERT_EQUAL_INT(ALARM_PLATE_OFF, gAlarmPlate);
}

/**
 * @brief Alarm açılıp kapatılınca sistem başlangıç durumuna dönmeli
 */
void test_alarm_yonet_plateEnableThenDisable_returnsToOff(void) {
// -- Test için hazırlık adımları ------------------------------
    gAlarmPlate = ALARM_PLATE_ENABLE;
// -------------------------------------------------------------

    alarm_yonet();
    TEST_ASSERT_TRUE(gBeepAktif);

    gAlarmPlate = ALARM_PLATE_DISABLE;

    alarm_yonet();

    TEST_ASSERT_FALSE(gBeepAktif);
    TEST_ASSERT_EQUAL_INT(ALARM_PLATE_OFF, gAlarmPlate);
    TEST_ASSERT_BITS_LOW(ALARM_SOUND_R_Pin, ALARM_SOUND_R_GPIO_Port->ODR);
    TEST_ASSERT_BITS_LOW(ALARM_PWM_S_Pin, ALARM_PWM_S_GPIO_Port->ODR);
}

/**
 * @brief Düşük öncelikli alarm başlayınca ses açılmalı, başlangıç zamanı kaydedilmeli
 */
void test_alarm_yonet_lowPriority_start_latchesTickAndStartsSound(void) {
// -- Test için hazırlık adımları ------------------------------
    SOUND_RELAY_GPIO_Port->ODR |= SOUND_RELAY_Pin;
    gDusukOncelikAlarm = 1U;
    gDusukAlarmBasla = 0U;
    gFakeTickMs = 1000U;
// -------------------------------------------------------------

    alarm_yonet();

    TEST_ASSERT_EQUAL_UINT32(1000U, gDusukAlarmBasla);
    TEST_ASSERT_BITS_HIGH(ALARM_PWM_S_Pin, ALARM_PWM_S_GPIO_Port->ODR);
    TEST_ASSERT_BITS_LOW(SOUND_RELAY_Pin, SOUND_RELAY_GPIO_Port->ODR);
    TEST_ASSERT_BITS_HIGH(ALARM_SOUND_R_Pin, ALARM_SOUND_R_GPIO_Port->ODR);
    TEST_ASSERT_EQUAL_UINT32(160U, htim9.Instance->PSC);
    TEST_ASSERT_EQUAL(1U, gDusukOncelikAlarm);
}

/**
 * @brief Alarm süresi sınırı
 */
void test_alarm_yonet_lowPriority_durationBoundary749and750ms(void) {
// -- Test için hazırlık adımları ------------------------------
    gDusukOncelikAlarm = 1U;
    gDusukAlarmBasla = 1000U;
    gFakeTickMs = 1749U;
// -------------------------------------------------------------

    alarm_yonet();
    TEST_ASSERT_EQUAL(1U, gDusukOncelikAlarm);
    TEST_ASSERT_EQUAL_UINT32(1000U, gDusukAlarmBasla);
    TEST_ASSERT_BITS_HIGH(ALARM_PWM_S_Pin, ALARM_PWM_S_GPIO_Port->ODR);

    gFakeTickMs = 1750U;

    alarm_yonet();
    TEST_ASSERT_EQUAL(0U, gDusukOncelikAlarm);
    TEST_ASSERT_EQUAL_UINT32(0U, gDusukAlarmBasla);
    TEST_ASSERT_BITS_LOW(ALARM_PWM_S_Pin, ALARM_PWM_S_GPIO_Port->ODR);
    TEST_ASSERT_BITS_LOW(ALARM_SOUND_R_Pin, ALARM_SOUND_R_GPIO_Port->ODR);
}

/**
 * @brief Düşük öncelikli alarm bayrağı 1 dışında bir değerse alarm başlatılmamalı
 */
void test_alarm_yonet_lowPriority_flagNotOne_doesNothing(void) {
// -- Test için hazırlık adımları ------------------------------
    gDusukOncelikAlarm = 2U;
// -------------------------------------------------------------

    alarm_yonet();

    TEST_ASSERT_EQUAL_UINT32(0U, gDusukAlarmBasla);
    TEST_ASSERT_BITS_LOW(ALARM_PWM_S_Pin, ALARM_PWM_S_GPIO_Port->ODR);
    TEST_ASSERT_BITS_LOW(ALARM_SOUND_R_Pin, ALARM_SOUND_R_GPIO_Port->ODR);
}

/**
 * @brief Bip deseni çalışmıyorsa timer başlatılmalı, sayaç sıfırlanmalı, çıkış açılmalı
 */
void test_alarm_beepBaslat_notActive_startsPattern(void) {
// -- Test için hazırlık adımları ------------------------------
    gBeepTick = 50U;
// -------------------------------------------------------------

    alarm_beepBaslat();

    TEST_ASSERT_TRUE(gBeepAktif);
    TEST_ASSERT_EQUAL_UINT16(0U, gBeepTick);
    TEST_ASSERT_BITS_HIGH(ALARM_PWM_S_Pin, ALARM_PWM_S_GPIO_Port->ODR);
}

/**
 * @brief Bip deseni çalışıyorsa hiçbir şey yapılmamalı
 */
void test_alarm_beepBaslat_alreadyActive_doesNothing(void) {
// -- Test için hazırlık adımları ------------------------------
    gBeepAktif = true;
    gBeepTick = 50U;
// -------------------------------------------------------------

    alarm_beepBaslat();

    TEST_ASSERT_TRUE(gBeepAktif);
    TEST_ASSERT_EQUAL_UINT16(50U, gBeepTick);
    TEST_ASSERT_BITS_LOW(ALARM_PWM_S_Pin, ALARM_PWM_S_GPIO_Port->ODR);
}

/**
 * @brief Çalışan bip deseni durdurulmalı, sayaç ve çıkış sıfırlanmalı
 */
void test_alarm_beepDurdur_active_stopsPattern(void) {
// -- Test için hazırlık adımları ------------------------------
    ALARM_PWM_S_GPIO_Port->ODR |= ALARM_PWM_S_Pin;
    gBeepAktif = true;
    gBeepTick = 77U;
// -------------------------------------------------------------

    alarm_beepDurdur();

    TEST_ASSERT_FALSE(gBeepAktif);
    TEST_ASSERT_EQUAL_UINT16(0U, gBeepTick);
    TEST_ASSERT_BITS_LOW(ALARM_PWM_S_Pin, ALARM_PWM_S_GPIO_Port->ODR);
}

/**
 * @brief Desen çalışmıyorken de durdurma güvenli olmalı, timer yine durdurulmalı
 */
void test_alarm_beepDurdur_notActive_isSafe(void) {

    alarm_beepDurdur();

    TEST_ASSERT_FALSE(gBeepAktif);
    TEST_ASSERT_EQUAL_UINT16(0U, gBeepTick);
}

/* =========================================================================
 * alarm_tonDegistir() testleri
 * ========================================================================= */

/**
 * @brief Durum 0 iken hiçbir işlem yapılmamalı
 */
void test_alarm_tonDegistir_stateZero_doesNothing(void) {
// -- Test için hazırlık adımları ------------------------------
    uint8_t durum = 0U;
// -------------------------------------------------------------

    alarm_tonDegistir(ALARM_SES_MONO_CUT, &durum);

    TEST_ASSERT_EQUAL_UINT8(0U, durum);
    TEST_ASSERT_EQUAL_HEX32(0U, SOUND_RELAY_GPIO_Port->ODR);
}

/**
 * @brief Tanımsız durum değeri yok sayılmalı
 */
void test_alarm_tonDegistir_undefinedState_isIgnored(void) {
// -- Test için hazırlık adımları ------------------------------
    uint8_t durum = 3U;
// -------------------------------------------------------------

    alarm_tonDegistir(ALARM_SES_MONO_CUT, &durum);

    TEST_ASSERT_EQUAL_UINT8(3U, durum);
    TEST_ASSERT_EQUAL_HEX32(0U, SOUND_RELAY_GPIO_Port->ODR);
}

/**
 * @brief Tabloda olmayan ton için ses başlatılmamalı
 */
void test_alarm_tonDegistir_unknownTone_doesNotStartSound(void) {
// -- Test için hazırlık adımları ------------------------------
    uint8_t durum = 1U;
// -------------------------------------------------------------

    alarm_tonDegistir(ALARM_SES_NONE, &durum);

    TEST_ASSERT_EQUAL_UINT8(1U, durum);
    TEST_ASSERT_BITS_LOW(SOUND_RELAY_Pin, SOUND_RELAY_GPIO_Port->ODR);
    TEST_ASSERT_EQUAL_UINT32(0U, htim9.Instance->PSC);
}

/**
 * @brief Durdurma isteği plate alarmı açıkken de uygulanmalı
 */
void test_alarm_tonDegistir_stopRequest_ignoresPlateAlarm(void) {
// -- Test için hazırlık adımları ------------------------------
    uint8_t durum = 2U;
    gAlarmPlate = ALARM_PLATE_ENABLE;
    SOUND_RELAY_GPIO_Port->ODR |= SOUND_RELAY_Pin;
// -------------------------------------------------------------

    alarm_tonDegistir(ALARM_SES_MONO_CUT, &durum);

    TEST_ASSERT_EQUAL_UINT8(0U, durum);
    TEST_ASSERT_BITS_LOW(SOUND_RELAY_Pin, SOUND_RELAY_GPIO_Port->ODR);
}
