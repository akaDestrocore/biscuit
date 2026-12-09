/**
 * @file   test_monopolar.c
 * @brief  Core/Src/monopolar.c için host tarafında çalışan birim testleri.
 *
 * @details monopolar.c doğrudan include edilir (beyaz kutu): statik fonksiyonlar, kanal yapılandırmaları
 *          ve `gEndo*` değişkenleri testler tarafından okunabilir.
 */

#include "unity.h"

#include <string.h>
#include <stdint.h>
#include <stddef.h>
#include <math.h>

#include "monopolar.c"
#include "memory_setup.h"
#include "mock_stm32f4xx_hal.h"
#include "mock_stm32f4xx_hal_gpio.h"
#include "mock_core.h"

/* =========================================================================
 * monopolar.c'nin beklediği değişkenler
 * ========================================================================= */
TIM_HandleTypeDef htim2;
TIM_HandleTypeDef htim5;
TIM_HandleTypeDef htim13;
Pedal_e gSeciliPedal;
uint8_t gMono1Koruma;
uint8_t gMono2Koruma;
uint8_t gPwrKoruma;
uint8_t gMonoPwrKoruma;
uint8_t gPlate100Overresistance;
uint8_t gMonopolarCutSes;
uint8_t gMonopolarCoagSes;
uint8_t gAlarmPlate;
volatile uint16_t gAdc1DmaBuff[ADC_CH_COUNT];
bool gPwrYeni;
uint32_t gHighVolt;
uint32_t gEndoCutKademe;
uint32_t gEndoCoagKademe;
uint32_t gEndoCutSure;
uint32_t gEndoCoagSure;

/* =========================================================================
 * Özel değişkenler ve sabitler
 * ========================================================================= */

#define TEST_SAMPLE_PERIOD_MS   100U
#define TEST_ADC_MAX            4095U

static uint32_t gFakeTickMs = 0U;

static uint32_t gCcrAtStart = 0U;
static Core_Channel_t *pChannels[CORE_MAX_CH];
static uint32_t gChannelCalls = 0U;

static uint32_t gCounterCalls = 0U;
static bool gCounterDone = false;
static bool gCounterCond[4U];

static bool gOtherActive = false;
static const Core_Channel_t *pOtherActiveArg = NULL;

static Genx_Status_t gOwnResult = GENX_SUCCESS;
static const Core_Channel_t *pOwnArg = NULL;

static const Core_Channel_t *pReleaseArg = NULL;

static const char *pCmdLog[4U];
static uint32_t gCmdCalls = 0U;

static float gDacVal = 0.0f;

static uint16_t gMonoAcRelay = 0U;
static uint8_t gMonoAcMux = 0xFFU;

static uint8_t gMuxCh = 0xFFU;

#define ASSERT_POL(pHandle, mode, watt, expected) \
    do { \
        (pHandle)->runtime.user_mode = (uint32_t)(mode); \
        (pHandle)->runtime.user_watt = (uint32_t)(watt); \
        monopolar_polHesap((pHandle)); \
        TEST_ASSERT_EQUAL((expected), (pHandle)->runtime.pol); \
    } while (0)

#define TEST_VALUE_UNCHANGED    (-10.0f)

/* =========================================================================
 * Yardımcı fonksiyonlar
 * ========================================================================= */

/**
 * @brief Kanal çalışma anı durumunu başlangıç değerlerine getirir
  * @param pH Kanal handle'ı
  * @param mode Kayıtlı mod
  * @param pol İşlenmiş watt değeri
  * @retval None
  */
static void resetHandle(Monopolar_Handle_t *pH, uint32_t mode, float pol) {

    (void)memset(&pH->runtime, 0x00U, sizeof(pH->runtime));
    pH->runtime.user_watt = 10U;
    pH->runtime.user_mode = mode;
    pH->runtime.pol = pol;
}

/**
 * @brief Bir giriş pinini lojik 0 yapar
  * @param pPort GPIO portu
  * @param pin Pin maskesi
  * @retval None
  */
void pressPin(GPIO_TypeDef *pPort, uint16_t pin) {

    pPort->IDR &= ~((uint32_t)pin);
}

/**
 * @brief Bir giriş pinini lojik 1 yapar
  * @param pPort GPIO portu
  * @param pin Pin maskesi
  * @retval None
  */
static void releasePin(GPIO_TypeDef *pPort, uint16_t pin) {

    pPort->IDR |= (uint32_t)pin;
}

/**
 * @brief Kanalın kalem girişine basılmasını simüle eder
  * @param pH Kanal handle'ı
  * @retval None
  */
static void pressPencil(const Monopolar_Handle_t *pH) {

    pH->pCfg->kalem.pPort->IDR &= ~((uint32_t)pH->pCfg->kalem.pin);
}

/**
 * @brief Kanalın pedal girişine basılmasını simüle eder
  * @param pH Kanal handle'ı
  * @retval None
  */
static void pressPedal(const Monopolar_Handle_t *pH) {

    pH->pCfg->pedal.pPort->IDR &= ~((uint32_t)pH->pCfg->pedal.pin);
}

/**
 * @brief CUT kanalını çıkış aktif durumuna hazırlar. Çıkış gücü samplingsi için ilk periyot dolmuş sayılır
  * @param pH Kanal handle'ı
  * @param pol İşlenmiş watt değeri
  * @param adc ADC_CH_MONO_PWR kanalındaki ham değer
  * @retval None
  */
static void prepareCutActive(Monopolar_Handle_t *pH, float pol, uint16_t adc) {

    pH->runtime.durum = MONOPOLAR_DURUM_AKTIF;
    pH->runtime.op.start = 1U;
    pH->runtime.pol = pol;
    pH->runtime.yuz_start = 0U;
    pH->runtime.guc_tick = 0U;
    gAdc1DmaBuff[ADC_CH_MONO_PWR] = adc;
    gFakeTickMs = TEST_SAMPLE_PERIOD_MS;
}

/**
 * @brief Sahte zamanı bir sampling periyodu kadar ilerletir
  * @retval None
  */
static void advanceSample(void) {

    gFakeTickMs += TEST_SAMPLE_PERIOD_MS;
}

/* =========================================================================
 * HAL ve core callback'leri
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
 * @brief HAL_GPIO_ReadPin() için CMock callback'i
 * @param pPort GPIO portu
 * @param pin Pin maskesi
 * @param numCalls CMock çağrı sayacı (kullanılmıyor)
 * @retval Pin seviyesi
 */
static GPIO_PinState cbHalGpioReadPin(GPIO_TypeDef *pPort, uint16_t pin, int numCalls) {

    GPIO_PinState state = GPIO_PIN_RESET;
    (void)numCalls;

    if (0U != (pPort->IDR & (uint32_t)pin)) {
        state = GPIO_PIN_SET;
    }

    return state;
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
 * @brief HAL_TIM_PWM_Start() için test stub. TIM2 için başlatma anındaki CCR1 değeri kaydedilir
 * @param pHtim Zamanlayıcı handle'ı
 * @param channel Kanal
 * @retval HAL_OK
 */
HAL_StatusTypeDef HAL_TIM_PWM_Start(TIM_HandleTypeDef *pHtim, uint32_t channel) {

    (void)channel;

    if (&htim2 == pHtim) {
        
        gCcrAtStart = pHtim->Instance->CCR1;
    }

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

/**
 * @brief genx_kanalUygula() için CMock callback'i
 * @param pCh Kayda eklenen kanal
 * @param numCalls CMock çağrı sayacı (kullanılmıyor)
 * @retval None
 */
static void cbGenxKanalUygula(Core_Channel_t *pCh, int numCalls) {

    (void)numCalls;

    if (gChannelCalls < CORE_MAX_CH) {
        pChannels[gChannelCalls] = pCh;
    }

    gChannelCalls++;
}

/**
 * @brief genx_sayacBittiMi() için CMock callback'i
 * @param kosul Sayacın çalışma koşulu
 * @param pBasla Sayaç değişkeni
 * @param numCalls CMock çağrı sayacı (kullanılmıyor)
 * @retval GENX_SUCCESS süre doldu, GENX_ERROR dolmadı
 */
static Genx_Status_t cbGenxSayacBittiMi(bool kosul, uint32_t *pBasla, int numCalls) {
    
    (void)pBasla;
    (void)numCalls;

    if (gCounterCalls < 4U) {
        gCounterCond[gCounterCalls] = kosul;
    }

    gCounterCalls++;

    if (kosul && gCounterDone) {
        return GENX_SUCCESS;
    }

    return GENX_ERROR;
}

/**
 * @brief genx_baskaAktifVarMi() için CMock callback'i
 * @param pSelf Sorgulayan kanal
 * @param numCalls CMock çağrı sayacı (kullanılmıyor)
 * @retval gOtherActive değeri
 */
static bool cbGenxBaskaAktifVarMi(const Core_Channel_t *pSelf, int numCalls) {

    (void)numCalls;

    pOtherActiveArg = pSelf;

    return gOtherActive;
}

/**
 * @brief genx_sahiplendir() için CMock callback'i
 * @param pSahip Sahiplik isteyen kanal
 * @param numCalls CMock çağrı sayacı (kullanılmıyor)
 * @retval gOwnResult değeri
 */
static Genx_Status_t cbGenxSahiplendir(const Core_Channel_t *pSahip, int numCalls) {

    (void)numCalls;

    pOwnArg = pSahip;

    return gOwnResult;
}

/**
 * @brief genx_serbestBirak() için CMock callback'i
 * @param pSahip Sahipliği bırakan kanal
 * @param numCalls CMock çağrı sayacı (kullanılmıyor)
 * @retval None
 */
static void cbGenxSerbestBirak(const Core_Channel_t *pSahip, int numCalls) {

    (void)numCalls;

    pReleaseArg = pSahip;
}

/**
 * @brief genx_sendCmd() için CMock callback'i
 * @param pCmd Komut
 * @param numCalls CMock çağrı sayacı (kullanılmıyor)
 * @retval GENX_SUCCESS
 */
static Genx_Status_t cbGenxSendCmd(const char *pCmd, int numCalls) {

    (void)numCalls;

    if (gCmdCalls < 4U) {
        pCmdLog[gCmdCalls] = pCmd;
    }

    gCmdCalls++;

    return GENX_SUCCESS;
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

/**
 * @brief genx_monoAc() için CMock callback'i
 * @param relayPin Kanal rölesi
 * @param muxCh MUX kanalı
 * @param numCalls CMock çağrı sayacı (kullanılmıyor)
 * @retval None
 */
static void cbGenxMonoAc(uint16_t relayPin, uint8_t muxCh, int numCalls) {

    (void)numCalls;

    gMonoAcRelay = relayPin;
    gMonoAcMux = muxCh;
}

/**
 * @brief genx_muxSecimi() için CMock callback'i
 * @param ch MUX kanalı
 * @param numCalls CMock çağrı sayacı (kullanılmıyor)
 * @retval None
 */
static void cbGenxMuxSecimi(uint8_t ch, int numCalls) {

    (void)numCalls;

    gMuxCh = ch;
}

/**
 * @brief genx_delay() için CMock callback'i (gerçekten beklemez)
 * @param ms Bekleme süresi
 * @param numCalls CMock çağrı sayacı (kullanılmıyor)
 * @retval None
 */
static void cbGenxDelay(uint32_t ms, int numCalls) {

    (void)numCalls;
    (void)ms;
}

/* =========================================================================
 * setUp / tearDown
 * ========================================================================= */

void setUp(void) {

    virtual_mem_set_all();

    // Tüm giriş pinleri serbest pull up
    GPIOA->IDR = 0xFFFFU;
    GPIOB->IDR = 0xFFFFU;
    GPIOC->IDR = 0xFFFFU;
    GPIOD->IDR = 0xFFFFU;
    GPIOE->IDR = 0xFFFFU;

    htim2.Instance = TIM2;
    htim5.Instance = TIM5;
    htim13.Instance = TIM13;

    HAL_GetTick_StubWithCallback(cbHalGetTick);
    HAL_GPIO_ReadPin_StubWithCallback(cbHalGpioReadPin);
    HAL_GPIO_WritePin_StubWithCallback(cbHalGpioWritePin);
    genx_kanalUygula_StubWithCallback(cbGenxKanalUygula);
    genx_sayacBittiMi_StubWithCallback(cbGenxSayacBittiMi);
    genx_baskaAktifVarMi_StubWithCallback(cbGenxBaskaAktifVarMi);
    genx_sahiplendir_StubWithCallback(cbGenxSahiplendir);
    genx_serbestBirak_StubWithCallback(cbGenxSerbestBirak);
    genx_sendCmd_StubWithCallback(cbGenxSendCmd);
    genx_dacUygula_StubWithCallback(cbGenxDacUygula);
    genx_monoAc_StubWithCallback(cbGenxMonoAc);
    genx_muxSecimi_StubWithCallback(cbGenxMuxSecimi);
    genx_delay_StubWithCallback(cbGenxDelay);

    // monopolar.c durumu
    resetHandle(&gMono1Cut, MONOPOLAR_CUTMODE_CUT, 10.0f);
    resetHandle(&gMono1Coag, MONOPOLAR_COAGMODE_CONTACT, 10.0f);
    resetHandle(&gMono2Cut, MONOPOLAR_CUTMODE_CUT, 10.0f);
    resetHandle(&gMono2Coag, MONOPOLAR_COAGMODE_CONTACT, 10.0f);

    gEndoCutSay = 0U;
    gEndoMutex = NULL;
    gEndoCutWattPol = TEST_VALUE_UNCHANGED;
    gEndoCoagWattPol = TEST_VALUE_UNCHANGED;
    gEndoCutTicks = 0U;
    gEndoCoagTimer = 0xFFFFU;

    // ana durumlar
    gSeciliPedal = PEDAL_NONE;
    gMono1Koruma = 0U;
    gMono2Koruma = 0U;
    gPwrKoruma = 0U;
    gMonoPwrKoruma = 0U;
    gPlate100Overresistance = 0U;
    gMonopolarCoagSes = 0U;
    gAlarmPlate = ALARM_PLATE_OFF;
    gPwrYeni = false;
    gHighVolt = 0U;
    gEndoCutKademe = 0U;
    gEndoCoagKademe = 0U;
    gEndoCutSure = 0U;
    gEndoCoagSure = 0U;

    for (uint32_t i = 0U; i < ADC_CH_COUNT; i++) {
        gAdc1DmaBuff[i] = 0U;
    }

    // Sahte ortam durumu
    gFakeTickMs = 0U;
    gOwnResult = GENX_SUCCESS;
    gOtherActive = false;

    (void)memset(gCounterCond, 0x00U, sizeof(gCounterCond));
    gCounterDone = false;
    (void)memset(pChannels, 0x00U, sizeof(pChannels));

    pOwnArg = NULL;
    pReleaseArg = NULL;
    pOtherActiveArg = NULL;
    gCounterCalls = 0U;
    gChannelCalls = 0U;
    gDacVal = 0U;
    gCmdCalls = 0U;
    gMonoAcRelay = 0U;
    gMonoAcMux = 0xFFU;
    gMuxCh = 0xFFU;
    gCcrAtStart = 0U;
}

void tearDown(void) {

    gFakeTickMs = 0U;
    gOwnResult = GENX_SUCCESS;
    gOtherActive = false;
}

/* =========================================================================
 * monopolar_init() testleri
 * ========================================================================= */

/**
 * @brief Dört monopolar kanal da kanal kaydına tanımlı sırayla eklenmeli
 */
void test_monopolar_init_registersFourChannelsInOrder(void) {

    monopolar_init();

    TEST_ASSERT_EQUAL_UINT32(4U, gChannelCalls);
    TEST_ASSERT_EQUAL_PTR(&gMono1Cut.runtime.op, pChannels[0]);
    TEST_ASSERT_EQUAL_PTR(&gMono1Cut.runtime.op, pChannels[0]);
    TEST_ASSERT_EQUAL_PTR(&gMono1Coag.runtime.op, pChannels[1]);
    TEST_ASSERT_EQUAL_PTR(&gMono2Cut.runtime.op, pChannels[2]);
    TEST_ASSERT_EQUAL_PTR(&gMono2Coag.runtime.op, pChannels[3]);
}
/* =========================================================================
 * Kanal yapılandırması testleri
 * ========================================================================= */

/**
 * @brief Mono1 CUT yapılandırması donanım haritasıyla uyumlu olmalı
 */
void test_monopolar_config_mono1Cut_matchesHardware(void) {
// -- Test için hazırlık adımları ------------------------------
    const Monopolar_Config_t *pCfg = gMono1Cut.pCfg;
// -------------------------------------------------------------

    TEST_ASSERT_EQUAL_PTR(&gMono1CutCfg, pCfg);
    TEST_ASSERT_EQUAL_INT(MONOPOLAR_ISLEV_CUT, pCfg->function);
    TEST_ASSERT_EQUAL_UINT16(MONO1_RELAY_Pin, pCfg->relay_pin);
    TEST_ASSERT_EQUAL(MUX_MONO_CUT, pCfg->mux_ch);
    TEST_ASSERT_EQUAL_PTR(MONO1_LED_BEYAZ_GPIO_Port, pCfg->led_beyaz.pPort);
    TEST_ASSERT_EQUAL_UINT16(MONO1_LED_BEYAZ_Pin, pCfg->led_beyaz.pin);
    TEST_ASSERT_EQUAL_PTR(MONO1_LED_SARI_GPIO_Port, pCfg->led_aktif.pPort);
    TEST_ASSERT_EQUAL_UINT16(MONO1_LED_SARI_Pin, pCfg->led_aktif.pin);
    TEST_ASSERT_EQUAL_PTR(MONO1_KALEM_CUT_GPIO_Port, pCfg->kalem.pPort);
    TEST_ASSERT_EQUAL_UINT16(MONO1_KALEM_CUT_Pin, pCfg->kalem.pin);
    TEST_ASSERT_EQUAL_PTR(CIFT_PEDAL_CUT_GPIO_Port, pCfg->pedal.pPort);
    TEST_ASSERT_EQUAL_UINT16(CIFT_PEDAL_CUT_Pin, pCfg->pedal.pin);
    TEST_ASSERT_EQUAL_INT(PEDAL_MONO1, pCfg->pedal_id);
    TEST_ASSERT_EQUAL_PTR(&gMono1Koruma, pCfg->pHataBayrak);
    TEST_ASSERT_EQUAL_HEX32(MONO1_CUT_MASK, pCfg->etkin_maske);
    TEST_ASSERT_EQUAL_UINT32(MONOPOLAR_CUTMODE_CUT, pCfg->varsayilan_mod);
    TEST_ASSERT_EQUAL_UINT32(400U, pCfg->max_watt);
    TEST_ASSERT_EQUAL_STRING("S2_m1_cut_watt.USER_VALUE.val", pCfg->pWattGetCmd);
    TEST_ASSERT_EQUAL_STRING("S3_m1_cut_mod.USER_MODE.val", pCfg->pModeGetCmd);
    TEST_ASSERT_EQUAL_STRING("S1_anasayfa.n0.val=S2_m1_cut_watt.USER_VALUE.val", pCfg->pMainSetCmd);
}

/**
 * @brief Mono1 COAG yapılandırması donanım haritasıyla uyumlu olmalı
 */
void test_monopolar_config_mono1Coag_matchesHardwareMap(void) {
// -- Test için hazırlık adımları ------------------------------
    const Monopolar_Config_t *pCfg = gMono1Coag.pCfg;
// -------------------------------------------------------------

    TEST_ASSERT_EQUAL_PTR(&gMono1CoagCfg, pCfg);
    TEST_ASSERT_EQUAL_INT(MONOPOLAR_ISLEV_COAG, pCfg->function);
    TEST_ASSERT_EQUAL_UINT16(MONO1_RELAY_Pin, pCfg->relay_pin);
    TEST_ASSERT_EQUAL(MUX_MONO_COAG, pCfg->mux_ch);
    TEST_ASSERT_EQUAL_PTR(MONO1_LED_BEYAZ_GPIO_Port, pCfg->led_beyaz.pPort);
    TEST_ASSERT_EQUAL_UINT16(MONO1_LED_BEYAZ_Pin, pCfg->led_beyaz.pin);
    TEST_ASSERT_EQUAL_PTR(MONO1_LED_MAVI_GPIO_Port, pCfg->led_aktif.pPort);
    TEST_ASSERT_EQUAL_UINT16(MONO1_LED_MAVI_Pin, pCfg->led_aktif.pin);
    TEST_ASSERT_EQUAL_PTR(MONO1_KALEM_COAG_GPIO_Port, pCfg->kalem.pPort);
    TEST_ASSERT_EQUAL_UINT16(MONO1_KALEM_COAG_Pin, pCfg->kalem.pin);
    TEST_ASSERT_EQUAL_PTR(CIFT_PEDAL_COAG_GPIO_Port, pCfg->pedal.pPort);
    TEST_ASSERT_EQUAL_UINT16(CIFT_PEDAL_COAG_Pin, pCfg->pedal.pin);
    TEST_ASSERT_EQUAL(PEDAL_MONO1, pCfg->pedal_id);
    TEST_ASSERT_EQUAL_PTR(&gMono1Koruma, pCfg->pHataBayrak);
    TEST_ASSERT_EQUAL_HEX32(MONO1_COAG_MASK, pCfg->etkin_maske);
    TEST_ASSERT_EQUAL_UINT32(MONOPOLAR_COAGMODE_CONTACT, pCfg->varsayilan_mod);
    TEST_ASSERT_EQUAL_UINT32(120U, pCfg->max_watt);
    TEST_ASSERT_EQUAL_STRING("S4_m1_cog_watt.USER_VALUE.val", pCfg->pWattGetCmd);
    TEST_ASSERT_EQUAL_STRING("S5_m1_cog_mod.USER_MODE.val", pCfg->pModeGetCmd);
    TEST_ASSERT_EQUAL_STRING("S1_anasayfa.n1.val=S4_m1_cog_watt.USER_VALUE.val", pCfg->pMainSetCmd);
}

/**
 * @brief Mono2 CUT yapılandırması donanım haritasıyla uyumlu olmalı
 */
void test_monopolar_config_mono2Cut_matchesHardwareMap(void) {
// -- Test için hazırlık adımları ------------------------------
    const Monopolar_Config_t *pCfg = gMono2Cut.pCfg;
// -------------------------------------------------------------

    TEST_ASSERT_EQUAL_PTR(&gMono2CutCfg, pCfg);
    TEST_ASSERT_EQUAL_INT(MONOPOLAR_ISLEV_CUT, pCfg->function);
    TEST_ASSERT_EQUAL_UINT16(MONO2_RELAY_Pin, pCfg->relay_pin);
    TEST_ASSERT_EQUAL(MUX_MONO_CUT, pCfg->mux_ch);
    TEST_ASSERT_EQUAL_PTR(MONO2_LED_BEYAZ_GPIO_Port, pCfg->led_beyaz.pPort);
    TEST_ASSERT_EQUAL_UINT16(MONO2_LED_BEYAZ_Pin, pCfg->led_beyaz.pin);
    TEST_ASSERT_EQUAL_PTR(MONO2_LED_SARI_GPIO_Port, pCfg->led_aktif.pPort);
    TEST_ASSERT_EQUAL_UINT16(MONO2_LED_SARI_Pin, pCfg->led_aktif.pin);
    TEST_ASSERT_EQUAL_PTR(MONO2_KALEM_CUT_GPIO_Port, pCfg->kalem.pPort);
    TEST_ASSERT_EQUAL_UINT16(MONO2_KALEM_CUT_Pin, pCfg->kalem.pin);
    TEST_ASSERT_EQUAL_PTR(CIFT_PEDAL_CUT_GPIO_Port, pCfg->pedal.pPort);
    TEST_ASSERT_EQUAL_UINT16(CIFT_PEDAL_CUT_Pin, pCfg->pedal.pin);
    TEST_ASSERT_EQUAL(PEDAL_MONO2, pCfg->pedal_id);
    TEST_ASSERT_EQUAL_PTR(&gMono2Koruma, pCfg->pHataBayrak);
    TEST_ASSERT_EQUAL_HEX32(MONO2_CUT_MASK, pCfg->etkin_maske);
    TEST_ASSERT_EQUAL_UINT32(MONOPOLAR_CUTMODE_CUT, pCfg->varsayilan_mod);
    TEST_ASSERT_EQUAL_UINT32(400U, pCfg->max_watt);
    TEST_ASSERT_EQUAL_STRING("S6_m2_cut_watt.USER_VALUE.val", pCfg->pWattGetCmd);
    TEST_ASSERT_EQUAL_STRING("S7_m2_cut_mod.USER_MODE.val", pCfg->pModeGetCmd);
    TEST_ASSERT_EQUAL_STRING("S1_anasayfa.n2.val=S6_m2_cut_watt.USER_VALUE.val", pCfg->pMainSetCmd);
}

/**
 * @brief Mono2 COAG yapılandırması donanım haritasıyla uyumlu olmalı
 */
void test_monopolar_config_mono2Coag_matchesHardwareMap(void) {
// -- Test için hazırlık adımları ------------------------------
    const Monopolar_Config_t *pCfg = gMono2Coag.pCfg;
// -------------------------------------------------------------

    TEST_ASSERT_EQUAL_PTR(&gMono2CoagCfg, pCfg);
    TEST_ASSERT_EQUAL_INT(MONOPOLAR_ISLEV_COAG, pCfg->function);
    TEST_ASSERT_EQUAL_UINT16(MONO2_RELAY_Pin, pCfg->relay_pin);
    TEST_ASSERT_EQUAL(MUX_MONO_COAG, pCfg->mux_ch);
    TEST_ASSERT_EQUAL_PTR(MONO2_LED_BEYAZ_GPIO_Port, pCfg->led_beyaz.pPort);
    TEST_ASSERT_EQUAL_UINT16(MONO2_LED_BEYAZ_Pin, pCfg->led_beyaz.pin);
    TEST_ASSERT_EQUAL_PTR(MONO2_LED_MAVI_GPIO_Port, pCfg->led_aktif.pPort);
    TEST_ASSERT_EQUAL_UINT16(MONO2_LED_MAVI_Pin, pCfg->led_aktif.pin);
    TEST_ASSERT_EQUAL_PTR(MONO2_KALEM_COAG_GPIO_Port, pCfg->kalem.pPort);
    TEST_ASSERT_EQUAL_UINT16(MONO2_KALEM_COAG_Pin, pCfg->kalem.pin);
    TEST_ASSERT_EQUAL_PTR(CIFT_PEDAL_COAG_GPIO_Port, pCfg->pedal.pPort);
    TEST_ASSERT_EQUAL_UINT16(CIFT_PEDAL_COAG_Pin, pCfg->pedal.pin);
    TEST_ASSERT_EQUAL(PEDAL_MONO2, pCfg->pedal_id);
    TEST_ASSERT_EQUAL_PTR(&gMono2Koruma, pCfg->pHataBayrak);
    TEST_ASSERT_EQUAL_HEX32(MONO2_COAG_MASK, pCfg->etkin_maske);
    TEST_ASSERT_EQUAL_UINT32(MONOPOLAR_COAGMODE_CONTACT, pCfg->varsayilan_mod);
    TEST_ASSERT_EQUAL_UINT32(120U, pCfg->max_watt);
    TEST_ASSERT_EQUAL_STRING("S8_m2_cog_watt.USER_VALUE.val", pCfg->pWattGetCmd);
    TEST_ASSERT_EQUAL_STRING("S9_m2_cog_mod.USER_MODE.val", pCfg->pModeGetCmd);
    TEST_ASSERT_EQUAL_STRING("S1_anasayfa.n3.val=S8_m2_cog_watt.USER_VALUE.val", pCfg->pMainSetCmd);
}

/* =========================================================================
 * monopolar_yonet() testleri
 * ========================================================================= */

/**
 * @brief Yalnızca Mono1 CUT Start verildiğinde yalnızca o kanal çalışmalı
 */
void test_monopolar_yonet_mono1CutStart_runsOnlyMono1Cut(void) {

    gMono1Cut.runtime.op.start = 1U;

    monopolar_yonet();

    TEST_ASSERT_EQUAL_PTR(&gMono1Cut.runtime.op, pOwnArg);
    TEST_ASSERT_EQUAL_INT(MONOPOLAR_DURUM_AKTIF, gMono1Cut.runtime.durum);
    TEST_ASSERT_EQUAL_INT(MONOPOLAR_DURUM_BOSTA, gMono1Coag.runtime.durum);
    TEST_ASSERT_EQUAL_INT(MONOPOLAR_DURUM_BOSTA, gMono2Cut.runtime.durum);
    TEST_ASSERT_EQUAL_INT(MONOPOLAR_DURUM_BOSTA, gMono2Coag.runtime.durum);
}

/**
 * @brief Yalnızca Mono1 COAG Start verildiğinde yalnızca o kanal çalışmalı
 */
void test_monopolar_yonet_mono1CoagStart_runsOnlyMono1Coag(void) {

    gMono1Coag.runtime.op.start = 1U;

    monopolar_yonet();

    TEST_ASSERT_EQUAL_PTR(&gMono1Coag.runtime.op, pOwnArg);
    TEST_ASSERT_EQUAL_INT(MONOPOLAR_DURUM_AKTIF, gMono1Coag.runtime.durum);
    TEST_ASSERT_EQUAL_INT(MONOPOLAR_DURUM_BOSTA, gMono1Cut.runtime.durum);
}

/**
 * @brief Yalnızca Mono2 CUT Start verildiğinde yalnızca o kanal çalışmalı
 */
void test_monopolar_yonet_mono2CutStart_runsOnlyMono2Cut(void) {

    gMono2Cut.runtime.op.start = 1U;

    monopolar_yonet();

    TEST_ASSERT_EQUAL_PTR(&gMono2Cut.runtime.op, pOwnArg);
    TEST_ASSERT_EQUAL_INT(MONOPOLAR_DURUM_AKTIF, gMono2Cut.runtime.durum);
    TEST_ASSERT_EQUAL_INT(MONOPOLAR_DURUM_BOSTA, gMono1Cut.runtime.durum);
}

/**
 * @brief Yalnızca Mono2 COAG Start verildiğinde yalnızca o kanal çalışmalı
 */
void test_monopolar_yonet_mono2CoagStart_runsOnlyMono2Coag(void) {

    gMono2Coag.runtime.op.start = 1U;

    monopolar_yonet();

    TEST_ASSERT_EQUAL_PTR(&gMono2Coag.runtime.op, pOwnArg);
    TEST_ASSERT_EQUAL_INT(MONOPOLAR_DURUM_AKTIF, gMono2Coag.runtime.durum);
    TEST_ASSERT_EQUAL_INT(MONOPOLAR_DURUM_BOSTA, gMono2Cut.runtime.durum);
}

/**
 * @brief CUT tam çevrim: Start ile aktif olmalı, Start düşünce durdurulup sahiplik bırakılmalı
 */
void test_monopolar_yonet_cutStartThenRelease_returnsToIdle(void) {

    gMono1Cut.runtime.op.start = 1U;
    monopolar_yonet();
    TEST_ASSERT_EQUAL_INT(MONOPOLAR_DURUM_AKTIF, gMono1Cut.runtime.durum);

    gMono1Cut.runtime.op.start = 0U;
    monopolar_yonet();
    TEST_ASSERT_EQUAL_INT(MONOPOLAR_DURUM_BOSTA, gMono1Cut.runtime.durum);
    TEST_ASSERT_EQUAL_PTR(&gMono1Cut.runtime.op, pReleaseArg);
}

/**
 * @brief COAG start ile aktif olmalı, start düşünce durdurulup sahiplik bırakılmalı
 */
void test_monopolar_yonet_coagStartThenRelease_returnsToIdle(void) {

    gMono2Coag.runtime.op.start = 1U;
    monopolar_yonet();
    TEST_ASSERT_EQUAL_INT(MONOPOLAR_DURUM_AKTIF, gMono2Coag.runtime.durum);

    gMono2Coag.runtime.op.start = 0U;
    monopolar_yonet();
    TEST_ASSERT_EQUAL_INT(MONOPOLAR_DURUM_BOSTA, gMono2Coag.runtime.durum);
    TEST_ASSERT_EQUAL_PTR(&gMono2Coag.runtime.op, pReleaseArg);
}

/* =========================================================================
 * monopolar_girisTara() testleri
 * ========================================================================= */

/**
 * @brief Kalem ve pedal serbestken iki sayaç da pasif koşulla çağrılmalı, durum değişmemeli
 */
void test_monopolar_girisTara_nothingPressed_countersInactive(void) {

    monopolar_girisTara(&gMono1Cut);

    TEST_ASSERT_EQUAL_UINT32(2U, gCounterCalls);
    TEST_ASSERT_FALSE(gCounterCond[0]);
    TEST_ASSERT_FALSE(gCounterCond[1]);
    TEST_ASSERT_EQUAL(0U, gMono1Cut.runtime.op.start);
    TEST_ASSERT_EQUAL(0U, gMono1Cut.runtime.hata);
}

/**
 * @brief Kaleme basılıp debounce süresi dolunca start ve hata bayrağı setlenmeli
 */
void test_monopolar_girisTara_pencilPressed_startsAfterDebounce(void) {
// -- Test için hazırlık adımları ------------------------------
    pressPencil(&gMono1Cut);
    gCounterDone = true;
// -------------------------------------------------------------

    monopolar_girisTara(&gMono1Cut);

    TEST_ASSERT_FALSE(gCounterCond[0]); // pressed == true, locked == false
    TEST_ASSERT_TRUE(gCounterCond[1]); // pressed == true, genx_baskaAktifVarMi(&pRt->op) == false
    TEST_ASSERT_EQUAL_PTR(&gMono1Cut.runtime.op, pOtherActiveArg);
    TEST_ASSERT_EQUAL(1U, gMono1Cut.runtime.op.start);
    TEST_ASSERT_EQUAL(1U, gMono1Cut.runtime.hata);
    TEST_ASSERT_EQUAL_UINT32(0U, gMono1Cut.runtime.birakma);
    TEST_ASSERT_EQUAL(ALARM_PLATE_OFF, gAlarmPlate);
}

/**
 * @brief Debounce süresi dolmadıysa start setlenmemeli
 */
void test_monopolar_girisTara_pencilPressedDebounceNotElapsed_doesNotStart(void) {

    pressPencil(&gMono1Cut);

    monopolar_girisTara(&gMono1Cut);

    TEST_ASSERT_TRUE(gCounterCond[1]);  // pressed == true, genx_baskaAktifVarMi(&pRt->op) == false
    TEST_ASSERT_EQUAL(0U, gMono1Cut.runtime.op.start);
    TEST_ASSERT_EQUAL(0U, gMono1Cut.runtime.hata);
}

/**
 * @brief Seçili pedala basılınca Start setlenmeli
 */
void test_monopolar_girisTara_pedalPressedAndSelected_startsAfterDebounce(void) {
// -- Test için hazırlık adımları ------------------------------
    gSeciliPedal = PEDAL_MONO1;
    pressPedal(&gMono1Cut);
    gCounterDone = true;
// -------------------------------------------------------------

    monopolar_girisTara(&gMono1Cut);

    TEST_ASSERT_TRUE(gCounterCond[1]); // pressed == true, genx_baskaAktifVarMi(&pRt->op) == false
    TEST_ASSERT_EQUAL(1U, gMono1Cut.runtime.op.start);
}

/**
 * @brief Seçili olmayan pedala basılması yok sayılmalı
 */
void test_monopolar_girisTara_pedalPressedButNotSelected_isIgnored(void) {
// -- Test için hazırlık adımları ------------------------------
    gSeciliPedal = PEDAL_NONE;
    pressPedal(&gMono1Cut);
    gCounterDone = true;
// -------------------------------------------------------------

    monopolar_girisTara(&gMono1Cut);

    TEST_ASSERT_FALSE(gCounterCond[1]); // pCfg->pedal_id == 0
    TEST_ASSERT_EQUAL(0U, gMono1Cut.runtime.op.start);
}

/**
 * @brief Pedal seçili ama basılı değilse koşul pasif kalmalı
 */
void test_monopolar_girisTara_pedalSelectedButReleased_isIgnored(void) {

    gSeciliPedal = PEDAL_MONO1;

    monopolar_girisTara(&gMono1Cut);

    TEST_ASSERT_FALSE(gCounterCond[1]); // pin == SET --> pressed == false
}

/**
 * @brief Başka bir kanal aktifse basma sayacı çalıştırılmamalı
 */
void test_monopolar_girisTara_otherChannelActive_blocksStart(void) {
// -- Test için hazırlık adımları ------------------------------
    pressPencil(&gMono1Cut);
    gOtherActive = true;
    gCounterDone = true;
// -------------------------------------------------------------

    monopolar_girisTara(&gMono1Cut);

    TEST_ASSERT_FALSE(gCounterCond[1]); // genx_baskaAktifVarMi(&pRt->op) == true
    TEST_ASSERT_EQUAL(0U, gMono1Cut.runtime.op.start);
}

/**
 * @brief Plate aşırı dirençteyken start verilmemeli, plate alarmı başlatılmalı
 */
void test_monopolar_girisTara_plateOverresistance_blocksStartAndRaisesAlarm(void) {
// -- Test için hazırlık adımları ------------------------------
    gPlate100Overresistance = 1U;
    pressPencil(&gMono1Cut);
    gCounterDone = true;
// -------------------------------------------------------------

    monopolar_girisTara(&gMono1Cut);

    TEST_ASSERT_EQUAL(0U, gMono1Cut.runtime.op.start);
    TEST_ASSERT_EQUAL(1U, gMono1Cut.runtime.hata);
    TEST_ASSERT_EQUAL(ALARM_PLATE_ENABLE, gAlarmPlate);
}

/**
 * @brief Başlamış kanalda giriş bırakılıp debounce dolunca durum temizlenmeli
 */
void test_monopolar_girisTara_releaseAfterStart_clearsStateAfterDebounce(void) {
// -- Test için hazırlık adımları ------------------------------
    gMono1Cut.runtime.hata = 1U;
    gMono1Cut.runtime.op.start = 1U;
    gMono1Cut.runtime.basma = 42U;
    gCounterDone = true;
// -------------------------------------------------------------

    monopolar_girisTara(&gMono1Cut);

    TEST_ASSERT_TRUE(gCounterCond[0]);  // pressed == false, locked == true
    TEST_ASSERT_EQUAL_UINT32(0U, gMono1Cut.runtime.basma);
    TEST_ASSERT_EQUAL(0U, gMono1Cut.runtime.hata);
    TEST_ASSERT_EQUAL(0U, gMono1Cut.runtime.op.start);
    TEST_ASSERT_EQUAL(ALARM_PLATE_OFF, gAlarmPlate);
}

/**
 * @brief Bırakma debounce süresi dolmadıysa durum korunmalı
 */
void test_monopolar_girisTara_releaseDebounceNotElapsed_keepsState(void) {
// -- Test için hazırlık adımları ------------------------------
    gMono1Cut.runtime.hata = 1U;
    gMono1Cut.runtime.op.start = 1U;
// -------------------------------------------------------------

    monopolar_girisTara(&gMono1Cut);

    TEST_ASSERT_TRUE(gCounterCond[0]);
    TEST_ASSERT_EQUAL(1U, gMono1Cut.runtime.op.start);
    TEST_ASSERT_EQUAL(1U, gMono1Cut.runtime.hata);
}

/**
 * @brief Alarm yokken bırakma işlemi gAlarmPlate değişkenine dokunmamalı
 */
void test_monopolar_girisTara_releaseWithoutAlarm_keepsAlarmZero(void) {
// -- Test için hazırlık adımları ------------------------------
    gMono1Cut.runtime.hata = 1U;
    gMono1Cut.runtime.op.start = 1U;
    gCounterDone = true;
// -------------------------------------------------------------

    monopolar_girisTara(&gMono1Cut);

    TEST_ASSERT_EQUAL(ALARM_PLATE_OFF, gAlarmPlate);
}

/**
 * @brief Hata bayrağı kapalıysa kanal kilitli sayılmamalı (bırakma sayacı pasif)
 */
void test_monopolar_girisTara_errorFlagClear_isNotLocked(void) {

    gMono1Cut.runtime.hata = 0U;
    gMono1Cut.runtime.op.start = 1U;

    monopolar_girisTara(&gMono1Cut);

    TEST_ASSERT_FALSE(gCounterCond[0]);
}

/**
 * @brief Hata bayrağı açık ama ne start ne alarm varsa kanal kilitli sayılmamalı
 */
void test_monopolar_girisTara_errorFlagWithoutStartOrAlarm_isNotLocked(void) {

    gMono1Cut.runtime.hata = 1U;
    gMono1Cut.runtime.op.start = 0U;
    gAlarmPlate = ALARM_PLATE_OFF;

    monopolar_girisTara(&gMono1Cut);

    TEST_ASSERT_FALSE(gCounterCond[0]);
}

/**
 * @brief Aktif plate alarmı varken hata bayrağı açık kanal kilitli sayılmalı
 */
void test_monopolar_girisTara_errorFlagWithPlateAlarm_isLocked(void) {

    gMono1Cut.runtime.hata = 1U;
    gMono1Cut.runtime.op.start = 0U;
    gAlarmPlate = ALARM_PLATE_ENABLE;

    monopolar_girisTara(&gMono1Cut);

    TEST_ASSERT_TRUE(gCounterCond[0]);
}


/**
 * @brief Mono1 COAG kendi kalem ve pedal pinlerini okumalı, CUT pedalını/kalemini yok saymalı
 */
void test_monopolar_girisTara_mono1Coag_readsOwnPins(void) {

    gSeciliPedal = PEDAL_MONO1;

    pressPin(MONO1_KALEM_COAG_GPIO_Port, MONO1_KALEM_COAG_Pin);
    monopolar_girisTara(&gMono1Coag);
    TEST_ASSERT_TRUE(gCounterCond[1]);
    releasePin(MONO1_KALEM_COAG_GPIO_Port, MONO1_KALEM_COAG_Pin);

    (void)memset(gCounterCond, 0x00U, sizeof(gCounterCond));
    gCounterDone = false;
    gCounterCalls = 0U;
    pressPin(CIFT_PEDAL_COAG_GPIO_Port, CIFT_PEDAL_COAG_Pin);
    monopolar_girisTara(&gMono1Coag);
    TEST_ASSERT_TRUE(gCounterCond[1]);
    releasePin(CIFT_PEDAL_COAG_GPIO_Port, CIFT_PEDAL_COAG_Pin);

    (void)memset(gCounterCond, 0x00U, sizeof(gCounterCond));
    gCounterDone = false;
    gCounterCalls = 0U;
    pressPin(CIFT_PEDAL_CUT_GPIO_Port, CIFT_PEDAL_CUT_Pin);
    pressPin(MONO1_KALEM_CUT_GPIO_Port, MONO1_KALEM_CUT_Pin);
    monopolar_girisTara(&gMono1Coag);
    TEST_ASSERT_FALSE(gCounterCond[1]);
}

/**
 * @brief Mono2 CUT kendi kalem ve pedal pinlerini ve kendi pedal seçimini kullanmalı
 */
void test_monopolar_girisTara_mono2Cut_readsOwnPins(void) {

    gSeciliPedal = PEDAL_MONO2;

    pressPin(MONO2_KALEM_CUT_GPIO_Port, MONO2_KALEM_CUT_Pin);
    monopolar_girisTara(&gMono2Cut);
    TEST_ASSERT_TRUE(gCounterCond[1]);
    releasePin(MONO2_KALEM_CUT_GPIO_Port, MONO2_KALEM_CUT_Pin);

    (void)memset(gCounterCond, 0x00U, sizeof(gCounterCond));
    gCounterDone = false;
    gCounterCalls = 0U;
    pressPin(CIFT_PEDAL_CUT_GPIO_Port, CIFT_PEDAL_CUT_Pin);
    monopolar_girisTara(&gMono2Cut);
    TEST_ASSERT_TRUE(gCounterCond[1]);

    // Mono1 pedal seçimi Mono2'yi etkilememeli
    (void)memset(gCounterCond, 0x00U, sizeof(gCounterCond));
    gCounterDone = false;
    gCounterCalls = 0U;
    gSeciliPedal = PEDAL_MONO1;
    monopolar_girisTara(&gMono2Cut);
    TEST_ASSERT_FALSE(gCounterCond[1]);
}

/**
 * @brief Mono2 COAG kendi kalem ve pedal pinlerini okumalı
 */
void test_monopolar_girisTara_mono2Coag_readsOwnPins(void) {

    gSeciliPedal = PEDAL_MONO2;

    pressPin(MONO2_KALEM_COAG_GPIO_Port, MONO2_KALEM_COAG_Pin);
    monopolar_girisTara(&gMono2Coag);
    TEST_ASSERT_TRUE(gCounterCond[1]);
    releasePin(MONO2_KALEM_COAG_GPIO_Port, MONO2_KALEM_COAG_Pin);

    (void)memset(gCounterCond, 0x00U, sizeof(gCounterCond));
    gCounterDone = false;
    gCounterCalls = 0U;
    pressPin(CIFT_PEDAL_COAG_GPIO_Port, CIFT_PEDAL_COAG_Pin);
    monopolar_girisTara(&gMono2Coag);
    TEST_ASSERT_TRUE(gCounterCond[1]);
}

/* =========================================================================
 * monopolar_modEtkinMi() testleri
 * ========================================================================= */
/**
* @brief Mod maskeleri REF_203 yapılandırmasındaki mod bitlerini üretmeli
 */
void test_monopolar_modMask_valuesMatchModelConfig(void) {
#if defined (REF_203)

    TEST_ASSERT_EQUAL_HEX32(0x187EU, MONO1_CUT_MASK);   // bit 1-6, 11, 12
    TEST_ASSERT_EQUAL_HEX32(0x181EU, MONO2_CUT_MASK);   // bit 1-4, 11, 12 (endo kapalı)
    TEST_ASSERT_EQUAL_HEX32(0x003EU, MONO1_COAG_MASK);  // bit 1-5
    TEST_ASSERT_EQUAL_HEX32(0x003EU, MONO2_COAG_MASK);  // bit 1-5

#endif /* (REF_203) */
}

/**
* @brief Mono1 CUT'ta tanımlı tüm modlar açık olmalı
 */
void test_monopolar_modEtkinMi_mono1Cut_allDefinedModesEnabled(void) {
#if defined (REF_203)

    TEST_ASSERT_TRUE(monopolar_modEtkinMi(&gMono1Cut, MONOPOLAR_CUTMODE_CUT));
    TEST_ASSERT_TRUE(monopolar_modEtkinMi(&gMono1Cut, MONOPOLAR_CUTMODE_BLEND1));
    TEST_ASSERT_TRUE(monopolar_modEtkinMi(&gMono1Cut, MONOPOLAR_CUTMODE_BLEND2));
    TEST_ASSERT_TRUE(monopolar_modEtkinMi(&gMono1Cut, MONOPOLAR_CUTMODE_BLEND3));
    TEST_ASSERT_TRUE(monopolar_modEtkinMi(&gMono1Cut, MONOPOLAR_CUTMODE_POLYPECTOMY));
    TEST_ASSERT_TRUE(monopolar_modEtkinMi(&gMono1Cut, MONOPOLAR_CUTMODE_PAPILLOTOMES));
    TEST_ASSERT_TRUE(monopolar_modEtkinMi(&gMono1Cut, MONOPOLAR_CUTMODE_RESECTION1));
    TEST_ASSERT_TRUE(monopolar_modEtkinMi(&gMono1Cut, MONOPOLAR_CUTMODE_RESECTION2));

#endif /* (REF_203) */
}

/**
* @brief Mono2 CUT'ta endocut modları kapalı, diğerleri açık olmalı
 */
void test_monopolar_modEtkinMi_mono2Cut_endoModesDisabled(void) {
#if defined (REF_203)

    TEST_ASSERT_TRUE(monopolar_modEtkinMi(&gMono2Cut, MONOPOLAR_CUTMODE_CUT));
    TEST_ASSERT_TRUE(monopolar_modEtkinMi(&gMono2Cut, MONOPOLAR_CUTMODE_BLEND1));
    TEST_ASSERT_TRUE(monopolar_modEtkinMi(&gMono2Cut, MONOPOLAR_CUTMODE_BLEND2));
    TEST_ASSERT_TRUE(monopolar_modEtkinMi(&gMono2Cut, MONOPOLAR_CUTMODE_BLEND3));
    TEST_ASSERT_FALSE(monopolar_modEtkinMi(&gMono2Cut, MONOPOLAR_CUTMODE_POLYPECTOMY));
    TEST_ASSERT_FALSE(monopolar_modEtkinMi(&gMono2Cut, MONOPOLAR_CUTMODE_PAPILLOTOMES));
    TEST_ASSERT_TRUE(monopolar_modEtkinMi(&gMono2Cut, MONOPOLAR_CUTMODE_RESECTION1));
    TEST_ASSERT_TRUE(monopolar_modEtkinMi(&gMono2Cut, MONOPOLAR_CUTMODE_RESECTION2));

#endif /* (REF_203) */
}

/**
* @brief Her iki COAG kanalında tanımlı tüm modlar açık olmalı
 */
void test_monopolar_modEtkinMi_coag_allDefinedModesEnabled(void) {
#if defined (REF_203)

    TEST_ASSERT_TRUE(monopolar_modEtkinMi(&gMono1Coag, MONOPOLAR_COAGMODE_CONTACT));
    TEST_ASSERT_TRUE(monopolar_modEtkinMi(&gMono1Coag, MONOPOLAR_COAGMODE_SPRAY1));
    TEST_ASSERT_TRUE(monopolar_modEtkinMi(&gMono1Coag, MONOPOLAR_COAGMODE_SPRAY2));
    TEST_ASSERT_TRUE(monopolar_modEtkinMi(&gMono1Coag, MONOPOLAR_COAGMODE_SPRAY3));
    TEST_ASSERT_TRUE(monopolar_modEtkinMi(&gMono1Coag, MONOPOLAR_COAGMODE_FULGURATION));

    TEST_ASSERT_TRUE(monopolar_modEtkinMi(&gMono2Coag, MONOPOLAR_COAGMODE_CONTACT));
    TEST_ASSERT_TRUE(monopolar_modEtkinMi(&gMono2Coag, MONOPOLAR_COAGMODE_SPRAY1));
    TEST_ASSERT_TRUE(monopolar_modEtkinMi(&gMono2Coag, MONOPOLAR_COAGMODE_SPRAY2));
    TEST_ASSERT_TRUE(monopolar_modEtkinMi(&gMono2Coag, MONOPOLAR_COAGMODE_SPRAY3));
    TEST_ASSERT_TRUE(monopolar_modEtkinMi(&gMono2Coag, MONOPOLAR_COAGMODE_FULGURATION));

#endif /* (REF_203) */
}

/**
 * @brief Tanımsız mod değerleri (0, boşluklar, 31 sınırı ve 
 *      32 üzerindeki değerler) kapalı sayılmalı
 */
void test_monopolar_modEtkinMi_undefinedModes_returnFalse(void) {
#if defined (REF_203)

    TEST_ASSERT_FALSE(monopolar_modEtkinMi(&gMono1Cut, 0U));
    TEST_ASSERT_FALSE(monopolar_modEtkinMi(&gMono1Cut, 7U));
    TEST_ASSERT_FALSE(monopolar_modEtkinMi(&gMono1Cut, 10U));
    TEST_ASSERT_FALSE(monopolar_modEtkinMi(&gMono1Cut, 13U));
    TEST_ASSERT_FALSE(monopolar_modEtkinMi(&gMono1Cut, 31U));

    TEST_ASSERT_FALSE(monopolar_modEtkinMi(&gMono1Cut, 32U));
    TEST_ASSERT_FALSE(monopolar_modEtkinMi(&gMono1Cut, 33U));
    TEST_ASSERT_FALSE(monopolar_modEtkinMi(&gMono1Cut, UINT32_MAX));

    TEST_ASSERT_FALSE(monopolar_modEtkinMi(&gMono1Coag, 0U));
    TEST_ASSERT_FALSE(monopolar_modEtkinMi(&gMono1Coag, 6U));
    TEST_ASSERT_FALSE(monopolar_modEtkinMi(&gMono1Coag, 31U));

    TEST_ASSERT_FALSE(monopolar_modEtkinMi(&gMono1Coag, 32U));
    TEST_ASSERT_FALSE(monopolar_modEtkinMi(&gMono1Coag, 33U));
    TEST_ASSERT_FALSE(monopolar_modEtkinMi(&gMono1Coag, UINT32_MAX));

#endif /* REF_203 */
}



/* =========================================================================
 * monopolar_polHesap() testleri
 * ========================================================================= */

/**
 * @brief Ofsetli CUT modlarında 16 W altındaki değerden ofset çıkarılmalı
 */
void test_monopolar_polHesap_cutModesWithOffset_subtractsBelow16W(void) {

    ASSERT_POL(&gMono1Cut, MONOPOLAR_CUTMODE_CUT, 10U, 5.0f);
    ASSERT_POL(&gMono1Cut, MONOPOLAR_CUTMODE_CUT, 15U, 10.0f);
    ASSERT_POL(&gMono1Cut, MONOPOLAR_CUTMODE_CUT, 16U, 16.0f);

    ASSERT_POL(&gMono1Cut, MONOPOLAR_CUTMODE_BLEND1, 10U, 5.0f);
    ASSERT_POL(&gMono1Cut, MONOPOLAR_CUTMODE_BLEND1, 16U, 16.0f);

    ASSERT_POL(&gMono1Cut, MONOPOLAR_CUTMODE_RESECTION1, 10U, 6.0f);
    ASSERT_POL(&gMono1Cut, MONOPOLAR_CUTMODE_RESECTION1, 15U, 11.0f);
    ASSERT_POL(&gMono1Cut, MONOPOLAR_CUTMODE_RESECTION1, 16U, 16.0f);

    ASSERT_POL(&gMono1Cut, MONOPOLAR_CUTMODE_RESECTION2, 10U, 6.0f);
    ASSERT_POL(&gMono1Cut, MONOPOLAR_CUTMODE_RESECTION2, 16U, 16.0f);
}

/**
 * @brief Ofseti olmayan CUT modlarında değer aynen geçmeli
 */
void test_monopolar_polHesap_cutModesWithoutOffset_keepsValue(void) {

    ASSERT_POL(&gMono1Cut, MONOPOLAR_CUTMODE_BLEND2, 10U, 10.0f);
    ASSERT_POL(&gMono1Cut, MONOPOLAR_CUTMODE_BLEND3, 10U, 10.0f);
    ASSERT_POL(&gMono1Cut, MONOPOLAR_CUTMODE_POLYPECTOMY, 10U, 10.0f);
    ASSERT_POL(&gMono1Cut, MONOPOLAR_CUTMODE_PAPILLOTOMES, 15U, 15.0f);
}

/**
 * @brief CUT/RESECTION üst sınırları (sınır geçer, sınır+1 kırpılır)
 */
void test_monopolar_polHesap_cutAndResection_upperLimits(void) {

    ASSERT_POL(&gMono1Cut, MONOPOLAR_CUTMODE_CUT, POWER_MAX_LIMIT, POWER_MAX_LIMIT);
    ASSERT_POL(&gMono1Cut, MONOPOLAR_CUTMODE_CUT, POWER_MAX_LIMIT + 1U, POWER_MAX_LIMIT);
    ASSERT_POL(&gMono1Cut, MONOPOLAR_CUTMODE_CUT, POWER_MAX_LIMIT * 1.05, POWER_MAX_LIMIT);

    ASSERT_POL(&gMono1Cut, MONOPOLAR_CUTMODE_RESECTION1, POWER_MONO_CUT_RESECTION1_MAX, POWER_MONO_CUT_RESECTION1_MAX);
    ASSERT_POL(&gMono1Cut, MONOPOLAR_CUTMODE_RESECTION1, POWER_MONO_CUT_RESECTION1_MAX + 1U, POWER_MONO_CUT_RESECTION1_MAX);
    ASSERT_POL(&gMono1Cut, MONOPOLAR_CUTMODE_RESECTION2, POWER_MONO_CUT_RESECTION2_MAX, POWER_MONO_CUT_RESECTION2_MAX);
    ASSERT_POL(&gMono1Cut, MONOPOLAR_CUTMODE_RESECTION2, POWER_MONO_CUT_RESECTION2_MAX + 1U, POWER_MONO_CUT_RESECTION2_MAX);
}

/**
 * @brief BLEND modlarının üst sınırları
 */
void test_monopolar_polHesap_blendModes_upperLimits(void) {

    ASSERT_POL(&gMono1Cut, MONOPOLAR_CUTMODE_BLEND1, POWER_MONO_CUT_BLEND1_MAX, POWER_MONO_CUT_BLEND1_MAX);
    ASSERT_POL(&gMono1Cut, MONOPOLAR_CUTMODE_BLEND1, POWER_MONO_CUT_BLEND1_MAX + 1U, POWER_MONO_CUT_BLEND1_MAX);

    ASSERT_POL(&gMono1Cut, MONOPOLAR_CUTMODE_BLEND2, POWER_MONO_CUT_BLEND2_MAX, POWER_MONO_CUT_BLEND2_MAX);
    ASSERT_POL(&gMono1Cut, MONOPOLAR_CUTMODE_BLEND2, POWER_MONO_CUT_BLEND2_MAX + 1U, POWER_MONO_CUT_BLEND2_MAX);

    ASSERT_POL(&gMono1Cut, MONOPOLAR_CUTMODE_BLEND3, POWER_MONO_CUT_BLEND3_MAX, POWER_MONO_CUT_BLEND3_MAX);
    ASSERT_POL(&gMono1Cut, MONOPOLAR_CUTMODE_BLEND3, POWER_MONO_CUT_BLEND3_MAX + 1U, POWER_MONO_CUT_BLEND3_MAX);
}

/**
 * @brief Endocut modlarının üst sınırları
 */
void test_monopolar_polHesap_endoModes_upperLimits(void) {

    ASSERT_POL(&gMono1Cut, MONOPOLAR_CUTMODE_POLYPECTOMY, POWER_MONO_CUT_POLYPECTOMY_MAX, POWER_MONO_CUT_POLYPECTOMY_MAX);
    ASSERT_POL(&gMono1Cut, MONOPOLAR_CUTMODE_POLYPECTOMY, 351U, 350.0f);

    ASSERT_POL(&gMono1Cut, MONOPOLAR_CUTMODE_PAPILLOTOMES, 150U, 150.0f);
    ASSERT_POL(&gMono1Cut, MONOPOLAR_CUTMODE_PAPILLOTOMES, 151U, 150.0f);
}

/**
 * @brief Tanımsız CUT modunda varsayılan 385 sınırı uygulanmalı
 */
void test_monopolar_polHesap_cutUnknownMode_usesDefaultLimit(void) {

    ASSERT_POL(&gMono1Cut, 42U, 10U, 10.0f);
    ASSERT_POL(&gMono1Cut, 73U, 400U, 385.0f);
}

/**
 * @brief COAG: CONTACT sınırlanmalı (sınır: geçer, sınır+1 kırpılır),
 */
void test_monopolar_polHesap_coagContact_limit120(void) {

    ASSERT_POL(&gMono1Coag, MONOPOLAR_COAGMODE_CONTACT, 10U, 10.0f);
    ASSERT_POL(&gMono1Coag, MONOPOLAR_COAGMODE_CONTACT, POWER_MONO_COAG_CONTACT_MAX, POWER_MONO_COAG_CONTACT_MAX);
    ASSERT_POL(&gMono1Coag, MONOPOLAR_COAGMODE_CONTACT, POWER_MONO_COAG_CONTACT_MAX + 1U, POWER_MONO_COAG_CONTACT_MAX);
}

/**
 * @brief COAG: SPRAY1-3 ve FULGURATION sınırlanmalı
 */
void test_monopolar_polHesap_coagSprayModes_limit100(void) {

    ASSERT_POL(&gMono1Coag, MONOPOLAR_COAGMODE_SPRAY1, POWER_MONO_COAG_SPRAY_MAX, POWER_MONO_COAG_SPRAY_MAX);
    ASSERT_POL(&gMono1Coag, MONOPOLAR_COAGMODE_SPRAY1, POWER_MONO_COAG_SPRAY_MAX + 1U, POWER_MONO_COAG_SPRAY_MAX);
    ASSERT_POL(&gMono1Coag, MONOPOLAR_COAGMODE_SPRAY2, POWER_MONO_COAG_SPRAY_MAX, POWER_MONO_COAG_SPRAY_MAX);
    ASSERT_POL(&gMono1Coag, MONOPOLAR_COAGMODE_SPRAY3, POWER_MONO_COAG_SPRAY_MAX + 1U, POWER_MONO_COAG_SPRAY_MAX);
    ASSERT_POL(&gMono1Coag, MONOPOLAR_COAGMODE_FULGURATION, POWER_MONO_COAG_FULGURATION_MAX, POWER_MONO_COAG_FULGURATION_MAX);
    ASSERT_POL(&gMono1Coag, MONOPOLAR_COAGMODE_FULGURATION, POWER_MONO_COAG_FULGURATION_MAX * 1.05, POWER_MONO_COAG_FULGURATION_MAX);
}

/**
 * @brief COAG'de tanımsız modda varsayılan 120 W sınırı uygulanmalı
 */
void test_monopolar_polHesap_coagUnknownMode_usesDefaultLimit(void) {

    ASSERT_POL(&gMono2Coag, 42U, POWER_MONO_COAG_CONTACT_MAX, POWER_MONO_COAG_CONTACT_MAX);
    ASSERT_POL(&gMono2Coag, 94U, POWER_MONO_COAG_CONTACT_MAX + 1U, POWER_MONO_COAG_CONTACT_MAX);
}

/* =========================================================================
 * monopolar_endoHesap() testleri
 * ========================================================================= */

#if (0 != mono1_cut_polypectomy) || (0 != mono1_cut_papillotomes)

/**
 * @brief POLYPECTOMY: CUT kademesi 1-7 için watt = kademe * POWER_POLYPECTOMY_CUT_MULTIPLIER olmalı
 */
void test_monopolar_endoHesap_polypectomy_cutStageIs50PerStep(void) {
// -- Test için hazırlık adımları ------------------------------
    gMono1Cut.runtime.user_mode = MONOPOLAR_CUTMODE_POLYPECTOMY;
// -------------------------------------------------------------

    gEndoCutKademe = 1U;
    monopolar_endoHesap(&gMono1Cut);
    TEST_ASSERT_TRUE(fabsf((float)(POWER_POLYPECTOMY_CUT_MULTIPLIER) - gEndoCutWattPol) < 0.01f);

    gEndoCutKademe = 4U;
    monopolar_endoHesap(&gMono1Cut);
    TEST_ASSERT_TRUE(fabsf((float)(4 * POWER_POLYPECTOMY_CUT_MULTIPLIER) - gEndoCutWattPol) < 0.01f);

    gEndoCutKademe = 7U;
    monopolar_endoHesap(&gMono1Cut);
    TEST_ASSERT_TRUE(fabsf((float)(7 * POWER_POLYPECTOMY_CUT_MULTIPLIER) - gEndoCutWattPol) < 0.01f);
}

/**
 * @brief PAPILLOTOMES: CUT kademesi 1-7 için watt = kademe * POWER_PAPILLOTOMES_CUT_MULTIPLIER olmalı
 */
void test_monopolar_endoHesap_papillotomes_cutStageIs22PerStep(void) {
// -- Test için hazırlık adımları ------------------------------
    gMono1Cut.runtime.user_mode = MONOPOLAR_CUTMODE_PAPILLOTOMES;
// -------------------------------------------------------------

    gEndoCutKademe = 1U;
    monopolar_endoHesap(&gMono1Cut);
    TEST_ASSERT_TRUE(fabsf((float)(POWER_PAPILLOTOMES_CUT_MULTIPLIER) - gEndoCutWattPol) < 0.01f);

    gEndoCutKademe = 4U;
    monopolar_endoHesap(&gMono1Cut);
    TEST_ASSERT_TRUE(fabsf((float)(4 * POWER_PAPILLOTOMES_CUT_MULTIPLIER) - gEndoCutWattPol) < 0.01f);

    gEndoCutKademe = 7U;
    monopolar_endoHesap(&gMono1Cut);
    TEST_ASSERT_TRUE(fabsf((float)(7 * POWER_PAPILLOTOMES_CUT_MULTIPLIER) - gEndoCutWattPol) < 0.01f);
}

/**
 * @brief CUT kademesi 1-7 aralığı dışındaysa değer değişmemeli
 */
void test_monopolar_endoHesap_cutStageOutOfRange_keepsValue(void) {
// -- Test için hazırlık adımları ------------------------------
    gMono1Cut.runtime.user_mode = MONOPOLAR_CUTMODE_POLYPECTOMY;
// -------------------------------------------------------------

    gEndoCutKademe = 0U;
    monopolar_endoHesap(&gMono1Cut);
    TEST_ASSERT_EQUAL(TEST_VALUE_UNCHANGED, gEndoCutWattPol);

    gEndoCutKademe = 8U;
    monopolar_endoHesap(&gMono1Cut);
    TEST_ASSERT_EQUAL(TEST_VALUE_UNCHANGED, gEndoCutWattPol);

    gEndoCutKademe = 255U;
    monopolar_endoHesap(&gMono1Cut);
    TEST_ASSERT_EQUAL(TEST_VALUE_UNCHANGED, gEndoCutWattPol);
}

/**
 * @brief POLYPECTOMY: COAG kademesi 1-5 için watt = kademe * POWER_POLYPECTOMY_COAG_MULTIPLIER olmalı
 */
void test_monopolar_endoHesap_polypectomy_coagStageIs20PerStep(void) {
// -- Test için hazırlık adımları ------------------------------
    gMono1Coag.runtime.user_mode = MONOPOLAR_CUTMODE_POLYPECTOMY;
// -------------------------------------------------------------

    gEndoCoagKademe = ENDO_COAG_KADEME_MIN;
    monopolar_endoHesap(&gMono1Coag);
    TEST_ASSERT_TRUE(fabsf((float)(POWER_POLYPECTOMY_COAG_MULTIPLIER) - gEndoCoagWattPol) < 0.01f);

    gEndoCoagKademe = (ENDO_COAG_KADEME_MAX - ENDO_COAG_KADEME_MIN) / 2 ;
    monopolar_endoHesap(&gMono1Coag);
    TEST_ASSERT_TRUE(fabsf((float)(((ENDO_COAG_KADEME_MAX - ENDO_COAG_KADEME_MIN) / 2) * POWER_POLYPECTOMY_COAG_MULTIPLIER) - gEndoCoagWattPol) < 0.01f);

    gEndoCoagKademe = ENDO_COAG_KADEME_MAX;
    monopolar_endoHesap(&gMono1Coag);
    TEST_ASSERT_TRUE(fabsf((float)(ENDO_COAG_KADEME_MAX * POWER_POLYPECTOMY_COAG_MULTIPLIER) - gEndoCoagWattPol) < 0.01f);
}

/**
 * @brief PAPILLOTOMES: COAG kademesi 1-5 için watt = kademe * POWER_PAPILLOTOMES_COAG_MULTIPLIER olmalı
 */
void test_monopolar_endoHesap_papillotomes_coagStageIs10PerStep(void) {
// -- Test için hazırlık adımları ------------------------------
    gMono1Coag.runtime.user_mode = MONOPOLAR_CUTMODE_PAPILLOTOMES;
// -------------------------------------------------------------

    gEndoCoagKademe = ENDO_COAG_KADEME_MIN;
    monopolar_endoHesap(&gMono1Coag);
    TEST_ASSERT_TRUE(fabsf((float)(POWER_PAPILLOTOMES_COAG_MULTIPLIER) - gEndoCoagWattPol) < 0.01f);

    gEndoCoagKademe = ENDO_COAG_KADEME_MAX;
    monopolar_endoHesap(&gMono1Coag);
    TEST_ASSERT_TRUE(fabsf((float)(ENDO_COAG_KADEME_MAX * POWER_PAPILLOTOMES_COAG_MULTIPLIER) - gEndoCoagWattPol) < 0.01f);
}

/**
 * @brief COAG kademesi 1-5 aralığı dışındaysa değer değişmemeli
 */
void test_monopolar_endoHesap_coagStageOutOfRange_keepsValue(void) {
// -- Test için hazırlık adımları ------------------------------
    gMono1Cut.runtime.user_mode = MONOPOLAR_CUTMODE_POLYPECTOMY;
// -------------------------------------------------------------

    gEndoCoagKademe = 0U;
    monopolar_endoHesap(&gMono1Cut);
    TEST_ASSERT_EQUAL(TEST_VALUE_UNCHANGED, gEndoCoagWattPol);

    gEndoCoagKademe = 42U;
    monopolar_endoHesap(&gMono1Cut);
    TEST_ASSERT_EQUAL(TEST_VALUE_UNCHANGED, gEndoCoagWattPol);
}

/**
 * @brief Endocut dışı bir modda geçerli kademeler bile watt değerlerini değiştirmemeli
 */
void test_monopolar_endoHesap_nonEndoMode_keepsWattValues(void) {

    gMono1Cut.runtime.user_mode = MONOPOLAR_CUTMODE_CUT;
    gEndoCutKademe = 3U;
    gEndoCoagKademe = 3U;

    monopolar_endoHesap(&gMono1Cut);

    TEST_ASSERT_EQUAL(TEST_VALUE_UNCHANGED, gEndoCutWattPol);
    TEST_ASSERT_EQUAL(TEST_VALUE_UNCHANGED, gEndoCoagWattPol);
}

/**
 * @brief CUT süresi ENDO_CUT_TICKS_MIN-_MAX aralığına kırpılmalı ve tick sayısına aktarılmalı
 */
void test_monopolar_endoHesap_cutDuration_isClampedTo3to5(void) {
// -- Test için hazırlık adımları ------------------------------
    gMono1Cut.runtime.user_mode = MONOPOLAR_CUTMODE_POLYPECTOMY;
// -------------------------------------------------------------

    gEndoCutSure = 0U;
    monopolar_endoHesap(&gMono1Cut);
    TEST_ASSERT_EQUAL_UINT32(ENDO_CUT_TICKS_MIN, gEndoCutSure);
    TEST_ASSERT_EQUAL_UINT32(ENDO_CUT_TICKS_MIN, gEndoCutTicks);

    gEndoCutSure = 2U;
    monopolar_endoHesap(&gMono1Cut);
    TEST_ASSERT_EQUAL_UINT32(ENDO_CUT_TICKS_MIN, gEndoCutSure);
    TEST_ASSERT_EQUAL_UINT32(ENDO_CUT_TICKS_MIN, gEndoCutTicks);

    gEndoCutSure = ENDO_CUT_TICKS_MIN;
    monopolar_endoHesap(&gMono1Cut);
    TEST_ASSERT_EQUAL_UINT32(ENDO_CUT_TICKS_MIN, gEndoCutSure);
    TEST_ASSERT_EQUAL_UINT32(ENDO_CUT_TICKS_MIN, gEndoCutTicks);

    gEndoCutSure = 4U;
    monopolar_endoHesap(&gMono1Cut);
    TEST_ASSERT_EQUAL_UINT32(4U, gEndoCutSure);
    TEST_ASSERT_EQUAL_UINT32(4U, gEndoCutTicks);

    gEndoCutSure = ENDO_CUT_TICKS_MAX;
    monopolar_endoHesap(&gMono1Cut);
    TEST_ASSERT_EQUAL_UINT32(ENDO_CUT_TICKS_MAX, gEndoCutSure);
    TEST_ASSERT_EQUAL_UINT32(ENDO_CUT_TICKS_MAX, gEndoCutTicks);

    gEndoCutSure = ENDO_CUT_TICKS_MAX + 1U;
    monopolar_endoHesap(&gMono1Cut);
    TEST_ASSERT_EQUAL_UINT32(ENDO_CUT_TICKS_MAX, gEndoCutSure);
    TEST_ASSERT_EQUAL_UINT32(ENDO_CUT_TICKS_MAX, gEndoCutTicks);
    
    gEndoCutSure = ENDO_CUT_TICKS_MAX * 51U;
    monopolar_endoHesap(&gMono1Cut);
    TEST_ASSERT_EQUAL_UINT32(ENDO_CUT_TICKS_MAX, gEndoCutSure);
    TEST_ASSERT_EQUAL_UINT32(ENDO_CUT_TICKS_MAX, gEndoCutTicks);
}

/**
 * @brief COAG süresi yalnızca 10-150 aralığında zamanlayıcıya aktarılmalı
 */
void test_monopolar_endoHesap_coagDuration_acceptedOnlyIn10to150(void) {
// -- Test için hazırlık adımları ------------------------------
    gMono1Cut.runtime.user_mode = MONOPOLAR_CUTMODE_POLYPECTOMY;
    gEndoCoagTimer = 0xFFFFU;
// -------------------------------------------------------------

    gEndoCoagSure = ENDO_COAG_TICKS_MIN - 1U;
    monopolar_endoHesap(&gMono1Cut);
    TEST_ASSERT_EQUAL_UINT16(0xFFFFU, gEndoCoagTimer);

    gEndoCoagSure = ENDO_COAG_TICKS_MIN;
    monopolar_endoHesap(&gMono1Cut);
    TEST_ASSERT_EQUAL_UINT16(ENDO_COAG_TICKS_MIN, gEndoCoagTimer);

    gEndoCoagSure = ENDO_COAG_TICKS_MAX;
    monopolar_endoHesap(&gMono1Cut);
    TEST_ASSERT_EQUAL_UINT16(ENDO_COAG_TICKS_MAX, gEndoCoagTimer);

    gEndoCoagSure = ENDO_COAG_TICKS_MAX + 1U;
    monopolar_endoHesap(&gMono1Cut);
    TEST_ASSERT_EQUAL_UINT16(ENDO_COAG_TICKS_MAX, gEndoCoagTimer); // son geçerli değer korunur

    gEndoCoagSure = 0U;
    monopolar_endoHesap(&gMono1Cut);
    TEST_ASSERT_EQUAL_UINT16(ENDO_COAG_TICKS_MAX, gEndoCoagTimer);
}

#endif

/* =========================================================================
 * monopolar_modKontrol() testleri
 * ========================================================================= */

/**
 * @brief Açık modda değişiklik yapılmamalı, false dönmeli
 */
void test_monopolar_modKontrol_enabledMode_isKept(void) {

    gMono1Cut.runtime.user_mode = MONOPOLAR_CUTMODE_PAPILLOTOMES;

    TEST_ASSERT_FALSE(monopolar_modKontrol(&gMono1Cut));
    TEST_ASSERT_EQUAL_UINT32(MONOPOLAR_CUTMODE_PAPILLOTOMES, gMono1Cut.runtime.user_mode);
}

/**
 * @brief Mono2'de kapalı olan endocut modları varsayılan CUT moduna dönmeli
 */
void test_monopolar_modKontrol_mono2DisabledEndoMode_fallsBackToCut(void) {

    gMono2Cut.runtime.user_mode = MONOPOLAR_CUTMODE_POLYPECTOMY;
    TEST_ASSERT_TRUE(monopolar_modKontrol(&gMono2Cut)); // varsayılan atandı
    TEST_ASSERT_EQUAL_UINT32(MONOPOLAR_CUTMODE_CUT, gMono2Cut.runtime.user_mode);

    gMono2Cut.runtime.user_mode = MONOPOLAR_CUTMODE_PAPILLOTOMES;
    TEST_ASSERT_TRUE(monopolar_modKontrol(&gMono2Cut)); // varsayılan atandı
    TEST_ASSERT_EQUAL_UINT32(MONOPOLAR_CUTMODE_CUT, gMono2Cut.runtime.user_mode);
}

/**
 * @brief Tanımsız mod değerleri (ekrandan bozuk veri gelmesi) varsayılan moda dönmeli
 */
void test_monopolar_modKontrol_undefinedMode_fallsBackToDefault(void) {

    gMono1Cut.runtime.user_mode = 0U;
    TEST_ASSERT_TRUE(monopolar_modKontrol(&gMono1Cut));
    TEST_ASSERT_EQUAL_UINT32(MONOPOLAR_CUTMODE_CUT, gMono1Cut.runtime.user_mode);

    gMono2Coag.runtime.user_mode = 30U;
    TEST_ASSERT_TRUE(monopolar_modKontrol(&gMono2Coag));
    TEST_ASSERT_EQUAL_UINT32(MONOPOLAR_COAGMODE_CONTACT, gMono2Coag.runtime.user_mode);
}

/* =========================================================================
 * monopolar_yonetCut() testleri
 * ========================================================================= */

/**
 * @brief Start kapalı ve kanal BOSTA iken hiçbir işlem yapılmamalı
 */
void test_monopolar_yonetCut_startClearAndIdle_doesNothing(void) {

    monopolar_yonetCut(&gMono1Cut);
    TEST_ASSERT_EQUAL_INT(MONOPOLAR_DURUM_BOSTA, gMono1Cut.runtime.durum);
}

/**
 * @brief CUT, RESECTION1 ve RESECTION2 modları CUT fonksiyonuna yönlenmeli
 */
void test_monopolar_yonetCut_cutAndResectionModes_useCutCut(void) {
// -- Test için hazırlık adımları ------------------------------
    gMono1Cut.runtime.op.start = 1U;
    gMono1Cut.runtime.pol = 50.0f;
// -------------------------------------------------------------

    monopolar_yonetCut(&gMono1Cut);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 75.1f, gDacVal);

    resetHandle(&gMono1Cut, MONOPOLAR_CUTMODE_RESECTION1, 50.0f);
    gMono1Cut.runtime.op.start = 1U;
    gCcrAtStart = 0U;
    monopolar_yonetCut(&gMono1Cut);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 75.1f, gDacVal);

    resetHandle(&gMono1Cut, MONOPOLAR_CUTMODE_RESECTION2, 50.0f);
    gMono1Cut.runtime.op.start = 1U;
    gCcrAtStart = 0U;
    monopolar_yonetCut(&gMono1Cut);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 75.1f, gDacVal);
}

/**
 * @brief BLEND1/2/3 modları kendi PWM değerleriyle başlatılmalı
 */
void test_monopolar_yonetCut_blendModes_dispatchToOwnFunctions(void) {

    resetHandle(&gMono1Cut, MONOPOLAR_CUTMODE_BLEND1, 50.0f);
    gMono1Cut.runtime.op.start = 1U;
    gCcrAtStart = 0U;
    monopolar_yonetCut(&gMono1Cut);
    TEST_ASSERT_EQUAL_UINT32(212U, gCcrAtStart);

    resetHandle(&gMono1Cut, MONOPOLAR_CUTMODE_BLEND2, 50.0f);
    gMono1Cut.runtime.op.start = 1U;
    gCcrAtStart = 0U;
    monopolar_yonetCut(&gMono1Cut);
    TEST_ASSERT_EQUAL_UINT32(160U, gCcrAtStart);

    resetHandle(&gMono1Cut, MONOPOLAR_CUTMODE_BLEND3, 50.0f);
    gMono1Cut.runtime.op.start = 1U;
    gCcrAtStart = 0U;
    monopolar_yonetCut(&gMono1Cut);
    TEST_ASSERT_EQUAL_UINT32(127U, gCcrAtStart);
}

/**
 * @brief POLYPECTOMY ve PAPILLOTOMES modları endocut başlatmalı
 */
void test_monopolar_yonetCut_endoModes_dispatchToCutEndo(void) {

    resetHandle(&gMono1Cut, MONOPOLAR_CUTMODE_POLYPECTOMY, 50.0f);
    gMono1Cut.runtime.op.start = 1U;
    monopolar_yonetCut(&gMono1Cut);
    TEST_ASSERT_EQUAL_PTR(&gMono1Cut, gEndoMutex);

    gEndoMutex = NULL;
    resetHandle(&gMono1Cut, MONOPOLAR_CUTMODE_PAPILLOTOMES, 50.0f);
    gMono1Cut.runtime.op.start = 1U;
    monopolar_yonetCut(&gMono1Cut);
    TEST_ASSERT_EQUAL_PTR(&gMono1Cut, gEndoMutex);
}

/**
 * @brief Kanalda kapalı olan mod (Mono2 POLYPECTOMY) çalıştırılmamalı
 */
void test_monopolar_yonetCut_disabledMode_isNotExecuted(void) {

    resetHandle(&gMono2Cut, MONOPOLAR_CUTMODE_POLYPECTOMY, 50.0f);
    gMono2Cut.runtime.op.start = 1U;

    monopolar_yonetCut(&gMono2Cut);
    TEST_ASSERT_EQUAL_INT(MONOPOLAR_DURUM_BOSTA, gMono2Cut.runtime.durum);
    TEST_ASSERT_NULL(gEndoMutex);
}

/**
 * @brief Tanımsız mod çalıştırılmamalı
 */
void test_monopolar_yonetCut_undefinedMode_isNotExecuted(void) {

    resetHandle(&gMono1Cut, 30U, 50.0f);
    gMono1Cut.runtime.op.start = 1U;

    monopolar_yonetCut(&gMono1Cut);

    TEST_ASSERT_EQUAL_INT(MONOPOLAR_DURUM_BOSTA, gMono1Cut.runtime.durum);
}

/**
 * @brief Start düşünce aktif CUT kanalı durdurulmalı
 */
void test_monopolar_yonetCut_startCleared_stopsActiveChannel(void) {

    gMono1Cut.runtime.durum = MONOPOLAR_DURUM_AKTIF;
    gMono1Cut.runtime.op.start = 0U;

    monopolar_yonetCut(&gMono1Cut);

    TEST_ASSERT_EQUAL_INT(MONOPOLAR_DURUM_BOSTA, gMono1Cut.runtime.durum);
}

/**
 * @brief Power supply değeri yenilenmediyse (gPwrYeni = false) koruma bayrakları setlenmemeli
 */
void test_monopolar_yonetCut_powerCheck_notNew_keepsFlagsClear(void) {
// -- Test için hazırlık adımları ------------------------------
    prepareCutActive(&gMono1Cut, 100.0f, 0U);
    gMono1Cut.runtime.user_watt = 100U;
    gPwrYeni = false;
    gHighVolt = 0U;
// -------------------------------------------------------------

    monopolar_yonetCut(&gMono1Cut);

    TEST_ASSERT_EQUAL(0U, gPwrKoruma);
    TEST_ASSERT_EQUAL(0U, gMonoPwrKoruma);
}

/**
 * @brief gHighVolt sınır değerleri
 */
void test_monopolar_yonetCut_powerCheck_supplyThresholds(void) {
// -- Test için hazırlık adımları ------------------------------
    prepareCutActive(&gMono1Cut, 100.0f, 0U);
    gMono1Cut.runtime.user_watt = 100U;
    gPwrYeni = true;
// -------------------------------------------------------------

    gHighVolt = 2U;
    monopolar_yonetCut(&gMono1Cut);
    TEST_ASSERT_EQUAL(1U, gPwrKoruma);
    TEST_ASSERT_EQUAL(1U, gMonoPwrKoruma);

    gPwrKoruma = 0U;
    gMonoPwrKoruma = 0U;
    gHighVolt = 3U;
    monopolar_yonetCut(&gMono1Cut);
    TEST_ASSERT_EQUAL(0U, gPwrKoruma);
    TEST_ASSERT_EQUAL(1U, gMonoPwrKoruma);

    gMonoPwrKoruma = 0U;
    gHighVolt = 199U;
    monopolar_yonetCut(&gMono1Cut);
    TEST_ASSERT_EQUAL(1U, gMonoPwrKoruma);

    gMonoPwrKoruma = 0U;
    gHighVolt = 200U;
    monopolar_yonetCut(&gMono1Cut);
    TEST_ASSERT_EQUAL(0U, gMonoPwrKoruma);
}

/**
 * @brief gMonoPwrKoruma yalnızca 10 ile 45 ve 50 ile 400 watt aralıklarında setlenmeli
 */
void test_monopolar_yonetCut_powerCheck_wattRangeForMonoPwrKoruma(void) {
// -- Test için hazırlık adımları ------------------------------
    prepareCutActive(&gMono1Cut, 100.0f, 0U);
    gPwrYeni = true;
    gHighVolt = 0U;
// -------------------------------------------------------------

    gMono1Cut.runtime.user_watt = 9U;
    monopolar_yonetCut(&gMono1Cut);
    TEST_ASSERT_EQUAL(0U, gMonoPwrKoruma);

    gMono1Cut.runtime.user_watt = 10U;
    monopolar_yonetCut(&gMono1Cut);
    TEST_ASSERT_EQUAL(1U, gMonoPwrKoruma);

    gMonoPwrKoruma = 0U;
    gMono1Cut.runtime.user_watt = 45U;
    monopolar_yonetCut(&gMono1Cut);
    TEST_ASSERT_EQUAL(1U, gMonoPwrKoruma);

    gMonoPwrKoruma = 0U;
    gMono1Cut.runtime.user_watt = 46U;
    monopolar_yonetCut(&gMono1Cut);
    TEST_ASSERT_EQUAL(0U, gMonoPwrKoruma);

    gMono1Cut.runtime.user_watt = 49U;
    monopolar_yonetCut(&gMono1Cut);
    TEST_ASSERT_EQUAL(0U, gMonoPwrKoruma);

    gMono1Cut.runtime.user_watt = 50U;
    monopolar_yonetCut(&gMono1Cut);
    TEST_ASSERT_EQUAL(1U, gMonoPwrKoruma);

    gMonoPwrKoruma = 0U;
    gMono1Cut.runtime.user_watt = 400U;
    monopolar_yonetCut(&gMono1Cut);
    TEST_ASSERT_EQUAL(1U, gMonoPwrKoruma);

    gMonoPwrKoruma = 0U;
    gMono1Cut.runtime.user_watt = 401U;
    monopolar_yonetCut(&gMono1Cut);
    TEST_ASSERT_EQUAL(0U, gMonoPwrKoruma);
}

/**
 * @brief Çalıştırılmayan (kapalı) modda güç kaynağı denetimi yapılmamalı
 */
void test_monopolar_yonetCut_powerCheck_modeNotExecuted_isSkipped(void) {
// -- Test için hazırlık adımları ------------------------------
    resetHandle(&gMono2Cut, MONOPOLAR_CUTMODE_POLYPECTOMY, 100.0f);
    gMono2Cut.runtime.op.start = 1U;
    gMono2Cut.runtime.user_watt = 100U;
    gPwrYeni = true;
    gHighVolt = 0U;
// -------------------------------------------------------------

    monopolar_yonetCut(&gMono2Cut);

    TEST_ASSERT_EQUAL(0U, gPwrKoruma);
    TEST_ASSERT_EQUAL(0U, gMonoPwrKoruma);
}

/**
 * @brief Yapılandırma maskesi açık ama switch'te karşılığı olmayan CUT modu çalıştırılmamalı.
 *        Gerçek yapılandırmada ulaşılamaz, bu yüzden maskesi değiştirilmiş bir yapılandırma kopyası kullanılır
 */
void test_monopolar_yonetCut_enabledButUnhandledMode_isNotExecuted(void) {
// -- Test için hazırlık adımları ------------------------------
    Monopolar_Config_t cfg = gMono1CutCfg;
    Monopolar_Handle_t monoTest;
    (void)memset(&monoTest, 0x00U, sizeof(monoTest));
    monoTest.pCfg = &cfg;

    cfg.etkin_maske |= (1UL << 17U);
    monoTest.runtime.user_mode = 17U;
    monoTest.runtime.op.start = 1U;
// -------------------------------------------------------------

    monopolar_yonetCut(&monoTest);

    TEST_ASSERT_EQUAL_INT(MONOPOLAR_DURUM_BOSTA, monoTest.runtime.durum);
}

/* =========================================================================
 * monopolar_cutCut() testleri
 * ========================================================================= */

/**
 * @brief Boştaki CUT başlatılmalı
 */
void test_monopolar_cutCut_idle_startsOutputAndAppliesDac(void) {
// -- Test için hazırlık adımları ------------------------------
    gMono1Cut.runtime.pol = 50.0f;
// -------------------------------------------------------------

    monopolar_cutCut(&gMono1Cut);

    TEST_ASSERT_FLOAT_WITHIN(0.001f, 75.1f, gDacVal);
    TEST_ASSERT_EQUAL(0U, gMono1Cut.runtime.yuz_start);
    TEST_ASSERT_EQUAL_INT(MONOPOLAR_DURUM_AKTIF, gMono1Cut.runtime.durum);
}

/**
 * @brief pol = 100 - 1: yuz_start kapalı kalmalı, DAC kırpılmadan hesaplanmalı
 */
void test_monopolar_cutCut_polBelow100_keepsYuzStartClear(void) {

    gMono1Cut.runtime.pol = 99.0f;

    monopolar_cutCut(&gMono1Cut);

    TEST_ASSERT_FLOAT_WITHIN(0.001f, 112.2176, gDacVal);
    TEST_ASSERT_EQUAL(0U, gMono1Cut.runtime.yuz_start);
}

/**
 * @brief pol >= 100 iken yuz_start setlenmeli ve DAC formülü 100 wata kırpılarak hesaplanmalı
 */
void test_monopolar_cutCut_polAtOrAbove100_clampsDacAndSetsYuzStart(void) {

    gMono1Cut.runtime.pol = 100.0f;
    monopolar_cutCut(&gMono1Cut);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 112.9f, gDacVal);
    TEST_ASSERT_EQUAL(1U, gMono1Cut.runtime.yuz_start);

    resetHandle(&gMono1Cut, MONOPOLAR_CUTMODE_CUT, 250.0f);
    monopolar_cutCut(&gMono1Cut);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 112.9f, gDacVal);
    TEST_ASSERT_EQUAL(1U, gMono1Cut.runtime.yuz_start);
}

/**
 * @brief Plate aşırı dirençteyken çıkış başlatılmamalı
 */
void test_monopolar_cutCut_plateOverresistance_doesNotStart(void) {

    gPlate100Overresistance = 1U;

    monopolar_cutCut(&gMono1Cut);
    TEST_ASSERT_EQUAL_INT(MONOPOLAR_DURUM_BOSTA, gMono1Cut.runtime.durum);
}

/**
 * @brief Sahiplik alınamazsa DAC uygulanmamalı, kanal BOSTA kalmalı ve start temizlenmeli
 */
void test_monopolar_cutCut_ownershipDenied_doesNotApplyDac(void) {
// -- Test için hazırlık adımları ------------------------------
    gOwnResult = GENX_ERROR;
    gMono1Cut.runtime.op.start = 1U;
// -------------------------------------------------------------

    monopolar_cutCut(&gMono1Cut);

    TEST_ASSERT_EQUAL_INT(MONOPOLAR_DURUM_BOSTA, gMono1Cut.runtime.durum);
    TEST_ASSERT_EQUAL(0U, gMono1Cut.runtime.op.start);
}

/**
 * @brief Aktifken çıkış gücü 100 ms dolmadan sample edilmeli
 */
void test_monopolar_cutCut_active_samplingBoundary99and100ms(void) {
// -- Test için hazırlık adımları ------------------------------
    prepareCutActive(&gMono1Cut, 100.0f, TEST_ADC_MAX);
    gFakeTickMs = 99U;
// -------------------------------------------------------------

    monopolar_cutCut(&gMono1Cut);
    TEST_ASSERT_EQUAL(0U, gMono1Koruma);
    TEST_ASSERT_EQUAL_UINT32(0U, gMono1Cut.runtime.guc_tick);

    gFakeTickMs = 100U;
    monopolar_cutCut(&gMono1Cut);
    TEST_ASSERT_EQUAL(1U, gMono1Koruma);
    TEST_ASSERT_EQUAL_UINT32(100U, gMono1Cut.runtime.guc_tick);
}

/**
 * @brief Start bayrağı 1 değilse çıkış gücü sample edilmemeli
 */
void test_monopolar_cutCut_active_soundFlagNotOne_doesNotSample(void) {
// -- Test için hazırlık adımları ------------------------------
    prepareCutActive(&gMono1Cut, 100.0f, TEST_ADC_MAX);
// -------------------------------------------------------------

    gMono1Cut.runtime.op.start = 0U;
    monopolar_cutCut(&gMono1Cut);
    TEST_ASSERT_EQUAL(0U, gMono1Koruma);

    gMono1Cut.runtime.op.start = 1U;
    monopolar_cutCut(&gMono1Cut);
    TEST_ASSERT_EQUAL(1U, gMono1Koruma);
}

/**
 * @brief Çıkış gücü 70'in üzerine çıkınca yuz_start kalkmalı ve DAC yeni formülle yeniden uygulanmalı
 */
void test_monopolar_cutCut_active_powerAbove70_releasesYuzStartAndReappliesDac(void) {
// -- Test için hazırlık adımları ------------------------------
    prepareCutActive(&gMono1Cut, 150.0f, 71U);
    gMono1Cut.runtime.yuz_start = 1U;
// -------------------------------------------------------------

    monopolar_cutCut(&gMono1Cut);

    TEST_ASSERT_EQUAL(0U, gMono1Cut.runtime.yuz_start);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 141.1625f, gDacVal);
}

/**
 * @brief Çıkış gücü 70 ve altındaysa yuz_start korunmalı, DAC değişmemeli
 */
void test_monopolar_cutCut_active_powerAtOrBelow70_keepsYuzStart(void) {
// -- Test için hazırlık adımları ------------------------------
    prepareCutActive(&gMono1Cut, 150.0f, 70U);
    gMono1Cut.runtime.yuz_start = 1U;
// -------------------------------------------------------------

    monopolar_cutCut(&gMono1Cut);

    TEST_ASSERT_EQUAL(1U, gMono1Cut.runtime.yuz_start);
}

/**
 * @brief Koruma eşiği pol = 100'de (2241) hata vermemeli, 2242 hata vermeli
 */
void test_monopolar_cutCut_active_protectionThresholdAtPol100(void) {
// -- Test için hazırlık adımları ------------------------------
    prepareCutActive(&gMono1Cut, 100.0f, 2241U);
// -------------------------------------------------------------

    monopolar_cutCut(&gMono1Cut);
    TEST_ASSERT_EQUAL(0U, gMono1Koruma);

    gAdc1DmaBuff[ADC_CH_MONO_PWR] = 2242U;
    advanceSample();
    monopolar_cutCut(&gMono1Cut);
    TEST_ASSERT_EQUAL(1U, gMono1Koruma);
}

/**
 * @brief pol < 50 iken koruma denetlenmemeli
 */
void test_monopolar_cutCut_active_protectionOnlyFromPol50(void) {
// -- Test için hazırlık adımları ------------------------------
    prepareCutActive(&gMono1Cut, 49.0f, TEST_ADC_MAX);
// -------------------------------------------------------------

    monopolar_cutCut(&gMono1Cut);
    TEST_ASSERT_EQUAL(0U, gMono1Koruma);

    gMono1Cut.runtime.pol = 50.0f;
    advanceSample();
    monopolar_cutCut(&gMono1Cut);
    TEST_ASSERT_EQUAL(1U, gMono1Koruma);
}

/**
 * @brief Koruma hatası kanalın kendi bayrağına yazılmalı
 */
void test_monopolar_cutCut_active_errorFlagBelongsToOwnChannel(void) {

    prepareCutActive(&gMono2Cut, 100.0f, TEST_ADC_MAX);

    monopolar_cutCut(&gMono2Cut);

    TEST_ASSERT_EQUAL(1U, gMono2Koruma);
    TEST_ASSERT_EQUAL(0U, gMono1Koruma);
}

/* =========================================================================
 * monopolar_cutBlend1/2/3() testleri
 * ========================================================================= */

/**
 * @brief BLEND1 başlatma
 */
void test_monopolar_cutBlend1_start_setsPwmDacAndYuzStart(void) {
// -- Test için hazırlık adımları ------------------------------
    gMono1Cut.runtime.user_mode = MONOPOLAR_CUTMODE_BLEND1;
    gMono1Cut.runtime.pol = 100.0f;
// -------------------------------------------------------------

    monopolar_cutBlend1(&gMono1Cut);
    TEST_ASSERT_EQUAL_UINT32(212U, gCcrAtStart); // %80
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 147.29f, gDacVal);
    TEST_ASSERT_EQUAL(1U, gMono1Cut.runtime.yuz_start);
    TEST_ASSERT_EQUAL_INT(MONOPOLAR_DURUM_AKTIF, gMono1Cut.runtime.durum);
}

/**
 * @brief BLEND1 aşırı dirençte ve sahiplik hatasında başlamaz
 */
void test_monopolar_cutBlend1_start_belowAndBlockedCases(void) {

    gMono1Cut.runtime.user_mode = MONOPOLAR_CUTMODE_BLEND1;
    gMono1Cut.runtime.pol = 50.0f;
    monopolar_cutBlend1(&gMono1Cut);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 100.17f, gDacVal);
    TEST_ASSERT_EQUAL(0U, gMono1Cut.runtime.yuz_start);

    resetHandle(&gMono1Cut, MONOPOLAR_CUTMODE_BLEND1, 50.0f);
    gDacVal = 0.0f;
    gPlate100Overresistance = 1U;
    monopolar_cutBlend1(&gMono1Cut);

    gPlate100Overresistance = 0U;
    gOwnResult = GENX_ERROR;
    monopolar_cutBlend1(&gMono1Cut);
    TEST_ASSERT_EQUAL_INT(MONOPOLAR_DURUM_BOSTA, gMono1Cut.runtime.durum);
}

/**
 * @brief BLEND1 aktif iken yuz_start eşiği (120'de korunur, 121'de kalkar)
 */
void test_monopolar_cutBlend1_active_yuzStartThreshold(void) {
// -- Test için hazırlık adımları ------------------------------
    prepareCutActive(&gMono1Cut, 150.0f, 120U);
    gMono1Cut.runtime.yuz_start = 1U;
// -------------------------------------------------------------

    monopolar_cutBlend1(&gMono1Cut);
    TEST_ASSERT_EQUAL(1U, gMono1Cut.runtime.yuz_start);

    gAdc1DmaBuff[ADC_CH_MONO_PWR] = 121U;
    advanceSample();
    monopolar_cutBlend1(&gMono1Cut);
    TEST_ASSERT_EQUAL(0U, gMono1Cut.runtime.yuz_start);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 181.81f, gDacVal);
}

/**
 * @brief BLEND1 koruma (29'da yok, 30'da var)
 */
void test_monopolar_cutBlend1_active_protectionThresholds(void) {
// -- Test için hazırlık adımları ------------------------------
    prepareCutActive(&gMono1Cut, 100.0f, 2184U);
// -------------------------------------------------------------

    monopolar_cutBlend1(&gMono1Cut);
    TEST_ASSERT_EQUAL(0U, gMono1Koruma);

    gAdc1DmaBuff[ADC_CH_MONO_PWR] = 2185U;
    advanceSample();
    monopolar_cutBlend1(&gMono1Cut);
    TEST_ASSERT_EQUAL(1U, gMono1Koruma);

    gMono1Koruma = 0U;
    gMono1Cut.runtime.pol = 29.0f;
    gAdc1DmaBuff[ADC_CH_MONO_PWR] = TEST_ADC_MAX;
    advanceSample();
    monopolar_cutBlend1(&gMono1Cut);
    TEST_ASSERT_EQUAL(0U, gMono1Koruma);

    gMono1Cut.runtime.pol = 30.0f;
    advanceSample();
    monopolar_cutBlend1(&gMono1Cut);
    TEST_ASSERT_EQUAL(1U, gMono1Koruma);
}

/**
 * @brief 99 ms'de ve start bayrağı 1 değilken sample edilmemeli,
 *        100 ms ve start bayrağı 1 iken sample edilmeli
 */
void test_monopolar_cutBlend1_active_samplingGate(void) {
// -- Test için hazırlık adımları ------------------------------
    prepareCutActive(&gMono1Cut, 100.0f, TEST_ADC_MAX);
    gFakeTickMs = 99U;
// -------------------------------------------------------------

    monopolar_cutBlend1(&gMono1Cut);
    TEST_ASSERT_EQUAL(0U, gMono1Koruma);
    TEST_ASSERT_EQUAL_UINT32(0U, gMono1Cut.runtime.guc_tick);

    gFakeTickMs = TEST_SAMPLE_PERIOD_MS;
    gMono1Cut.runtime.op.start = 0U;
    monopolar_cutBlend1(&gMono1Cut);
    TEST_ASSERT_EQUAL(0U, gMono1Koruma);

    gMono1Cut.runtime.op.start = 1U;
    monopolar_cutBlend1(&gMono1Cut);
    TEST_ASSERT_EQUAL(1U, gMono1Koruma);
    TEST_ASSERT_EQUAL_UINT32(TEST_SAMPLE_PERIOD_MS, gMono1Cut.runtime.guc_tick);
}

/**
 * @brief CCR1=160, pol=100 -> DAC 165.32, yuz_start setlenir
 */
void test_monopolar_cutBlend2_start_setsPwmDacAndYuzStart(void) {
// -- Test için hazırlık adımları ------------------------------
    gMono1Cut.runtime.user_mode = MONOPOLAR_CUTMODE_BLEND2;
    gMono1Cut.runtime.pol = 100.0f;
// -------------------------------------------------------------

    monopolar_cutBlend2(&gMono1Cut);
    TEST_ASSERT_EQUAL_UINT32(160U, gCcrAtStart);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 165.32f, gDacVal);
    TEST_ASSERT_EQUAL(1U, gMono1Cut.runtime.yuz_start);
    TEST_ASSERT_EQUAL_INT(MONOPOLAR_DURUM_AKTIF, gMono1Cut.runtime.durum);
}

/**
 * @brief Aşırı dirençte ve sahiplik hatasında başlamaz
 */
void test_monopolar_cutBlend2_start_belowAndBlockedCases(void) {

    gMono1Cut.runtime.user_mode = MONOPOLAR_CUTMODE_BLEND2;
    gMono1Cut.runtime.pol = 50.0f;
    monopolar_cutBlend2(&gMono1Cut);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 111.5475f, gDacVal);
    TEST_ASSERT_EQUAL(0U, gMono1Cut.runtime.yuz_start);

    resetHandle(&gMono1Cut, MONOPOLAR_CUTMODE_BLEND2, 50.0f);
    gDacVal = 0.0f;
    gPlate100Overresistance = 1U;
    monopolar_cutBlend2(&gMono1Cut);

    gPlate100Overresistance = 0U;
    gOwnResult = GENX_ERROR;
    monopolar_cutBlend2(&gMono1Cut);
    TEST_ASSERT_EQUAL_INT(MONOPOLAR_DURUM_BOSTA, gMono1Cut.runtime.durum);
}

/**
 * @brief BLEND2 aktif: yuz_start eşiği (130'da korunur, 131'da kalkar )
 */
void test_monopolar_cutBlend2_active_yuzStartThreshold(void) {
// -- Test için hazırlık adımları ------------------------------
    prepareCutActive(&gMono1Cut, 150.0f, 130U);
    gMono1Cut.runtime.yuz_start = 1U;
// -------------------------------------------------------------

    monopolar_cutBlend2(&gMono1Cut);
    TEST_ASSERT_EQUAL(1U, gMono1Cut.runtime.yuz_start);

    gAdc1DmaBuff[ADC_CH_MONO_PWR] = 131U;
    advanceSample();
    monopolar_cutBlend2(&gMono1Cut);
    TEST_ASSERT_EQUAL(0U, gMono1Cut.runtime.yuz_start);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 207.2925f, gDacVal);
}

/**
 * @brief BLEND2 koruma: pol >= 30 şartı (29'da yok, 30'da var)
 */
void test_monopolar_cutBlend2_active_protectionThresholds(void) {
// -- Test için hazırlık adımları ------------------------------
    prepareCutActive(&gMono1Cut, 100.0f, 2088U);
// -------------------------------------------------------------

    monopolar_cutBlend2(&gMono1Cut);
    TEST_ASSERT_EQUAL(0U, gMono1Koruma);

    gAdc1DmaBuff[ADC_CH_MONO_PWR] = 2089U;
    advanceSample();
    monopolar_cutBlend2(&gMono1Cut);
    TEST_ASSERT_EQUAL(1U, gMono1Koruma);

    gMono1Koruma = 0U;
    gMono1Cut.runtime.pol = 29.0f;
    gAdc1DmaBuff[ADC_CH_MONO_PWR] = TEST_ADC_MAX;
    advanceSample();
    monopolar_cutBlend2(&gMono1Cut);
    TEST_ASSERT_EQUAL(0U, gMono1Koruma);

    gMono1Cut.runtime.pol = 30.0f;
    advanceSample();
    monopolar_cutBlend2(&gMono1Cut);
    TEST_ASSERT_EQUAL(1U, gMono1Koruma);
}

/**
 * @brief BLEND2 aktif çıkış gücü sampling kapısı 
 */
void test_monopolar_cutBlend2_active_samplingGate(void) {
// -- Test için hazırlık adımları ------------------------------
    prepareCutActive(&gMono1Cut, 100.0f, TEST_ADC_MAX);
    gFakeTickMs = 99U;
// -------------------------------------------------------------

    monopolar_cutBlend2(&gMono1Cut);
    TEST_ASSERT_EQUAL(0U, gMono1Koruma);
    TEST_ASSERT_EQUAL_UINT32(0U, gMono1Cut.runtime.guc_tick);

    gFakeTickMs = TEST_SAMPLE_PERIOD_MS;
    gMono1Cut.runtime.op.start = 0U;
    monopolar_cutBlend2(&gMono1Cut);
    TEST_ASSERT_EQUAL(0U, gMono1Koruma);

    gMono1Cut.runtime.op.start = 1U;
    monopolar_cutBlend2(&gMono1Cut);
    TEST_ASSERT_EQUAL(1U, gMono1Koruma);
    TEST_ASSERT_EQUAL_UINT32(TEST_SAMPLE_PERIOD_MS, gMono1Cut.runtime.guc_tick);
}

/**
 * @brief CCR1=127, pol=100 -> DAC 197.125, yuz_start setlenir
 */
void test_monopolar_cutBlend3_start_setsPwmDacAndYuzStart(void) {
// -- Test için hazırlık adımları ------------------------------
    gMono1Cut.runtime.user_mode = MONOPOLAR_CUTMODE_BLEND3;
    gMono1Cut.runtime.pol = 100.0f;
// -------------------------------------------------------------

    monopolar_cutBlend3(&gMono1Cut);
    TEST_ASSERT_EQUAL_UINT32(127U, gCcrAtStart);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 197.125f, gDacVal);
    TEST_ASSERT_EQUAL(1U, gMono1Cut.runtime.yuz_start);
    TEST_ASSERT_EQUAL_INT(MONOPOLAR_DURUM_AKTIF, gMono1Cut.runtime.durum);
}

/**
 * @brief Aşırı dirençte ve sahiplik hatasında başlamaz
 */
void test_monopolar_cutBlend3_start_belowAndBlockedCases(void) {

    gMono1Cut.runtime.user_mode = MONOPOLAR_CUTMODE_BLEND3;
    gMono1Cut.runtime.pol = 50.0f;
    monopolar_cutBlend3(&gMono1Cut);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 134.365f, gDacVal);
    TEST_ASSERT_EQUAL(0U, gMono1Cut.runtime.yuz_start);

    resetHandle(&gMono1Cut, MONOPOLAR_CUTMODE_BLEND3, 50.0f);
    gDacVal = 0.0f;
    gPlate100Overresistance = 1U;
    monopolar_cutBlend3(&gMono1Cut);

    gPlate100Overresistance = 0U;
    gOwnResult = GENX_ERROR;
    monopolar_cutBlend3(&gMono1Cut);
    TEST_ASSERT_EQUAL_INT(MONOPOLAR_DURUM_BOSTA, gMono1Cut.runtime.durum);
}

/**
 * @brief BLEND3 aktif yuz_start eşiği (130'da korunur, 131'da kalkar)
 */
void test_monopolar_cutBlend3_active_yuzStartThreshold(void) {
// -- Test için hazırlık adımları ------------------------------
    prepareCutActive(&gMono1Cut, 150.0f, 130U);
    gMono1Cut.runtime.yuz_start = 1U;
// -------------------------------------------------------------

    monopolar_cutBlend3(&gMono1Cut);
    TEST_ASSERT_EQUAL(1U, gMono1Cut.runtime.yuz_start);

    gAdc1DmaBuff[ADC_CH_MONO_PWR] = 131U;
    advanceSample();
    monopolar_cutBlend3(&gMono1Cut);
    TEST_ASSERT_EQUAL(0U, gMono1Cut.runtime.yuz_start);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 250.885f, gDacVal);
}

/**
 * @brief BLEND3 koruma: pol >= 30 şartı (29'da yok, 30'da var)
 */
void test_monopolar_cutBlend3_active_protectionThresholds(void) {
// -- Test için hazırlık adımları ------------------------------
    prepareCutActive(&gMono1Cut, 100.0f, 2428U);
// -------------------------------------------------------------

    monopolar_cutBlend3(&gMono1Cut);
    TEST_ASSERT_EQUAL(0U, gMono1Koruma);

    gAdc1DmaBuff[ADC_CH_MONO_PWR] = 2429U;
    advanceSample();
    monopolar_cutBlend3(&gMono1Cut);
    TEST_ASSERT_EQUAL(1U, gMono1Koruma);

    gMono1Koruma = 0U;
    gMono1Cut.runtime.pol = 29.0f;
    gAdc1DmaBuff[ADC_CH_MONO_PWR] = TEST_ADC_MAX;
    advanceSample();
    monopolar_cutBlend3(&gMono1Cut);
    TEST_ASSERT_EQUAL(0U, gMono1Koruma);

    gMono1Cut.runtime.pol = 30.0f;
    advanceSample();
    monopolar_cutBlend3(&gMono1Cut);
    TEST_ASSERT_EQUAL(1U, gMono1Koruma);
}

/**
 * @brief BLEND3 aktif çıkış gücü sampling kapısı
 */
void test_monopolar_cutBlend3_active_samplingGate(void) {
// -- Test için hazırlık adımları ------------------------------
    prepareCutActive(&gMono1Cut, 100.0f, TEST_ADC_MAX);
    gFakeTickMs = 99U;
// -------------------------------------------------------------

    monopolar_cutBlend3(&gMono1Cut);
    TEST_ASSERT_EQUAL(0U, gMono1Koruma);
    TEST_ASSERT_EQUAL_UINT32(0U, gMono1Cut.runtime.guc_tick);

    gFakeTickMs = TEST_SAMPLE_PERIOD_MS;
    gMono1Cut.runtime.op.start = 0U;
    monopolar_cutBlend3(&gMono1Cut);
    TEST_ASSERT_EQUAL(0U, gMono1Koruma);

    gMono1Cut.runtime.op.start = 1U;
    monopolar_cutBlend3(&gMono1Cut);
    TEST_ASSERT_EQUAL(1U, gMono1Koruma);
    TEST_ASSERT_EQUAL_UINT32(TEST_SAMPLE_PERIOD_MS, gMono1Cut.runtime.guc_tick);
}

/* =========================================================================
 * monopolar_stopCut() / monopolar_stopCoag() testleri
 * ========================================================================= */

/**
 * @brief CUT durdurma sırası
 */
void test_monopolar_stopCut_executesSequenceInOrder(void) {
// -- Test için hazırlık adımları ------------------------------
    gMono1Cut.runtime.durum = MONOPOLAR_DURUM_AKTIF;
    gMono1Cut.runtime.yuz_start = 1U;
    gMonopolarCutSes = 1U;
    gEndoCutSay = 3U;
    gEndoMutex = &gMono1Cut;
// -------------------------------------------------------------

    monopolar_stopCut(&gMono1Cut);

    TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.0f, gDacVal);
    TEST_ASSERT_EQUAL(0U, gMuxCh);
    TEST_ASSERT_EQUAL_PTR(&gMono1Cut.runtime.op, pReleaseArg);
    TEST_ASSERT_EQUAL_STRING("tsw 255,1", pCmdLog[0]);

    TEST_ASSERT_EQUAL_INT(MONOPOLAR_DURUM_BOSTA, gMono1Cut.runtime.durum);
    TEST_ASSERT_EQUAL(0U, gMono1Cut.runtime.yuz_start);
    TEST_ASSERT_EQUAL(2U, gMonopolarCutSes);
    TEST_ASSERT_EQUAL(11U, gEndoCutSay);
    TEST_ASSERT_NULL(gEndoMutex);
}

/**
 * @brief Mono1 CUT durdurma
 */
void test_monopolar_stopCut_mono1_releasesRelaysFanAndLeds(void) {
// -- Test için hazırlık adımları ------------------------------
    GPIOC->ODR = MONO_KORUMA_Pin;
    GPIOD->ODR = MONO1_RELAY_Pin | MONO2_RELAY_Pin | PWR_ON_R_Pin | FAN_R_Pin | MONO1_LED_SARI_Pin;
    gMono1Cut.runtime.durum = MONOPOLAR_DURUM_AKTIF;
// -------------------------------------------------------------

    monopolar_stopCut(&gMono1Cut);

    TEST_ASSERT_BITS_LOW(MONO_KORUMA_Pin, MONO_KORUMA_GPIO_Port->ODR);
    TEST_ASSERT_BITS_LOW(MONO1_RELAY_Pin, MONO1_RELAY_GPIO_Port->ODR);
    TEST_ASSERT_BITS_LOW(PWR_ON_R_Pin, PWR_ON_R_GPIO_Port->ODR);
    TEST_ASSERT_BITS_LOW(FAN_R_Pin, FAN_R_GPIO_Port->ODR);
    TEST_ASSERT_BITS_HIGH(MONO2_RELAY_Pin, MONO2_RELAY_GPIO_Port->ODR); // diğer kanal etkilenmemeli
    TEST_ASSERT_BITS_LOW(MONO1_LED_SARI_Pin, MONO1_LED_SARI_GPIO_Port->ODR);
    TEST_ASSERT_BITS_HIGH(MONO1_LED_BEYAZ_Pin, MONO1_LED_BEYAZ_GPIO_Port->ODR);
}

/**
 * @brief Mono2 CUT durdurma yalnızca Mono2 rölesini kapatmalı
 */
void test_monopolar_stopCut_mono2_switchesOnlyOwnRelay(void) {
// -- Test için hazırlık adımları ------------------------------
    GPIOD->ODR = MONO1_RELAY_Pin | MONO2_RELAY_Pin | PWR_ON_R_Pin;
    GPIOB->ODR = MONO2_LED_SARI_Pin;
    gMono2Cut.runtime.durum = MONOPOLAR_DURUM_AKTIF;
// -------------------------------------------------------------

    monopolar_stopCut(&gMono2Cut);

    TEST_ASSERT_BITS_LOW(MONO2_RELAY_Pin, MONO2_RELAY_GPIO_Port->ODR);
    TEST_ASSERT_BITS_LOW(PWR_ON_R_Pin, PWR_ON_R_GPIO_Port->ODR);
    TEST_ASSERT_BITS_HIGH(MONO1_RELAY_Pin, MONO1_RELAY_GPIO_Port->ODR);
    TEST_ASSERT_BITS_LOW(MONO2_LED_SARI_Pin, MONO2_LED_SARI_GPIO_Port->ODR);
    TEST_ASSERT_BITS_HIGH(MONO2_LED_BEYAZ_Pin, MONO2_LED_BEYAZ_GPIO_Port->ODR);
    TEST_ASSERT_EQUAL_PTR(&gMono2Cut.runtime.op, pReleaseArg);
}

/**
 * @brief Savunma CUT kanalında tanımsız röle pini verilirse hiçbir kanal rölesi yazılmamalı, 
 *      durdurma sırasının geri kalanı yine de tamamlanmalı
 */
void test_monopolar_stopCut_unknownRelay_skipsRelayWriteButCompletesStop(void) {
// -- Test için hazırlık adımları ------------------------------
    Monopolar_Config_t cfg = gMono1CutCfg;
    Monopolar_Handle_t monoTest;
    (void)memset(&monoTest, 0x00U, sizeof(monoTest));
    monoTest.pCfg = &cfg;

    cfg.relay_pin = GPIO_PIN_15;
    GPIOD->ODR = MONO1_RELAY_Pin | MONO2_RELAY_Pin;
    monoTest.runtime.durum = MONOPOLAR_DURUM_AKTIF;
// -------------------------------------------------------------

    monopolar_stopCut(&monoTest);

    TEST_ASSERT_BITS_HIGH(MONO1_RELAY_Pin, MONO1_RELAY_GPIO_Port->ODR);
    TEST_ASSERT_BITS_HIGH(MONO2_RELAY_Pin, MONO2_RELAY_GPIO_Port->ODR);
    TEST_ASSERT_EQUAL_INT(MONOPOLAR_DURUM_BOSTA, monoTest.runtime.durum);
    TEST_ASSERT_EQUAL_PTR(&monoTest.runtime.op, pReleaseArg);
}

/**
 * @brief COAG durdurma sırası
 */
void test_monopolar_stopCoag_executesSequenceInOrder(void) {
// -- Test için hazırlık adımları ------------------------------
    gMono1Coag.runtime.durum = MONOPOLAR_DURUM_AKTIF;
    gMonopolarCoagSes = 1U;
// -------------------------------------------------------------

    monopolar_stopCoag(&gMono1Coag);

    TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.0f, gDacVal);
    TEST_ASSERT_EQUAL(0U, gMuxCh);
    TEST_ASSERT_EQUAL_PTR(&gMono1Coag.runtime.op, pReleaseArg);
    TEST_ASSERT_EQUAL_STRING("tsw 255,1", pCmdLog[0]);

    TEST_ASSERT_EQUAL_INT(MONOPOLAR_DURUM_BOSTA, gMono1Coag.runtime.durum);
    TEST_ASSERT_EQUAL(2U, gMonopolarCoagSes);
}

/**
 * @brief COAG durdurma
 */
void test_monopolar_stopCoag_mono1_releasesRelaysFanAndLeds(void) {
// -- Test için hazırlık adımları ------------------------------
    GPIOC->ODR = MONO_KORUMA_Pin | SPRAY_RELAY_Pin;
    GPIOD->ODR = MONO1_RELAY_Pin | MONO2_RELAY_Pin | PWR_ON_R_Pin | FAN_R_Pin;
    MONO1_LED_MAVI_GPIO_Port->ODR = MONO1_LED_MAVI_Pin;
    gMono1Coag.runtime.durum = MONOPOLAR_DURUM_AKTIF;
// -------------------------------------------------------------

    monopolar_stopCoag(&gMono1Coag);

    TEST_ASSERT_BITS_LOW(MONO_KORUMA_Pin, MONO_KORUMA_GPIO_Port->ODR);
    TEST_ASSERT_BITS_LOW((SPRAY_RELAY_Pin), SPRAY_RELAY_GPIO_Port->ODR);
    TEST_ASSERT_BITS_LOW(MONO1_RELAY_Pin, MONO1_RELAY_GPIO_Port->ODR);
    TEST_ASSERT_BITS_LOW(PWR_ON_R_Pin, PWR_ON_R_GPIO_Port->ODR);
    TEST_ASSERT_BITS_LOW(FAN_R_Pin, FAN_R_GPIO_Port->ODR);
    TEST_ASSERT_BITS_HIGH(MONO2_RELAY_Pin, MONO2_RELAY_GPIO_Port->ODR);
    TEST_ASSERT_BITS_LOW(MONO1_LED_MAVI_Pin, MONO1_LED_MAVI_GPIO_Port->ODR);
    TEST_ASSERT_BITS_HIGH(MONO1_LED_BEYAZ_Pin, MONO1_LED_BEYAZ_GPIO_Port->ODR);
}

/**
 * @brief Mono2 COAG durdurma yalnızca Mono2 rölesini kapatmalı
 */
void test_monopolar_stopCoag_mono2_switchesOnlyOwnRelay(void) {
// -- Test için hazırlık adımları ------------------------------
    GPIOD->ODR = MONO1_RELAY_Pin | MONO2_RELAY_Pin | PWR_ON_R_Pin;
    gMono2Coag.runtime.durum = MONOPOLAR_DURUM_AKTIF;
// -------------------------------------------------------------

    monopolar_stopCoag(&gMono2Coag);

    TEST_ASSERT_BITS_LOW(MONO2_RELAY_Pin, MONO2_RELAY_GPIO_Port->ODR);
    TEST_ASSERT_BITS_LOW(PWR_ON_R_Pin, PWR_ON_R_GPIO_Port->ODR);
    TEST_ASSERT_BITS_HIGH(MONO1_RELAY_Pin, MONO1_RELAY_GPIO_Port->ODR);
    TEST_ASSERT_EQUAL_PTR(&gMono2Coag.runtime.op, pReleaseArg);
}

/**
 * @brief COAG kanalında tanımsız röle pini verilirse hiçbir kanal rölesi yazılmamalı, 
 *      durdurma sırasının geri kalanı yine de tamamlanmalı
 */
void test_monopolar_stopCoag_unknownRelay_skipsRelayWriteButCompletesStop(void) {
// -- Test için hazırlık adımları ------------------------------
    Monopolar_Config_t cfg = gMono1CoagCfg;
    Monopolar_Handle_t monoTest;
    (void)memset(&monoTest, 0x00U, sizeof(monoTest));
    monoTest.pCfg = &cfg;

    cfg.relay_pin = GPIO_PIN_15;
    GPIOD->ODR = MONO1_RELAY_Pin | MONO2_RELAY_Pin;
    monoTest.runtime.durum = MONOPOLAR_DURUM_AKTIF;
// -------------------------------------------------------------

    monopolar_stopCoag(&monoTest);

    TEST_ASSERT_BITS_HIGH(MONO1_RELAY_Pin, MONO1_RELAY_GPIO_Port->ODR);
    TEST_ASSERT_BITS_HIGH(MONO2_RELAY_Pin, MONO2_RELAY_GPIO_Port->ODR);
    TEST_ASSERT_EQUAL_INT(MONOPOLAR_DURUM_BOSTA, monoTest.runtime.durum);
    TEST_ASSERT_EQUAL_PTR(&monoTest.runtime.op, pReleaseArg);
}

/* =========================================================================
 * monopolar_cutEndo() testleri
 * ========================================================================= */

/**
 * @brief Boştaki endocut başlatılmalı
 */
void test_monopolar_cutEndo_idle_startsEndoCycle(void) {
// -- Test için hazırlık adımları ------------------------------
    gMono1Cut.runtime.user_mode = MONOPOLAR_CUTMODE_POLYPECTOMY;
    gEndoCutSay = 9U;
// -------------------------------------------------------------

    monopolar_cutEndo(&gMono1Cut);

    TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.0f, gDacVal);
    TEST_ASSERT_EQUAL(0U, gEndoCutSay);
    TEST_ASSERT_EQUAL_PTR(&gMono1Cut, gEndoMutex);
    TEST_ASSERT_EQUAL_INT(MONOPOLAR_DURUM_AKTIF, gMono1Cut.runtime.durum);
}

/**
 * @brief Plate aşırı dirençteyken endocut başlatılmamalı
 */
void test_monopolar_cutEndo_plateOverresistance_doesNothing(void) {

    gPlate100Overresistance = 1U;

    monopolar_cutEndo(&gMono1Cut);
    TEST_ASSERT_NULL(gEndoMutex);
}

/**
 * @brief Kanal zaten aktif iken endocut yeniden başlatılmamalı
 */
void test_monopolar_cutEndo_alreadyActive_doesNothing(void) {

    gMono1Cut.runtime.durum = MONOPOLAR_DURUM_AKTIF;

    monopolar_cutEndo(&gMono1Cut);
    TEST_ASSERT_NULL(gEndoMutex);
}

/**
 * @brief Sahiplik alınamazsa mutex atanmamalı, start temizlenmeli
 */
void test_monopolar_cutEndo_ownershipDenied_doesNotStart(void) {
// -- Test için hazırlık adımları ------------------------------
    gOwnResult = GENX_ERROR;
    gMono1Cut.runtime.op.start = 1U;
// -------------------------------------------------------------

    monopolar_cutEndo(&gMono1Cut);
    TEST_ASSERT_NULL(gEndoMutex);
    TEST_ASSERT_EQUAL(0U, gMono1Cut.runtime.op.start);
    TEST_ASSERT_EQUAL_INT(MONOPOLAR_DURUM_BOSTA, gMono1Cut.runtime.durum);
}

/* =========================================================================
 * monopolar_yonetCoag() testleri
 * ========================================================================= */

/**
 * @brief Start kapalı ve kanal BOSTA iken hiçbir işlem yapılmamalı
 */
void test_monopolar_yonetCoag_startClearAndIdle_doesNothing(void) {
// -- Test için hazırlık adımları ------------------------------
    gMono1Coag.runtime.op.start = 0U;
    gMono1Coag.runtime.durum = MONOPOLAR_DURUM_BOSTA;
    // -------------------------------------------------------------

    monopolar_yonetCoag(&gMono1Coag);
    TEST_ASSERT_EQUAL_INT(MONOPOLAR_DURUM_BOSTA, gMono1Coag.runtime.durum);
}

/**
 * @brief Her COAG modu kendi PWM değeriyle başlatılmalı
 */
void test_monopolar_yonetCoag_modes_dispatchToOwnFunctions(void) {

    resetHandle(&gMono1Coag, MONOPOLAR_COAGMODE_CONTACT, 50.0f);
    gMono1Coag.runtime.op.start = 1U;
    monopolar_yonetCoag(&gMono1Coag);
    TEST_ASSERT_EQUAL_UINT32(108U, gCcrAtStart);

    resetHandle(&gMono1Coag, MONOPOLAR_COAGMODE_SPRAY1, 50.0f);
    gMono1Coag.runtime.op.start = 1U;
    gCcrAtStart = 0U;
    monopolar_yonetCoag(&gMono1Coag);
    TEST_ASSERT_EQUAL_UINT32(20U, gCcrAtStart);

    resetHandle(&gMono1Coag, MONOPOLAR_COAGMODE_SPRAY2, 50.0f);
    gMono1Coag.runtime.op.start = 1U;
    gCcrAtStart = 0U;
    monopolar_yonetCoag(&gMono1Coag);
    TEST_ASSERT_EQUAL_UINT32(22U, gCcrAtStart);

    resetHandle(&gMono1Coag, MONOPOLAR_COAGMODE_SPRAY3, 50.0f);
    gMono1Coag.runtime.op.start = 1U;
    gCcrAtStart = 0U;
    monopolar_yonetCoag(&gMono1Coag);
    TEST_ASSERT_EQUAL_UINT32(24U, gCcrAtStart);

    resetHandle(&gMono1Coag, MONOPOLAR_COAGMODE_FULGURATION, 50.0f);
    gMono1Coag.runtime.op.start = 1U;
    gCcrAtStart = 0U;
    monopolar_yonetCoag(&gMono1Coag);
    TEST_ASSERT_EQUAL_UINT32(24U, gCcrAtStart);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 173.777f, gDacVal);
}

/**
 * @brief Tanımsız COAG modu çalıştırılmamalı
 */
void test_monopolar_yonetCoag_undefinedMode_isNotExecuted(void) {

    resetHandle(&gMono1Coag, 6U, 50.0f);
    gMono1Coag.runtime.op.start = 1U;

    monopolar_yonetCoag(&gMono1Coag);
    TEST_ASSERT_EQUAL_INT(MONOPOLAR_DURUM_BOSTA, gMono1Coag.runtime.durum);
}

/**
 * @brief Start düşünce aktif COAG kanalı durdurulmalı
 */
void test_monopolar_yonetCoag_startCleared_stopsActiveChannel(void) {

    gMono1Coag.runtime.durum = MONOPOLAR_DURUM_AKTIF;
    gMono1Coag.runtime.op.start = 0U;

    monopolar_yonetCoag(&gMono1Coag);

    TEST_ASSERT_EQUAL_INT(MONOPOLAR_DURUM_BOSTA, gMono1Coag.runtime.durum);
}

/**
 * @brief Güç kaynağı değeri yenilenmediyse koruma bayrakları setlenmemeli
 */
void test_monopolar_yonetCoag_powerCheck_notNew_keepsFlagsClear(void) {
// -- Test için hazırlık adımları ------------------------------
    gMono1Coag.runtime.durum = MONOPOLAR_DURUM_AKTIF;
    gMono1Coag.runtime.op.start = 1U;
    gMono1Coag.runtime.user_watt = 50U;
    gPwrYeni = false;
// -------------------------------------------------------------

    monopolar_yonetCoag(&gMono1Coag);

    TEST_ASSERT_EQUAL(0U, gPwrKoruma);
    TEST_ASSERT_EQUAL(0U, gMonoPwrKoruma);
}

/**
 * @brief gHighVolt eşikleri
 */
void test_monopolar_yonetCoag_powerCheck_supplyThresholds(void) {
// -- Test için hazırlık adımları ------------------------------
    gMono1Coag.runtime.durum = MONOPOLAR_DURUM_AKTIF;
    gMono1Coag.runtime.op.start = 1U;
    gMono1Coag.runtime.user_watt = 50U;
    gPwrYeni = true;
// -------------------------------------------------------------

    gHighVolt = 2U;
    monopolar_yonetCoag(&gMono1Coag);
    TEST_ASSERT_EQUAL(1U, gPwrKoruma);
    TEST_ASSERT_EQUAL(1U, gMonoPwrKoruma);

    gPwrKoruma = 0U;
    gMonoPwrKoruma = 0U;
    gHighVolt = 3U;
    monopolar_yonetCoag(&gMono1Coag);
    TEST_ASSERT_EQUAL(0U, gPwrKoruma);
    TEST_ASSERT_EQUAL(1U, gMonoPwrKoruma);

    gMonoPwrKoruma = 0U;
    gHighVolt = 199U;
    monopolar_yonetCoag(&gMono1Coag);
    TEST_ASSERT_EQUAL(1U, gMonoPwrKoruma);

    gMonoPwrKoruma = 0U;
    gHighVolt = 200U;
    monopolar_yonetCoag(&gMono1Coag);
    TEST_ASSERT_EQUAL(0U, gMonoPwrKoruma);
}

/**
 * @brief Güç kaynağı denetimi yalnızca 10-120 W aralığında yapılmalı
 */
void test_monopolar_yonetCoag_powerCheck_wattRange(void) {
// -- Test için hazırlık adımları ------------------------------
    gMono1Coag.runtime.durum = MONOPOLAR_DURUM_AKTIF;
    gMono1Coag.runtime.op.start = 1U;
    gPwrYeni = true;
    gHighVolt = 0U;
// -------------------------------------------------------------

    gMono1Coag.runtime.user_watt = 9U;
    monopolar_yonetCoag(&gMono1Coag);
    TEST_ASSERT_EQUAL(0U, gPwrKoruma);
    TEST_ASSERT_EQUAL(0U, gMonoPwrKoruma);

    gMono1Coag.runtime.user_watt = 10U;
    monopolar_yonetCoag(&gMono1Coag);
    TEST_ASSERT_EQUAL(1U, gPwrKoruma);
    TEST_ASSERT_EQUAL(1U, gMonoPwrKoruma);

    gPwrKoruma = 0U;
    gMonoPwrKoruma = 0U;
    gMono1Coag.runtime.user_watt = 120U;
    monopolar_yonetCoag(&gMono1Coag);
    TEST_ASSERT_EQUAL(1U, gPwrKoruma);
    TEST_ASSERT_EQUAL(1U, gMonoPwrKoruma);

    gPwrKoruma = 0U;
    gMonoPwrKoruma = 0U;
    gMono1Coag.runtime.user_watt = 121U;
    monopolar_yonetCoag(&gMono1Coag);
    TEST_ASSERT_EQUAL(0U, gPwrKoruma);
    TEST_ASSERT_EQUAL(0U, gMonoPwrKoruma);
}

/**
 * @brief Yapılandırma maskesi açık ama switch'te karşılığı olmayan COAG modu çalıştırılmamalı
 */
void test_monopolar_yonetCoag_enabledButUnhandledMode_isNotExecuted(void) {
// -- Test için hazırlık adımları ------------------------------
    Monopolar_Config_t cfg = gMono1CoagCfg;
    Monopolar_Handle_t monoTest;
    (void)memset(&monoTest, 0x00U, sizeof(monoTest));
    monoTest.pCfg = &cfg;

    cfg.etkin_maske |= (1UL << 7U);
    monoTest.runtime.user_mode = 7U;
    monoTest.runtime.op.start = 1U;
// -------------------------------------------------------------

    monopolar_yonetCoag(&monoTest);

    TEST_ASSERT_EQUAL_INT(MONOPOLAR_DURUM_BOSTA, monoTest.runtime.durum);
}

/* =========================================================================
 * COAG mod başlatma testleri
 * ========================================================================= */

/**
 * @brief CONTACT: CCR1=108, pol=50 -> DAC 137.375. Kullanıcı pol değeri bozulmamalı
 */
void test_monopolar_coagContact_start_setsPwmAndDac(void) {
// -- Test için hazırlık adımları ------------------------------
    gMono1Coag.runtime.pol = 50.0f;
// -------------------------------------------------------------

    monopolar_coagContact(&gMono1Coag);
    TEST_ASSERT_EQUAL_UINT32(108U, gCcrAtStart);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 137.375f, gDacVal);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 50.0f, gMono1Coag.runtime.pol);
    TEST_ASSERT_EQUAL_INT(MONOPOLAR_DURUM_AKTIF, gMono1Coag.runtime.durum);
}

/**
 * @brief CONTACT: sahiplik alınamazsa kanal BOSTA kalmalı ve DAC uygulanmamalı
 */
void test_monopolar_coagContact_ownershipDenied_doesNotApplyDac(void) {

    gOwnResult = GENX_ERROR;

    monopolar_coagContact(&gMono1Coag);

    TEST_ASSERT_EQUAL_INT(MONOPOLAR_DURUM_BOSTA, gMono1Coag.runtime.durum);
}

/**
 * @brief CONTACT: aşırı dirençte veya zaten AKTIF iken başlatılmamalı
 */
void test_monopolar_coagContact_guards_blockStart(void) {

    gPlate100Overresistance = 1U;
    monopolar_coagContact(&gMono1Coag);
    TEST_ASSERT_EQUAL_INT(MONOPOLAR_DURUM_BOSTA, gMono1Coag.runtime.durum);

    gPlate100Overresistance = 0U;
    gMono1Coag.runtime.durum = MONOPOLAR_DURUM_AKTIF;
    monopolar_coagContact(&gMono1Coag);
    TEST_ASSERT_EQUAL_INT(MONOPOLAR_DURUM_AKTIF, gMono1Coag.runtime.durum);
}

/**
 * @brief SPRAY1 SPRAY rölesi enerjilenir
 */
void test_monopolar_coagSpray1_start_setsPwmAndDac(void) {
// -- Test için hazırlık adımları ------------------------------
    gMono1Coag.runtime.user_mode = MONOPOLAR_COAGMODE_SPRAY1;
    gMono1Coag.runtime.pol = 50.0f;
// -------------------------------------------------------------

    monopolar_coagSpray1(&gMono1Coag);

    TEST_ASSERT_EQUAL_UINT32(20U, gCcrAtStart);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 188.325f, gDacVal);
    TEST_ASSERT_BITS_HIGH((SPRAY_RELAY_Pin), SPRAY_RELAY_GPIO_Port->ODR);
    TEST_ASSERT_EQUAL_INT(MONOPOLAR_DURUM_AKTIF, gMono1Coag.runtime.durum);
}

/**
 * @brief SPRAY2 PWM ve DAC setlenir
 */
void test_monopolar_coagSpray2_start_setsPwmAndDac(void) {
// -- Test için hazırlık adımları ------------------------------
    gMono1Coag.runtime.user_mode = MONOPOLAR_COAGMODE_SPRAY2;
    gMono1Coag.runtime.pol = 50.0f;
// -------------------------------------------------------------

    monopolar_coagSpray2(&gMono1Coag);

    TEST_ASSERT_EQUAL_UINT32(22U, gCcrAtStart);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 178.623f, gDacVal);
    TEST_ASSERT_EQUAL_INT(MONOPOLAR_DURUM_AKTIF, gMono1Coag.runtime.durum);
}

/**
 * @brief SPRAY3 PWM ve DAC setlenir
 */
void test_monopolar_coagSpray3_start_setsPwmAndDac(void) {
// -- Test için hazırlık adımları ------------------------------
    gMono1Coag.runtime.user_mode = MONOPOLAR_COAGMODE_SPRAY3;
    gMono1Coag.runtime.pol = 50.0f;
// -------------------------------------------------------------

    monopolar_coagSpray3(&gMono1Coag);

    TEST_ASSERT_EQUAL_UINT32(24U, gCcrAtStart);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 173.777f, gDacVal);
    TEST_ASSERT_EQUAL_INT(MONOPOLAR_DURUM_AKTIF, gMono1Coag.runtime.durum);
}

/**
 * @brief SPRAY1/2/3 aşırı dirençte veya zaten AKTIF iken başlatılmamalı
 */
void test_monopolar_coagSprayModes_guards_blockStart(void) {

    gPlate100Overresistance = 1U;
    monopolar_coagSpray1(&gMono1Coag);
    monopolar_coagSpray2(&gMono1Coag);
    monopolar_coagSpray3(&gMono1Coag);
    TEST_ASSERT_EQUAL_INT(MONOPOLAR_DURUM_BOSTA, gMono1Coag.runtime.durum);

    gPlate100Overresistance = 0U;
    gMono1Coag.runtime.durum = MONOPOLAR_DURUM_AKTIF;
    monopolar_coagSpray1(&gMono1Coag);
    monopolar_coagSpray2(&gMono1Coag);
    monopolar_coagSpray3(&gMono1Coag);
    TEST_ASSERT_EQUAL_INT(MONOPOLAR_DURUM_AKTIF, gMono1Coag.runtime.durum);
}

/**
 * @brief SPRAY1/2/3 sahiplik alınamazsa DAC uygulanmamalı, kanal BOSTA kalmalı, start temizlenmeli
 */
void test_monopolar_coagSprayModes_ownershipDenied_doNotApplyDac(void) {
// -- Test için hazırlık adımları ------------------------------
    gOwnResult = GENX_ERROR;
    gMono1Coag.runtime.op.start = 1U;
// -------------------------------------------------------------

    monopolar_coagSpray1(&gMono1Coag);
    monopolar_coagSpray2(&gMono1Coag);
    monopolar_coagSpray3(&gMono1Coag);

    TEST_ASSERT_EQUAL_INT(MONOPOLAR_DURUM_BOSTA, gMono1Coag.runtime.durum);
    TEST_ASSERT_EQUAL_UINT8(0U, gMono1Coag.runtime.op.start);
}