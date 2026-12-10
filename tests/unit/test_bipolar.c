/**
 * @file   test_bipolar.c
 * @brief  Core/Src/bipolar.c için host tarafında çalışan birim testleri.
 *
 * @details bipolar.c doğrudan include edilir (beyaz kutu): statik fonksiyonlar, kanal yapılandırmaları
 *          ve kanal çalışma anı durumları testler tarafından okunup değiştirilebilir.
 */

#include "unity.h"

#include <string.h>
#include <stdint.h>
#include <stddef.h>

#include "bipolar.c"
#include "memory_setup.h"
#include "mock_stm32f4xx_hal.h"
#include "mock_stm32f4xx_hal_gpio.h"
#include "mock_core.h"
#include "model_setup.h"

/* =========================================================================
 * bipolar.c'nin beklediği değişkenler
 * ========================================================================= */
static uint32_t gFakeTickMs = 0U;
static Core_Channel_t *pChannels[CORE_MAX_CH];
static uint32_t gChannelCalls = 0U;
static Core_Bus_e gBuses[CORE_MAX_CH];
static uint32_t gFakePolLimit = 0U;

static const Core_Channel_t *pOwner = NULL;
static Genx_Status_t gOwnResult = GENX_SUCCESS;
static const Core_Channel_t *pReleaseArg = NULL;

static float gDacVal = (-42.0);

UI_Page_e gAcikSayfa;
volatile uint16_t gAdc1DmaBuff[ADC_CH_COUNT];
uint8_t gBipolarCutSes;
uint8_t gBipolarCoagSes;
uint32_t gLigasureWattYaz;
uint8_t gAutoStop2;
uint8_t gLigasurePedal;
uint32_t gHighVolt;
uint8_t gPwrKoruma;
uint8_t gBiPwrKoruma;
bool gPwrYeni;

/* =========================================================================
 * Özel değişkenler ve sabitler
 * ========================================================================= */

#define ASSERT_POL(pHandle, mode, watt, limit, expected) \
  do { \
    gFakePolLimit = (uint32_t)(limit); \
    (pHandle)->runtime.user_mode = (uint32_t)(mode); \
    (pHandle)->runtime.user_watt = (uint32_t)(watt); \
    bipolar_polHesap((pHandle)); \
    TEST_ASSERT_EQUAL_FLOAT((float)(expected), (pHandle)->runtime.pol); \
} while (0)

static Core_Bus_e gBuses[CORE_MAX_CH];

/* =========================================================================
 * Yardımcı fonksiyonlar
 * ========================================================================= */

/**
 * @brief Kanal runtime durumunu başlangıç değerlerine getirir
 * @param pH Kanal handle'ı
 * @param mode Kayıtlı mod
 * @param pol İşlenmiş watt değeri
 * @retval None
 */
static void resetHandle(Bipolar_Handle_t *pH, uint32_t mode, float pol) {

    uint32_t savedMask = pH->runtime.op.mode_mask;
    (void)memset(&pH->runtime, 0x00U, sizeof(pH->runtime));
    pH->runtime.op.mode_mask = savedMask;
    pH->runtime.watt = 10.0f;
    pH->runtime.user_watt = 10U;
    pH->runtime.user_mode = mode;
    pH->runtime.pol = pol;
}

/**
 * @brief genx_kanalUygula() için CMock callback'i
 * @param pCh Kayda eklenen kanal
 * @param bus Kanalın bus ID
 * @param numCalls CMock çağrı sayacı (kullanılmıyor)
 * @retval GENX_SUCCESS
 */
static Genx_Status_t cbGenxKanalUygula(Core_Channel_t *pCh, Core_Bus_e bus, int numCalls) {

    (void)numCalls;

    if (gChannelCalls < CORE_MAX_CH) {
        pChannels[gChannelCalls] = pCh;
        gBuses[gChannelCalls] = bus;
    }

    gChannelCalls++;

    return GENX_SUCCESS;
}

/**
 * @brief genx_sahiplendir() için CMock callback'i
 * @param pSahip Sahiplik isteyen kanal
 * @param numCalls CMock çağrı sayacı (kullanılmıyor)
 * @retval gOwnResult değeri
 */
static Genx_Status_t cbGenxSahiplendir(const Core_Channel_t *pSahip, int numCalls) {

    (void)numCalls;

    pOwner = pSahip;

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
 * @brief Kanalı, bir sonraki çağrıda 5. çıkış gücü ölçümünü yapacak şekilde hazırlar
 * @param pH Kanal handle'ı
 * @param pol İşlenmiş watt değeri
 * @param adc ADC_CH_BIPOLAR_PWR kanalındaki ham değer
 * @retval None
 */
static void prepareMeasurement(Bipolar_Handle_t *pH, float pol, uint16_t adc) {

    pH->runtime.durum = BIPOLAR_STATE_ACTIVE;
    pH->runtime.op.start = 1U;
    pH->runtime.pol = pol;
    pH->runtime.okuma_tick = 0U;
    gFakeTickMs = 0U;
    pH->runtime.koruma_start = 1U;
    pH->runtime.olcum_sonuc = 4U;
    gAdc1DmaBuff[ADC_CH_BIPOLAR_PWR] = adc;
    gFakeTickMs = 50U;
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
 * @brief Bipolar kanallarına REF203 mod maskelerini yazar
 * @retval None
 * @note Gerçekte bunu genx_kanalUygula() yazar
 */
static void applyModelMasks(void) {

    gBipolar1Cut.runtime.op.mode_mask = REF203_BIP_CUT;
    gBipolar1Coag.runtime.op.mode_mask = REF203_BIP1_COAG;
    gBipolar2Cut.runtime.op.mode_mask = REF203_BIP_CUT;
    gBipolar2Coag.runtime.op.mode_mask = REF203_BIP2_COAG;
}

/**
 * @brief genx_modEtkinMi() için CMock callback'i. Gerçek core.c gibi mod maskesine bakar
 * @param pCh Kanalın ortak yapısı
 * @param modeId Mod değeri
 * @param numCalls CMock çağrı sayacı (kullanılmıyor)
 * @retval true maske biti açık, false kapalı
 */
static bool cbGenxModEtkinMi(const Core_Channel_t *pCh, uint32_t modeId, int numCalls) {

    bool isEnabled = false;
    (void)numCalls;

    if ((modeId < 32U) && (0U != (pCh->mode_mask & CORE_BIT(modeId)))) {
        isEnabled = true;
    }

    return isEnabled;
}

/**
 * @brief genx_modePolLimit() için CMock callback'i. Mod kapalıysa 0, açıksa gFakePolLimit döner
 * @param pCh Kanalın ortak yapısı
 * @param modeId Mod değeri
 * @param numCalls CMock çağrı sayacı (kullanılmıyor)
 * @retval İşlenmiş watt limiti
 */
static uint32_t cbGenxModePolLimit(const Core_Channel_t *pCh, uint32_t modeId, int numCalls) {

    uint32_t limit = 0U;
    (void)numCalls;

    if (true == cbGenxModEtkinMi(pCh, modeId, 0)) {
        limit = gFakePolLimit;
    }

    return limit;
}

/* =========================================================================
 * setUp / tearDown
 * ========================================================================= */

void setUp(void) {

    virtual_mem_set_all();

    HAL_GetTick_StubWithCallback(cbHalGetTick);
    HAL_GPIO_WritePin_StubWithCallback(cbHalGpioWritePin);
    genx_kanalUygula_StubWithCallback(cbGenxKanalUygula);
    genx_modEtkinMi_StubWithCallback(cbGenxModEtkinMi);
    genx_modePolLimit_StubWithCallback(cbGenxModePolLimit);
    genx_sahiplendir_StubWithCallback(cbGenxSahiplendir);
    genx_serbestBirak_StubWithCallback(cbGenxSerbestBirak);
    genx_dacUygula_StubWithCallback(cbGenxDacUygula);

    // Aktif kanal yok. Gerekirse test içinde true yapılır
    genx_baskaAktifVarMi_IgnoreAndReturn(false);

    // bipolar.c durumu
    resetHandle(&gBipolar1Cut, BIPOLAR_CUTMODE_CUTTING, 10.0f);
    resetHandle(&gBipolar1Coag, BIPOLAR_STD_COAGMODE_STANDARD, 10.0f);
    resetHandle(&gBipolar2Cut, BIPOLAR_CUTMODE_CUTTING, 10.0f);
    resetHandle(&gBipolar2Coag, BIPOLAR_SEAL_COAGMODE_LIGATION, 10.0f);
    applyModelMasks();

    // ana durumlar
    gAcikSayfa = UI_PAGE_MAIN;
    gPwrYeni = false;
    gHighVolt = 0U;
    gPwrKoruma = 0U;
    gBiPwrKoruma = 0U;
    gBipolarCutSes = 0U;
    gBipolarCoagSes = 0U;
    gLigasureWattYaz = 0U;
    gLigasurePedal = 0U;
    gAutoStop2 = 0U;

    for (uint32_t i = 0U; i < ADC_CH_COUNT; i++) {
        gAdc1DmaBuff[i] = 0U;
    }

    for (uint32_t i = 0U; i < ADC_CH_COUNT; i++) {
        gAdc1DmaBuff[i] = 0U;
    }

    // Sahte ortam durumu
    gFakeTickMs = 0U;
    gDacVal = (-42.0);
    gOwnResult = GENX_SUCCESS;
    pOwner = NULL;
    pReleaseArg = NULL;
    gChannelCalls = 0U;
    (void)memset(pChannels, 0x00U, sizeof(pChannels));
}

void tearDown(void) {

    gFakeTickMs = 0U;
    gOwnResult = GENX_SUCCESS;
}

/* =========================================================================
 * bipolar_init() testleri
 * ========================================================================= */

/**
 * @brief Dört bipolar kanal da kanal kaydına doğru bus ile tanımlı sırayla
 * eklenmeli
 * @retval None
 */
void test_bipolar_init_registersFourChannelsInOrder(void) {

    bipolar_init();

    TEST_ASSERT_EQUAL_UINT32(4U, gChannelCalls);
    TEST_ASSERT_EQUAL_PTR(&gBipolar1Cut.runtime.op, pChannels[0]);
    TEST_ASSERT_EQUAL_PTR(&gBipolar1Coag.runtime.op, pChannels[1]);
    TEST_ASSERT_EQUAL_PTR(&gBipolar2Cut.runtime.op, pChannels[2]);
    TEST_ASSERT_EQUAL_PTR(&gBipolar2Coag.runtime.op, pChannels[3]);
}

/* =========================================================================
 * bipolar_yonet() testleri
 * ========================================================================= */

/**
 * @brief Hiçbir kanalda start yokken hiçbir kanal çalışmamalı
 */
void test_bipolar_yonet_noStart_runsNothing(void) {

    bipolar_yonet();

    TEST_ASSERT_NULL(pOwner);
    TEST_ASSERT_EQUAL_INT(BIPOLAR_STATE_IDLE, gBipolar1Cut.runtime.durum);
    TEST_ASSERT_EQUAL_INT(BIPOLAR_STATE_IDLE, gBipolar1Coag.runtime.durum);
    TEST_ASSERT_EQUAL_INT(BIPOLAR_STATE_IDLE, gBipolar2Cut.runtime.durum);
    TEST_ASSERT_EQUAL_INT(BIPOLAR_STATE_IDLE, gBipolar2Coag.runtime.durum);
}

/**
 * @brief Yalnızca Bipolar1 CUT start verildiğinde yalnızca o kanal çalışmalı
 */
void test_bipolar_yonet_bipolar1CutStart_runsOnlyBipolar1Cut(void) {
// -- Test için hazırlık adımları ------------------------------
    gBipolar1Cut.runtime.op.start = 1U;

    genx_sendCmd_ExpectAndReturn("tsw 255,0", GENX_SUCCESS);
    genx_bipolarAc_Expect(BIPOLAR_MODE_CUT);
    genx_delay_Expect(200U);
// -------------------------------------------------------------

    bipolar_yonet();

    TEST_ASSERT_EQUAL_PTR(&gBipolar1Cut.runtime.op, pOwner);
    TEST_ASSERT_EQUAL_INT(BIPOLAR_STATE_ACTIVE, gBipolar1Cut.runtime.durum);
    TEST_ASSERT_EQUAL_INT(BIPOLAR_STATE_IDLE, gBipolar1Coag.runtime.durum);
}

/**
 * @brief Yalnızca Bipolar1 COAG start verildiğinde yalnızca o kanal çalışmalı
 */
void test_bipolar_yonet_bipolar1CoagStart_runsOnlyBipolar1Coag(void) {
// -- Test için hazırlık adımları ------------------------------
    gBipolar1Coag.runtime.op.start = 1U;

    genx_sendCmd_ExpectAndReturn("tsw 255,0", GENX_SUCCESS);
    genx_bipolarAc_Expect(BIPOLAR_MODE_COAG);
    genx_delay_Expect(200U);
// -------------------------------------------------------------

    bipolar_yonet();

    TEST_ASSERT_EQUAL_PTR(&gBipolar1Coag.runtime.op, pOwner);
    TEST_ASSERT_EQUAL_INT(BIPOLAR_STATE_ACTIVE, gBipolar1Coag.runtime.durum);
    TEST_ASSERT_EQUAL_INT(BIPOLAR_STATE_IDLE, gBipolar1Cut.runtime.durum);
}

/**
 * @brief Start ile aktif olmalı, start düşünce durdurulup sahiplik bırakılmalı
 */
void test_bipolar_yonet_cutStartThenRelease_returnsToIdle(void) {
// -- Test için hazırlık adımları ------------------------------
    gBipolar1Cut.runtime.op.start = 1U;
    genx_sendCmd_ExpectAndReturn("tsw 255,0", GENX_SUCCESS);
    genx_bipolarAc_Expect(BIPOLAR_MODE_CUT);
    genx_delay_Expect(200U);
// -------------------------------------------------------------

    bipolar_yonet();
    TEST_ASSERT_EQUAL_INT(BIPOLAR_STATE_ACTIVE, gBipolar1Cut.runtime.durum);

// Sıra önemli: röle kapatma -> sahiplik bırakma -> ekran
    genx_delay_Expect(100U);
    genx_bipolarKapat_Expect();
    genx_delay_Expect(300U);
    genx_sendCmd_ExpectAndReturn("tsw 255,1", GENX_SUCCESS);
    gBipolar1Cut.runtime.op.start = 0U;
// -------------------------------------------------------------

    bipolar_yonet();

    TEST_ASSERT_EQUAL_INT(BIPOLAR_STATE_IDLE, gBipolar1Cut.runtime.durum);
    TEST_ASSERT_EQUAL_PTR(&gBipolar1Cut.runtime.op, pReleaseArg);
}

/**
 * @brief Start ile aktif olmalı, start düşünce durdurulup sahiplik bırakılmalı
 */
void test_bipolar_yonet_coagStartThenRelease_returnsToIdle(void) {
// -- Test için hazırlık adımları ------------------------------
    gBipolar1Coag.runtime.op.start = 1U;
    genx_sendCmd_ExpectAndReturn("tsw 255,0", GENX_SUCCESS);
    genx_bipolarAc_Expect(BIPOLAR_MODE_COAG);
    genx_delay_Expect(200U);
// -------------------------------------------------------------

    bipolar_yonet();
    TEST_ASSERT_EQUAL_INT(BIPOLAR_STATE_ACTIVE, gBipolar1Coag.runtime.durum);

// Sıra önemli: röle kapatma -> sahiplik bırakma -> ekran
    genx_delay_Expect(100U);
    genx_bipolarKapat_Expect();
    genx_delay_Expect(100U);
    genx_sendCmd_ExpectAndReturn("tsw 255,1", GENX_SUCCESS);
    gBipolar1Coag.runtime.op.start = 0U;
// -------------------------------------------------------------

    bipolar_yonet();

    TEST_ASSERT_EQUAL_INT(BIPOLAR_STATE_IDLE, gBipolar1Coag.runtime.durum);
    TEST_ASSERT_EQUAL_PTR(&gBipolar1Coag.runtime.op, pReleaseArg);
}

/**
 * @brief Yalnızca Bipolar2 CUT start verildiğinde yalnızca o kanal çalışmalı
 */
void test_bipolar_yonet_bipolar2CutStart_runsOnlyBipolar2Cut(void) {
// -- Test için hazırlık adımları ------------------------------
    gBipolar2Cut.runtime.op.start = 1U;

    genx_sendCmd_ExpectAndReturn("tsw 255,0", GENX_SUCCESS);
    genx_bipolarAc_Expect(BIPOLAR_MODE_CUT);
    genx_delay_Expect(200U);
// -------------------------------------------------------------

    bipolar_yonet();

    TEST_ASSERT_EQUAL_PTR(&gBipolar2Cut.runtime.op, pOwner);
    TEST_ASSERT_EQUAL_INT(BIPOLAR_STATE_ACTIVE, gBipolar2Cut.runtime.durum);
    TEST_ASSERT_EQUAL_INT(BIPOLAR_STATE_IDLE, gBipolar1Cut.runtime.durum);

}

/**
 * @brief Yalnızca Bipolar2 COAG start verildiğinde yalnızca o kanal çalışmalı
 */
void test_bipolar_yonet_bipolar2CoagStart_runsOnlyBipolar2Coag(void) {
// -- Test için hazırlık adımları ------------------------------
    gBipolar2Coag.runtime.op.start = 1U;

    genx_sendCmd_ExpectAndReturn("tsw 255,0", GENX_SUCCESS);
    genx_bipolarAc_Expect(BIPOLAR_MODE_COAG);
    genx_delay_Expect(200U);
// -------------------------------------------------------------

    bipolar_yonet();

    TEST_ASSERT_EQUAL_PTR(&gBipolar2Coag.runtime.op, pOwner);
    TEST_ASSERT_EQUAL_INT(BIPOLAR_STATE_ACTIVE, gBipolar2Coag.runtime.durum);
    TEST_ASSERT_EQUAL_INT(BIPOLAR_STATE_IDLE, gBipolar1Coag.runtime.durum);
}

/**
 * @brief Maskesi 0 olan kanal bipolar_yonet() tarafından atlanmalı
 * @retval None
 */
void test_bipolar_yonet_maskZero_channelIsSkipped(void) {

    gBipolar2Cut.runtime.op.mode_mask = 0U;
    gBipolar2Cut.runtime.op.start = 1U;

    bipolar_yonet();

    TEST_ASSERT_NULL(pOwner);
    TEST_ASSERT_EQUAL_INT(BIPOLAR_STATE_IDLE, gBipolar2Cut.runtime.durum);
}

/* =========================================================================
 * bipolar_polHesap() testleri
 * ========================================================================= */

/**
 * @brief İşlenmiş watt modun limitine kırpılmalı (limit geçer, limit+1 kırpılır)
 * @retval None
 */
void test_bipolar_polHesap_upperLimit_clampsToModeLimit(void) {

    ASSERT_POL(&gBipolar1Cut, BIPOLAR_CUTMODE_CUTTING, 10U, 185U, 10.0f);
    ASSERT_POL(&gBipolar1Cut, BIPOLAR_CUTMODE_CUTTING, 185U, 185U, 185.0f);
    ASSERT_POL(&gBipolar1Cut, BIPOLAR_CUTMODE_CUTTING, 186U, 185U, 185.0f);
    ASSERT_POL(&gBipolar1Coag, BIPOLAR_STD_COAGMODE_STOP, 120U, 120U, 120.0f);
    ASSERT_POL(&gBipolar1Coag, BIPOLAR_STD_COAGMODE_STOP, 121U, 120U, 120.0f);
}

/**
 * @brief 10 W altındaki değer 10 W'a yükseltilmeli
 * @retval None
 */
void test_bipolar_polHesap_lowWatt_raisedTo10(void) {

    ASSERT_POL(&gBipolar1Cut, BIPOLAR_CUTMODE_CUTTING, 0U, 185U, 10.0f);
    ASSERT_POL(&gBipolar1Cut, BIPOLAR_CUTMODE_CUTTING, 9U, 185U, 10.0f);
}

/**
 * @brief Kanalda kapalı mod için limit 0 döner, işlenmiş watt 0 olur
 * @retval None
 */
void test_bipolar_polHesap_disabledMode_polIsZero(void) {

    ASSERT_POL(&gBipolar1Cut, 42U, 100U, 185U, 0.0f);
    ASSERT_POL(&gBipolar1Coag, BIPOLAR_SEAL_COAGMODE_LIGATION, 100U, 350U, 0.0f);    // Bipolar1'de seal yok
}

/* =========================================================================
 * bipolar_modKontrol() testleri
 * ========================================================================= */

/**
 * @brief Açık modda değişiklik yapılmamalı, false dönmeli
 */
void test_bipolar_modKontrol_enabledMode_isKept(void) {

    gBipolar1Coag.runtime.user_mode = BIPOLAR_STD_COAGMODE_STOP;

    TEST_ASSERT_FALSE(bipolar_modKontrol(&gBipolar1Coag));
    TEST_ASSERT_EQUAL_UINT32(BIPOLAR_STD_COAGMODE_STOP, gBipolar1Coag.runtime.user_mode);
}

/**
 * @brief Bipolar1 COAG'da kapalı olan seal modu varsayılan STANDARD moduna dönmeli
 */
void test_bipolar_modKontrol_bipolar1CoagDisabledSealMode_fallsBackToStandard(void) {

    gBipolar1Coag.runtime.user_mode = BIPOLAR_SEAL_COAGMODE_LIGATION;

    TEST_ASSERT_TRUE(bipolar_modKontrol(&gBipolar1Coag)); // varsayılan mod atandı
    TEST_ASSERT_EQUAL_UINT32(BIPOLAR_STD_COAGMODE_STANDARD, gBipolar1Coag.runtime.user_mode);
}

/**
 * @brief Tanımsız mod değerleri (ekrandan bozuk veri gelmesi) varsayılan moda dönmeli
 */
void test_bipolar_modKontrol_undefinedMode_fallsBackToDefault(void) {

    gBipolar1Cut.runtime.user_mode = 0U;
    TEST_ASSERT_TRUE(bipolar_modKontrol(&gBipolar1Cut));
    TEST_ASSERT_EQUAL_UINT32(BIPOLAR_CUTMODE_CUTTING, gBipolar1Cut.runtime.user_mode);

    gBipolar1Coag.runtime.user_mode = 5U;
    TEST_ASSERT_TRUE(bipolar_modKontrol(&gBipolar1Coag));
    TEST_ASSERT_EQUAL_UINT32(BIPOLAR_STD_COAGMODE_STANDARD, gBipolar1Coag.runtime.user_mode);
}

/**
 * @brief Bipolar2 COAG'da kapalı olan standart mod varsayılan LIGATION moduna dönmeli
 */
void test_bipolar_modKontrol_bipolar2CoagDisabledStandardMode_fallsBackToLigation(void) {

    gBipolar2Coag.runtime.user_mode = BIPOLAR_STD_COAGMODE_STANDARD;

    TEST_ASSERT_TRUE(bipolar_modKontrol(&gBipolar2Coag));
    TEST_ASSERT_EQUAL_UINT32(BIPOLAR_SEAL_COAGMODE_LIGATION, gBipolar2Coag.runtime.user_mode);
}

/* =========================================================================
 * bipolar_yonetCut() testleri
 * ========================================================================= */

/**
 * @brief Start kapalı ve kanal BIPOLAR_STATE_IDLE iken hiçbir işlem yapılmamalı
 */
void test_bipolar_yonetCut_startClearAndIdle_doesNothing(void) {

    bipolar_yonetCut(&gBipolar1Cut);

    TEST_ASSERT_EQUAL_INT(BIPOLAR_STATE_IDLE, gBipolar1Cut.runtime.durum);
    TEST_ASSERT_NULL(pOwner);
}

/**
 * @brief Boştaki CUT başlatılmalı
 */
void test_bipolar_yonetCut_idleStart_startsOutput(void) {
// -- Test için hazırlık adımları ------------------------------
    BIPOLAR_LED_BEYAZ_GPIO_Port->ODR = BIPOLAR_LED_BEYAZ_Pin;
    gFakeTickMs = 1234U;
    gBipolar1Cut.runtime.op.start = 1U;
    gBipolar1Cut.runtime.pol = 100.0f;

    // Sıra önemli: sahiplik (callback) -> ekran kilidi -> röle -> DAC (callback) -> LED (callback)
    genx_sendCmd_ExpectAndReturn("tsw 255,0", GENX_SUCCESS);
    genx_bipolarAc_Expect(BIPOLAR_MODE_CUT);
    genx_delay_Expect(200U);
// -------------------------------------------------------------

    bipolar_yonetCut(&gBipolar1Cut);

    TEST_ASSERT_EQUAL_PTR(&gBipolar1Cut.runtime.op, pOwner);
    TEST_ASSERT_EQUAL(1U, gBipolarCutSes);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 64.274f, gDacVal);  // x = 20 koruma başlangıç formülü
    TEST_ASSERT_EQUAL(1U, gBipolar1Cut.runtime.koruma_start);
    TEST_ASSERT_BITS_HIGH(BIPOLAR_LED_SARI_Pin, BIPOLAR_LED_SARI_GPIO_Port->ODR);
    TEST_ASSERT_BITS_LOW(BIPOLAR_LED_BEYAZ_Pin, BIPOLAR_LED_BEYAZ_GPIO_Port->ODR);
    TEST_ASSERT_EQUAL_INT(BIPOLAR_STATE_ACTIVE, gBipolar1Cut.runtime.durum);
    TEST_ASSERT_EQUAL_UINT32(1234U, gBipolar1Cut.runtime.okuma_tick);
    TEST_ASSERT_FALSE(gBipolar1Cut.runtime.yeniden_hesap);
}

/**
 * @brief 10 W ve 15 W kullanıcı değerleri düzeltilmiş pol değerleriyle hesaplanmalı
 */
void test_bipolar_yonetCut_idleStart_lowPolSubstitution(void) {
// -- Test için hazırlık adımları ------------------------------
    gBipolar1Cut.runtime.op.start = 1U;
    gBipolar1Cut.runtime.pol = 10.0f;
    genx_sendCmd_ExpectAndReturn("tsw 255,0", GENX_SUCCESS);
    genx_bipolarAc_Expect(BIPOLAR_MODE_CUT);
    genx_delay_Expect(200U);
// -------------------------------------------------------------

    bipolar_yonetCut(&gBipolar1Cut);

    TEST_ASSERT_FLOAT_WITHIN(0.001f, 2.0f, gBipolar1Cut.runtime.pol);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 43.2049f, gDacVal);
    TEST_ASSERT_EQUAL(0U, gBipolar1Cut.runtime.koruma_start);

    resetHandle(&gBipolar1Cut, BIPOLAR_CUTMODE_CUTTING, 15.0f);
    gBipolar1Cut.runtime.op.start = 1U;
    genx_sendCmd_ExpectAndReturn("tsw 255,0", GENX_SUCCESS);
    genx_bipolarAc_Expect(BIPOLAR_MODE_CUT);
    genx_delay_Expect(200U);

    bipolar_yonetCut(&gBipolar1Cut);

    TEST_ASSERT_FLOAT_WITHIN(0.001f, 9.0f, gBipolar1Cut.runtime.pol);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 51.6820f, gDacVal);
}

/**
 * @brief Koruma başlangıç sınırı: pol 19 W'ta kapalı, 20 W'ta açık
 */
void test_bipolar_yonetCut_idleStart_protectionStartBoundary19and20(void) {
// -- Test için hazırlık adımları ------------------------------
    resetHandle(&gBipolar1Cut, BIPOLAR_CUTMODE_CUTTING, 19.0f);
    gBipolar1Cut.runtime.op.start = 1U;
    genx_sendCmd_ExpectAndReturn("tsw 255,0", GENX_SUCCESS);
    genx_bipolarAc_Expect(BIPOLAR_MODE_CUT);
    genx_delay_Expect(200U);
// -------------------------------------------------------------

    bipolar_yonetCut(&gBipolar1Cut);

    TEST_ASSERT_EQUAL(0U, gBipolar1Cut.runtime.koruma_start);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 63.1649f, gDacVal);

    resetHandle(&gBipolar1Cut, BIPOLAR_CUTMODE_CUTTING, 20.0f);
    gBipolar1Cut.runtime.op.start = 1U;
    genx_sendCmd_ExpectAndReturn("tsw 255,0", GENX_SUCCESS);
    genx_bipolarAc_Expect(BIPOLAR_MODE_CUT);
    genx_delay_Expect(200U);

    bipolar_yonetCut(&gBipolar1Cut);

    TEST_ASSERT_EQUAL(1U, gBipolar1Cut.runtime.koruma_start);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 64.274f, gDacVal);
}

/**
 * @brief Sahiplik alınamazsa DAC uygulanmamalı, kanal BIPOLAR_STATE_IDLE kalmalı ve start temizlenmeli
 */
void test_bipolar_yonetCut_ownershipDenied_doesNotStart(void) {
// -- Test için hazırlık adımları ------------------------------
    gOwnResult = GENX_ERROR;
    gBipolar1Cut.runtime.op.start = 1U;
// -------------------------------------------------------------

    bipolar_yonetCut(&gBipolar1Cut);

    TEST_ASSERT_EQUAL_INT(BIPOLAR_STATE_IDLE, gBipolar1Cut.runtime.durum);
    TEST_ASSERT_EQUAL(0U, gBipolar1Cut.runtime.op.start);
    TEST_ASSERT_EQUAL((-42.0f), gDacVal);
}

/**
 * @brief Başka bir kanal aktifse çıkış başlatılmamalı
 */
void test_bipolar_yonetCut_otherChannelActive_blocksStart(void) {
// -- Test için hazırlık adımları ------------------------------
    // setUp'taki IgnoreAndReturn kapatılır
    genx_baskaAktifVarMi_StopIgnore();
    genx_baskaAktifVarMi_IgnoreAndReturn(true);
    gBipolar1Cut.runtime.op.start = 1U;
// -------------------------------------------------------------

    bipolar_yonetCut(&gBipolar1Cut);

    TEST_ASSERT_NULL(pOwner);
    TEST_ASSERT_EQUAL_INT(BIPOLAR_STATE_IDLE, gBipolar1Cut.runtime.durum);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, -42.0f, gDacVal);
}

/**
 * @brief Start düşünce aktif CUT kanalı sırayla durdurulmalı
 */
void test_bipolar_yonetCut_startCleared_stopsActiveChannel(void) {
// -- Test için hazırlık adımları ------------------------------
    BIPOLAR_LED_SARI_GPIO_Port->ODR = BIPOLAR_LED_SARI_Pin;
    gBipolar1Cut.runtime.durum = BIPOLAR_STATE_ACTIVE;
    gBipolar1Cut.runtime.op.start = 0U;
    gBipolar1Cut.runtime.olcum_sonuc = 3U;
    gBipolar1Cut.runtime.koruma_start = 1U;
    gBipolar1Cut.runtime.formul_ac = 2U;
    gBipolar1Cut.runtime.yeniden_hesap = true;

    // Sıra önemli: DAC (callback) -> röle kapatma -> sahiplik bırakma (callback) -> ekran
    genx_delay_Expect(100U);
    genx_bipolarKapat_Expect();
    genx_delay_Expect(300U);
    genx_sendCmd_ExpectAndReturn("tsw 255,1", GENX_SUCCESS);
// -------------------------------------------------------------

    bipolar_yonetCut(&gBipolar1Cut);

    TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.0f, gDacVal);
    TEST_ASSERT_EQUAL(2U, gBipolarCutSes);
    TEST_ASSERT_BITS_LOW(BIPOLAR_LED_SARI_Pin, BIPOLAR_LED_SARI_GPIO_Port->ODR);
    TEST_ASSERT_BITS_HIGH(BIPOLAR_LED_BEYAZ_Pin, BIPOLAR_LED_BEYAZ_GPIO_Port->ODR);
    TEST_ASSERT_EQUAL(0U, gBipolar1Cut.runtime.olcum_sonuc);
    TEST_ASSERT_EQUAL(0U, gBipolar1Cut.runtime.koruma_start);
    TEST_ASSERT_EQUAL(0U, gBipolar1Cut.runtime.formul_ac);
    TEST_ASSERT_FALSE(gBipolar1Cut.runtime.yeniden_hesap);
    TEST_ASSERT_EQUAL_INT(BIPOLAR_STATE_IDLE, gBipolar1Cut.runtime.durum);
    TEST_ASSERT_EQUAL_PTR(&gBipolar1Cut.runtime.op, pReleaseArg);
}

/**
 * @brief Çıkış gücü ölçümü 49 ms'de yapılmamalı, 50 ms'de yapılmalı
 */
void test_bipolar_yonetCut_active_samplingBoundary49and50ms(void) {
// -- Test için hazırlık adımları ------------------------------
    prepareMeasurement(&gBipolar1Cut, 100.0f, 2000U);
    gBipolar1Cut.runtime.olcum_sonuc = 0U;
    gFakeTickMs = 49U;
// -------------------------------------------------------------

    bipolar_yonetCut(&gBipolar1Cut);
    TEST_ASSERT_EQUAL(0U, gBipolar1Cut.runtime.olcum_sonuc);
    TEST_ASSERT_EQUAL_UINT32(0U, gBipolar1Cut.runtime.okuma_tick);

    gFakeTickMs = 50U;
    bipolar_yonetCut(&gBipolar1Cut);
    TEST_ASSERT_EQUAL(1U, gBipolar1Cut.runtime.olcum_sonuc);
    TEST_ASSERT_EQUAL_UINT32(50U, gBipolar1Cut.runtime.okuma_tick);
}

/**
 * @brief Ana sayfada değilken çıkış gücü ölçülmemeli
 */
void test_bipolar_yonetCut_active_notMainPage_doesNotSample(void) {
// -- Test için hazırlık adımları ------------------------------
    prepareMeasurement(&gBipolar1Cut, 100.0f, 2213U);
    gBipolar1Cut.runtime.olcum_sonuc = 0U;
    gAcikSayfa = UI_PAGE_PLATE;
// -------------------------------------------------------------

    bipolar_yonetCut(&gBipolar1Cut);

    TEST_ASSERT_EQUAL(0U, gBipolar1Cut.runtime.olcum_sonuc);
    TEST_ASSERT_EQUAL_UINT32(0U, gBipolar1Cut.runtime.okuma_tick);
}

/**
 * @brief Ölçüm sayacı yalnızca pol > 19 W ve koruma_start == 1 iken artmalı
 */
void test_bipolar_yonetCut_active_protectionCounterConditions(void) {
// -- Test için hazırlık adımları ------------------------------
    prepareMeasurement(&gBipolar1Cut, 19.0f, 2422U);
    gBipolar1Cut.runtime.olcum_sonuc = 0U;
// -------------------------------------------------------------

    bipolar_yonetCut(&gBipolar1Cut);
    TEST_ASSERT_EQUAL(0U, gBipolar1Cut.runtime.olcum_sonuc); // pol = 19

    gBipolar1Cut.runtime.pol = 19.5f;
    gFakeTickMs += 50U;
    bipolar_yonetCut(&gBipolar1Cut);
    TEST_ASSERT_EQUAL(1U, gBipolar1Cut.runtime.olcum_sonuc); // pol = 19.5
    TEST_ASSERT_FALSE(gBipolar1Cut.runtime.yeniden_hesap);

    gBipolar1Cut.runtime.koruma_start = 0U;
    gFakeTickMs += 50U;
    bipolar_yonetCut(&gBipolar1Cut);
    TEST_ASSERT_EQUAL(1U, gBipolar1Cut.runtime.olcum_sonuc); // koruma_start = 0
}

/**
 * @brief Ölçülen değer pol'dan küçükse ölçülen değerle yeniden hesaplanmalı
 */
void test_bipolar_yonetCut_active_measuredBelowPol_recalculatesWithMeasured(void) {
// -- Test için hazırlık adımları ------------------------------
    prepareMeasurement(&gBipolar1Cut, 100.0f, 1000U); // ölçülen 60 W
    genx_sendCmd_ExpectAndReturn("tsw 255,0", GENX_SUCCESS);
    genx_bipolarAc_Expect(BIPOLAR_MODE_CUT);
    genx_delay_Expect(200U);
// -------------------------------------------------------------

    bipolar_yonetCut(&gBipolar1Cut);

    TEST_ASSERT_EQUAL_UINT32(60U, gBipolar1Cut.runtime.koruma_veri);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 103.378f, gDacVal);
    TEST_ASSERT_EQUAL_PTR(&gBipolar1Cut.runtime.op, pOwner);
    TEST_ASSERT_EQUAL(0U, gBipolar1Cut.runtime.olcum_sonuc);
    TEST_ASSERT_EQUAL(0U, gBipolar1Cut.runtime.koruma_start);
    TEST_ASSERT_EQUAL(0U, gBipolar1Cut.runtime.formul_ac);
    TEST_ASSERT_FALSE(gBipolar1Cut.runtime.yeniden_hesap);
    TEST_ASSERT_EQUAL_UINT32(50U, gBipolar1Cut.runtime.okuma_tick);
}

/**
 * @brief Ölçülen değer pol'dan büyükse pol ile yeniden hesaplanmalı
 */
void test_bipolar_yonetCut_active_measuredAbovePol_recalculatesWithPol(void) {
// -- Test için hazırlık adımları ------------------------------
    prepareMeasurement(&gBipolar1Cut, 50.0f, 800U); // ölçülen 72 W
    genx_sendCmd_ExpectAndReturn("tsw 255,0", GENX_SUCCESS);
    genx_bipolarAc_Expect(BIPOLAR_MODE_CUT);
    genx_delay_Expect(200U);
// -------------------------------------------------------------

    bipolar_yonetCut(&gBipolar1Cut);

    TEST_ASSERT_EQUAL_UINT32(72U, gBipolar1Cut.runtime.koruma_veri);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 94.499f, gDacVal);
    TEST_ASSERT_EQUAL(0U, gBipolar1Cut.runtime.koruma_start);
}

/**
 * @brief Ölçülen değer 90 W ve üzerindeyse pol'dan küçük olsa bile pol ile yeniden hesaplanmalı
 */
void test_bipolar_yonetCut_active_measuredAbove90_recalculatesWithPol(void) {
// -- Test için hazırlık adımları ------------------------------
    prepareMeasurement(&gBipolar1Cut, 150.0f, 0U); // ölçülen 136 W
    genx_sendCmd_ExpectAndReturn("tsw 255,0", GENX_SUCCESS);
    genx_bipolarAc_Expect(BIPOLAR_MODE_CUT);
    genx_delay_Expect(200U);
// -------------------------------------------------------------

    bipolar_yonetCut(&gBipolar1Cut);

    TEST_ASSERT_EQUAL_UINT32(136U, gBipolar1Cut.runtime.koruma_veri);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 164.569f, gDacVal);
}

/**
 * @brief Ölçülen değer pol'a eşitse formül değişmemeli, DAC önceki watt değerinde kalmalı
 */
void test_bipolar_yonetCut_active_measuredEqualsPol_keepsWatt(void) {
// -- Test için hazırlık adımları ------------------------------
    prepareMeasurement(&gBipolar1Cut, 72.0f, 800U); // ölçülen 72 W
    gBipolar1Cut.runtime.watt = 55.0f;
    genx_sendCmd_ExpectAndReturn("tsw 255,0", GENX_SUCCESS);
    genx_bipolarAc_Expect(BIPOLAR_MODE_CUT);
    genx_delay_Expect(200U);
// -------------------------------------------------------------

    bipolar_yonetCut(&gBipolar1Cut);

    TEST_ASSERT_EQUAL_UINT32(72U, gBipolar1Cut.runtime.koruma_veri);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 55.0f, gDacVal);
    TEST_ASSERT_EQUAL(1U, gBipolar1Cut.runtime.koruma_start);
}

/**
 * @brief Ölçülen 20 W değeri 22 W'a çevrilmeli
 */
void test_bipolar_yonetCut_active_measured20_isReplacedBy22(void) {
// -- Test için hazırlık adımları ------------------------------
    prepareMeasurement(&gBipolar1Cut, 100.0f, 2600U);   // ölçülen 20 W
    genx_sendCmd_ExpectAndReturn("tsw 255,0", GENX_SUCCESS);
    genx_bipolarAc_Expect(BIPOLAR_MODE_CUT);
    genx_delay_Expect(200U);
// -------------------------------------------------------------

    bipolar_yonetCut(&gBipolar1Cut);

    TEST_ASSERT_EQUAL_UINT32(22U, gBipolar1Cut.runtime.koruma_veri);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 66.4713f, gDacVal);
}

/**
 * @brief Formül sonucu eksi değer ise ölçülen değer 0 watta sınırlanmalı
 */
void test_bipolar_yonetCut_active_negativeFormula_clampsToZero(void) {
// -- Test için hazırlık adımları ------------------------------
    prepareMeasurement(&gBipolar1Cut, 100.0f, 65535U);
    genx_sendCmd_ExpectAndReturn("tsw 255,0", GENX_SUCCESS);
    genx_bipolarAc_Expect(BIPOLAR_MODE_CUT);
    genx_delay_Expect(200U);
// -------------------------------------------------------------

    bipolar_yonetCut(&gBipolar1Cut);

    TEST_ASSERT_EQUAL_UINT32(0U, gBipolar1Cut.runtime.koruma_veri);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 40.714f, gDacVal);
}

/**
 * @brief Besleme gerilimi değeri yenilenmediyse koruma bayrakları setlenmemeli
 */
void test_bipolar_yonetCut_powerCheck_notNew_keepsFlagsClear(void) {
// -- Test için hazırlık adımları ------------------------------
    gBipolar1Cut.runtime.durum = BIPOLAR_STATE_ACTIVE;
    gBipolar1Cut.runtime.op.start = 1U;
    gBipolar1Cut.runtime.pol = 100.0f;
    gBipolar1Cut.runtime.okuma_tick = 0U;
    gFakeTickMs = 0U;
    gBipolar1Cut.runtime.user_watt = 100U;
    gPwrYeni = false;
// -------------------------------------------------------------

    bipolar_yonetCut(&gBipolar1Cut);

    TEST_ASSERT_EQUAL(0U, gPwrKoruma);
    TEST_ASSERT_EQUAL(0U, gBiPwrKoruma);
}

/**
 * @brief gHighVolt limitleri
 */
void test_bipolar_yonetCut_powerCheck_supplyThresholds(void) {
// -- Test için hazırlık adımları ------------------------------
    gBipolar1Cut.runtime.durum = BIPOLAR_STATE_ACTIVE;
    gBipolar1Cut.runtime.op.start = 1U;
    gBipolar1Cut.runtime.pol = 100.0f;
    gBipolar1Cut.runtime.okuma_tick = 0U;
    gFakeTickMs = 0U;
    gBipolar1Cut.runtime.user_watt = 100U;
    gPwrYeni = true;
// -------------------------------------------------------------

    gHighVolt = 2U;
    bipolar_yonetCut(&gBipolar1Cut);
    TEST_ASSERT_EQUAL(1U, gPwrKoruma);
    TEST_ASSERT_EQUAL(1U, gBiPwrKoruma);

    gPwrKoruma = 0U;
    gBiPwrKoruma = 0U;
    gHighVolt = 3U;
    bipolar_yonetCut(&gBipolar1Cut);
    TEST_ASSERT_EQUAL(0U, gPwrKoruma);
    TEST_ASSERT_EQUAL(1U, gBiPwrKoruma);

    gBiPwrKoruma = 0U;
    gHighVolt = 199U;
    bipolar_yonetCut(&gBipolar1Cut);
    TEST_ASSERT_EQUAL(1U, gBiPwrKoruma);

    gBiPwrKoruma = 0U;
    gHighVolt = 200U;
    bipolar_yonetCut(&gBipolar1Cut);
    TEST_ASSERT_EQUAL(0U, gBiPwrKoruma);
}

/**
 * @brief Besleme gerilimi denetimi yalnızca 10-200 W aralığında yapılmalı
 */
void test_bipolar_yonetCut_powerCheck_wattRange(void) {
// -- Test için hazırlık adımları ------------------------------
    gBipolar1Cut.runtime.durum = BIPOLAR_STATE_ACTIVE;
    gBipolar1Cut.runtime.op.start = 1U;
    gBipolar1Cut.runtime.pol = 100.0f;
    gBipolar1Cut.runtime.okuma_tick = 0U;
    gFakeTickMs = 0U;
    gPwrYeni = true;
    gHighVolt = 0U;
// -------------------------------------------------------------

    gBipolar1Cut.runtime.user_watt = 10U;
    bipolar_yonetCut(&gBipolar1Cut);
    TEST_ASSERT_EQUAL(1U, gBiPwrKoruma);

    gBiPwrKoruma = 0U;
    gBipolar1Cut.runtime.user_watt = 200U;
    bipolar_yonetCut(&gBipolar1Cut);
    TEST_ASSERT_EQUAL(1U, gBiPwrKoruma);

    gBiPwrKoruma = 0U;
    gBipolar1Cut.runtime.user_watt = 201U;
    bipolar_yonetCut(&gBipolar1Cut);
    TEST_ASSERT_EQUAL(0U, gBiPwrKoruma);
}

/**
 * @brief Mod tablosunda bulunamayan modda besleme gerilimi denetimi yapılmamalı
 */
void test_bipolar_yonetCut_powerCheck_unknownMode_isSkipped(void) {
// -- Test için hazırlık adımları ------------------------------
    gBipolar1Cut.runtime.durum = BIPOLAR_STATE_ACTIVE;
    gBipolar1Cut.runtime.op.start = 1U;
    gBipolar1Cut.runtime.pol = 100.0f;
    gBipolar1Cut.runtime.okuma_tick = 0U;
    gFakeTickMs = 0U;
    gBipolar1Cut.runtime.user_mode = 42U;
    gBipolar1Cut.runtime.user_watt = 100U;
    gPwrYeni = true;
    gHighVolt = 0U;
// -------------------------------------------------------------

    bipolar_yonetCut(&gBipolar1Cut);

    TEST_ASSERT_EQUAL(0U, gPwrKoruma);
    TEST_ASSERT_EQUAL(0U, gBiPwrKoruma);
}

void test_bipolar_pwrKontrol_wattBelowHvMin_doesNotSetProtection(void) {

    const Bipolar_ModeInfo_t *pModBilgi = bipolar_modBul(gBipolar1Cut.pCfg->function, gBipolar1Cut.runtime.user_mode);

    TEST_ASSERT_NOT_NULL(pModBilgi);
    TEST_ASSERT_TRUE(pModBilgi->hv_min_watt > 0U);

    gBipolar1Cut.runtime.user_watt = pModBilgi->hv_min_watt - 1U;

    gPwrYeni = true;
    gHighVolt = 0U;
    gPwrKoruma = 0U;
    gBiPwrKoruma = 0U;

    bipolar_pwrKontrol(&gBipolar1Cut);

    TEST_ASSERT_EQUAL_UINT8(0U, gPwrKoruma);
    TEST_ASSERT_EQUAL_UINT8(0U, gBiPwrKoruma);
}

/* =========================================================================
 * bipolar_yonetCoag() testleri
 * ========================================================================= */

/**
 * @brief Start kapalı ve kanal BIPOLAR_STATE_IDLE iken hiçbir işlem yapılmamalı
 */
void test_bipolar_yonetCoag_startClearAndIdle_doesNothing(void) {

    bipolar_yonetCoag(&gBipolar1Coag);

    TEST_ASSERT_EQUAL_INT(BIPOLAR_STATE_IDLE, gBipolar1Coag.runtime.durum);
    TEST_ASSERT_NULL(pOwner);
}

/**
 * @brief Boştaki COAG başlatılmalı
 */
void test_bipolar_yonetCoag_idleStart_startsOutput(void) {
// -- Test için hazırlık adımları ------------------------------
    BIPOLAR_LED_BEYAZ_GPIO_Port->ODR = BIPOLAR_LED_BEYAZ_Pin;
    gFakeTickMs = 1234U;
    gBipolar1Coag.runtime.op.start = 1U;
    gBipolar1Coag.runtime.pol = 100.0f;

    // Sıra önemli: sahiplik (callback) -> ekran kilidi -> röle -> DAC (callback) -> LED (callback)
    genx_sendCmd_ExpectAndReturn("tsw 255,0", GENX_SUCCESS);
    genx_bipolarAc_Expect(BIPOLAR_MODE_COAG);
    genx_delay_Expect(200U);
// -------------------------------------------------------------

    bipolar_yonetCoag(&gBipolar1Coag);

    TEST_ASSERT_EQUAL_PTR(&gBipolar1Coag.runtime.op, pOwner);
    TEST_ASSERT_EQUAL(1U, gBipolarCoagSes);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 57.773f, gDacVal); // x = 20 koruma başlangıç formülü
    TEST_ASSERT_EQUAL(1U, gBipolar1Coag.runtime.koruma_start);
    TEST_ASSERT_BITS_HIGH(BIPOLAR_LED_MAVI_Pin, BIPOLAR_LED_MAVI_GPIO_Port->ODR);
    TEST_ASSERT_BITS_LOW(BIPOLAR_LED_BEYAZ_Pin, BIPOLAR_LED_BEYAZ_GPIO_Port->ODR);
    TEST_ASSERT_EQUAL_INT(BIPOLAR_STATE_ACTIVE, gBipolar1Coag.runtime.durum);
    TEST_ASSERT_EQUAL_UINT32(1234U, gBipolar1Coag.runtime.okuma_tick);
    TEST_ASSERT_FALSE(gBipolar1Coag.runtime.yeniden_hesap);
}

/**
 * @brief 10 watt kullanıcı değeri düzeltilmiş pol değeriyle hesaplanmalı
 */
void test_bipolar_yonetCoag_idleStart_lowPolSubstitution(void) {
// -- Test için hazırlık adımları ------------------------------
    gBipolar1Coag.runtime.op.start = 1U;
    gBipolar1Coag.runtime.pol = 10.0f;
    genx_sendCmd_ExpectAndReturn("tsw 255,0", GENX_SUCCESS);
    genx_bipolarAc_Expect(BIPOLAR_MODE_COAG);
    genx_delay_Expect(200U);
// -------------------------------------------------------------

    bipolar_yonetCoag(&gBipolar1Coag);

    TEST_ASSERT_FLOAT_WITHIN(0.001f, 7.0f, gBipolar1Coag.runtime.pol);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 42.95357f, gDacVal);
    TEST_ASSERT_EQUAL(0U, gBipolar1Coag.runtime.koruma_start);
}

/**
 * @brief Koruma başlangıç sınırı: pol 19 watta kapalı, 20 watta açık
 */
void test_bipolar_yonetCoag_idleStart_protectionStartBoundary19and20(void) {
// -- Test için hazırlık adımları ------------------------------
    resetHandle(&gBipolar1Coag, BIPOLAR_STD_COAGMODE_STANDARD, 19.0f);
    gBipolar1Coag.runtime.op.start = 1U;
    genx_sendCmd_ExpectAndReturn("tsw 255,0", GENX_SUCCESS);
    genx_bipolarAc_Expect(BIPOLAR_MODE_COAG);
    genx_delay_Expect(200U);
// -------------------------------------------------------------

    bipolar_yonetCoag(&gBipolar1Coag);

    TEST_ASSERT_EQUAL(0U, gBipolar1Coag.runtime.koruma_start);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 56.6692f, gDacVal);

    resetHandle(&gBipolar1Coag, BIPOLAR_STD_COAGMODE_STANDARD, 20.0f);
    gBipolar1Coag.runtime.op.start = 1U;
    genx_sendCmd_ExpectAndReturn("tsw 255,0", GENX_SUCCESS);
    genx_bipolarAc_Expect(BIPOLAR_MODE_COAG);
    genx_delay_Expect(200U);

    bipolar_yonetCoag(&gBipolar1Coag);

    TEST_ASSERT_EQUAL(1U, gBipolar1Coag.runtime.koruma_start);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 57.773f, gDacVal);
}

/**
 * @brief Sahiplik alınamazsa DAC uygulanmamalı, kanal BIPOLAR_STATE_IDLE kalmalı ve start temizlenmeli
 */
void test_bipolar_yonetCoag_ownershipDenied_doesNotStart(void) {
// -- Test için hazırlık adımları ------------------------------
    gOwnResult = GENX_ERROR;
    gBipolar1Coag.runtime.op.start = 1U;
// -------------------------------------------------------------

    bipolar_yonetCoag(&gBipolar1Coag);

    TEST_ASSERT_EQUAL_INT(BIPOLAR_STATE_IDLE, gBipolar1Coag.runtime.durum);
    TEST_ASSERT_EQUAL(0U, gBipolar1Coag.runtime.op.start);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, -42.0f, gDacVal);
}

/**
 * @brief Başka bir kanal aktifse çıkış başlatılmamalı
 */
void test_bipolar_yonetCoag_otherChannelActive_blocksStart(void) {
// -- Test için hazırlık adımları ------------------------------
    // setUp'taki IgnoreAndReturn kapatılır
    genx_baskaAktifVarMi_StopIgnore();
    genx_baskaAktifVarMi_IgnoreAndReturn(true);
    gBipolar1Coag.runtime.op.start = 1U;
// -------------------------------------------------------------

    bipolar_yonetCoag(&gBipolar1Coag);

    TEST_ASSERT_NULL(pOwner);
    TEST_ASSERT_EQUAL_INT(BIPOLAR_STATE_IDLE, gBipolar1Coag.runtime.durum);
}

/**
 * @brief Start düşünce aktif COAG kanalı sırayla durdurulmalı
 */
void test_bipolar_yonetCoag_startCleared_stopsActiveChannel(void) {
// -- Test için hazırlık adımları ------------------------------
    BIPOLAR_LED_MAVI_GPIO_Port->ODR = BIPOLAR_LED_MAVI_Pin;
    gBipolar1Coag.runtime.durum = BIPOLAR_STATE_ACTIVE;
    gBipolar1Coag.runtime.op.start = 0U;
    gBipolar1Coag.runtime.olcum_sonuc = 3U;
    gBipolar1Coag.runtime.koruma_start = 1U;
    gBipolar1Coag.runtime.formul_ac = 2U;
    gBipolar1Coag.runtime.yeniden_hesap = true;

    // Sıra önemli: DAC (callback) -> röle kapatma -> sahiplik bırakma (callback) -> ekran
    genx_delay_Expect(100U);
    genx_bipolarKapat_Expect();
    genx_delay_Expect(100U);
    genx_sendCmd_ExpectAndReturn("tsw 255,1", GENX_SUCCESS);
// -------------------------------------------------------------

    bipolar_yonetCoag(&gBipolar1Coag);

    TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.0f, gDacVal);
    TEST_ASSERT_EQUAL(2U, gBipolarCoagSes);
    TEST_ASSERT_BITS_LOW(BIPOLAR_LED_MAVI_Pin, BIPOLAR_LED_MAVI_GPIO_Port->ODR);
    TEST_ASSERT_BITS_HIGH(BIPOLAR_LED_BEYAZ_Pin, BIPOLAR_LED_BEYAZ_GPIO_Port->ODR);
    TEST_ASSERT_EQUAL(0U, gBipolar1Coag.runtime.olcum_sonuc);
    TEST_ASSERT_EQUAL(0U, gBipolar1Coag.runtime.koruma_start);
    TEST_ASSERT_EQUAL(0U, gBipolar1Coag.runtime.formul_ac);
    TEST_ASSERT_FALSE(gBipolar1Coag.runtime.yeniden_hesap);
    TEST_ASSERT_EQUAL_INT(BIPOLAR_STATE_IDLE, gBipolar1Coag.runtime.durum);
    TEST_ASSERT_EQUAL_PTR(&gBipolar1Coag.runtime.op, pReleaseArg);
}

/**
 * @brief Çıkış gücü 49 ms'de okunmamalı, 50 ms'de okunup gLigasureWattYaz'a yazılmalı
 */
void test_bipolar_yonetCoag_active_samplingBoundary49and50ms(void) {
// -- Test için hazırlık adımları ------------------------------
    gBipolar1Coag.runtime.durum = BIPOLAR_STATE_ACTIVE;
    gBipolar1Coag.runtime.op.start = 1U;
    gBipolar1Coag.runtime.pol = 10.0f;
    gBipolar1Coag.runtime.okuma_tick = 0U;
    gFakeTickMs = 0U;
    gAdc1DmaBuff[ADC_CH_BIPOLAR_PWR] = 1234U;
    gFakeTickMs = 49U;
// -------------------------------------------------------------

    bipolar_yonetCoag(&gBipolar1Coag);
    TEST_ASSERT_EQUAL_UINT32(0U, gLigasureWattYaz);
    TEST_ASSERT_EQUAL_UINT32(0U, gBipolar1Coag.runtime.okuma_tick);

    gFakeTickMs = 50U;
    bipolar_yonetCoag(&gBipolar1Coag);
    TEST_ASSERT_EQUAL_UINT32(1234U, gLigasureWattYaz);
    TEST_ASSERT_EQUAL_UINT32(50U, gBipolar1Coag.runtime.okuma_tick);
}

/**
 * @brief Ana sayfada değilken çıkış gücü okunmamalı
 */
void test_bipolar_yonetCoag_active_notMainPage_doesNotSample(void) {
// -- Test için hazırlık adımları ------------------------------
    gBipolar1Coag.runtime.durum = BIPOLAR_STATE_ACTIVE;
    gBipolar1Coag.runtime.op.start = 1U;
    gBipolar1Coag.runtime.pol = 10.0f;
    gBipolar1Coag.runtime.okuma_tick = 0U;
    gFakeTickMs = 0U;
    gAdc1DmaBuff[ADC_CH_BIPOLAR_PWR] = 1234U;
    gFakeTickMs = 50U;
    gAcikSayfa = UI_PAGE_PLATE;
// -------------------------------------------------------------

    bipolar_yonetCoag(&gBipolar1Coag);

    TEST_ASSERT_EQUAL_UINT32(0U, gLigasureWattYaz); // ölçülen değer 0 kalır
}

/**
 * @brief Ölçüm sayacı yalnızca pol >= 20 ve koruma_start == 1 iken artmalı
 */
void test_bipolar_yonetCoag_active_protectionCounterConditions(void) {
// -- Test için hazırlık adımları ------------------------------
    prepareMeasurement(&gBipolar1Coag, 19.0f, 2000U);
    gBipolar1Coag.runtime.olcum_sonuc = 0U;
// -------------------------------------------------------------

    bipolar_yonetCoag(&gBipolar1Coag);
    TEST_ASSERT_EQUAL(0U, gBipolar1Coag.runtime.olcum_sonuc); // pol = 19.0

    gBipolar1Coag.runtime.pol = 20.0f;
    gFakeTickMs += 50U;
    bipolar_yonetCoag(&gBipolar1Coag);
    TEST_ASSERT_EQUAL(1U, gBipolar1Coag.runtime.olcum_sonuc); // pol = 20
    TEST_ASSERT_FALSE(gBipolar1Coag.runtime.yeniden_hesap);

    gBipolar1Coag.runtime.koruma_start = 0U;
    gFakeTickMs += 50U;
    bipolar_yonetCoag(&gBipolar1Coag);
    TEST_ASSERT_EQUAL(1U, gBipolar1Coag.runtime.olcum_sonuc); // koruma_start = 0
}

/**
 * @brief Ölçülen değer pol'dan küçükse ölçülen değerle yeniden hesaplanmalı
 */
void test_bipolar_yonetCoag_active_measuredBelowPol_recalculatesWithMeasured(void) {
// -- Test için hazırlık adımları ------------------------------
    prepareMeasurement(&gBipolar1Coag, 100.0f, 1500U); // ölçülen 82
    genx_sendCmd_ExpectAndReturn("tsw 255,0", GENX_SUCCESS);
    genx_bipolarAc_Expect(BIPOLAR_MODE_COAG);
    genx_delay_Expect(200U);
// -------------------------------------------------------------

    bipolar_yonetCoag(&gBipolar1Coag);

    TEST_ASSERT_EQUAL_UINT32(82U, gBipolar1Coag.runtime.koruma_veri);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 115.5977f, gDacVal);
    TEST_ASSERT_EQUAL_PTR(&gBipolar1Coag.runtime.op, pOwner);
    TEST_ASSERT_EQUAL(0U, gBipolar1Coag.runtime.olcum_sonuc);
    TEST_ASSERT_EQUAL(0U, gBipolar1Coag.runtime.koruma_start);
    TEST_ASSERT_EQUAL(0U, gBipolar1Coag.runtime.formul_ac);
    TEST_ASSERT_FALSE(gBipolar1Coag.runtime.yeniden_hesap);
}

/**
 * @brief Ölçülen değer pol'dan büyükse pol ile yeniden hesaplanmalı
 */
void test_bipolar_yonetCoag_active_measuredAbovePol_recalculatesWithPol(void) {
// -- Test için hazırlık adımları ------------------------------
    prepareMeasurement(&gBipolar1Coag, 100.0f, 1000U);  // ölçülen 102
    genx_sendCmd_ExpectAndReturn("tsw 255,0", GENX_SUCCESS);
    genx_bipolarAc_Expect(BIPOLAR_MODE_COAG);
    genx_delay_Expect(200U);
// -------------------------------------------------------------

    bipolar_yonetCoag(&gBipolar1Coag);

    TEST_ASSERT_EQUAL_UINT32(102U, gBipolar1Coag.runtime.koruma_veri);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 128.941f, gDacVal);
}

/**
 * @brief Ölçülen değer 120 ve üzerindeyse pol'dan küçük olsa bile pol ile yeniden hesaplanmalı
 */
void test_bipolar_yonetCoag_active_measuredAbove120_recalculatesWithPol(void) {
// -- Test için hazırlık adımları ------------------------------
    prepareMeasurement(&gBipolar1Coag, 200.0f, 0U); // ölçülen 150
    genx_sendCmd_ExpectAndReturn("tsw 255,0", GENX_SUCCESS);
    genx_bipolarAc_Expect(BIPOLAR_MODE_COAG);
    genx_delay_Expect(200U);
// -------------------------------------------------------------

    bipolar_yonetCoag(&gBipolar1Coag);

    TEST_ASSERT_EQUAL_UINT32(150U, gBipolar1Coag.runtime.koruma_veri);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 183.341f, gDacVal);
}

/**
 * @brief Ölçülen değer pol'a eşitse formül değişmemeli, DAC önceki watt değerinde kalmalı
 */
void test_bipolar_yonetCoag_active_measuredEqualsPol_keepsWatt(void) {
// -- Test için hazırlık adımları ------------------------------
    prepareMeasurement(&gBipolar1Coag, 64.0f, 2000U); // ölçülen 64
    gBipolar1Coag.runtime.watt = 55.0f;
    genx_sendCmd_ExpectAndReturn("tsw 255,0", GENX_SUCCESS);
    genx_bipolarAc_Expect(BIPOLAR_MODE_COAG);
    genx_delay_Expect(200U);
// -------------------------------------------------------------

    bipolar_yonetCoag(&gBipolar1Coag);

    TEST_ASSERT_EQUAL_UINT32(64U, gBipolar1Coag.runtime.koruma_veri);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 55.0f, gDacVal);
    TEST_ASSERT_EQUAL(1U, gBipolar1Coag.runtime.koruma_start);
}

/**
 * @brief Standart modda besleme gerilimi denetimi yalnızca 10-150 watt aralığında yapılmalı
 */
void test_bipolar_yonetCoag_powerCheck_standardWattRange(void) {
// -- Test için hazırlık adımları ------------------------------
    gBipolar1Coag.runtime.durum = BIPOLAR_STATE_ACTIVE;
    gBipolar1Coag.runtime.op.start = 1U;
    gBipolar1Coag.runtime.pol = 100.0f;
    gBipolar1Coag.runtime.okuma_tick = 0U;
    gFakeTickMs = 0U;
    gPwrYeni = true;
    gHighVolt = 0U;
// -------------------------------------------------------------

    gBipolar1Coag.runtime.user_watt = 150U;
    bipolar_yonetCoag(&gBipolar1Coag);
    TEST_ASSERT_EQUAL(1U, gPwrKoruma);
    TEST_ASSERT_EQUAL(1U, gBiPwrKoruma);

    gPwrKoruma = 0U;
    gBiPwrKoruma = 0U;
    gBipolar1Coag.runtime.user_watt = 151U;
    bipolar_yonetCoag(&gBipolar1Coag);
    TEST_ASSERT_EQUAL(0U, gPwrKoruma);
    TEST_ASSERT_EQUAL(0U, gBiPwrKoruma);
}

/**
 * @brief Seal modlarında besleme gerilimi denetimi yapılmamalı
 */
void test_bipolar_yonetCoag_powerCheck_sealMode_isSkipped(void) {
// -- Test için hazırlık adımları ------------------------------
    gBipolar1Coag.runtime.durum = BIPOLAR_STATE_ACTIVE;
    gBipolar1Coag.runtime.op.start = 1U;
    gBipolar1Coag.runtime.pol = 100.0f;
    gBipolar1Coag.runtime.okuma_tick = 0U;
    gFakeTickMs = 0U;
    gBipolar1Coag.runtime.user_mode = BIPOLAR_SEAL_COAGMODE_LIGATION;
    gBipolar1Coag.runtime.user_watt = 100U;
    gPwrYeni = true;
    gHighVolt = 0U;
// -------------------------------------------------------------

    bipolar_yonetCoag(&gBipolar1Coag);

    TEST_ASSERT_EQUAL(0U, gPwrKoruma);
    TEST_ASSERT_EQUAL(0U, gBiPwrKoruma);
}

/**
 * @brief AUTOSTOP modunda autostop yalnızca çıkış gücü üst limitin üzerine 
 *      çıkınca devreye girmeli
 */
void test_bipolar_yonetCoag_autostop_armsAboveHighLimit(void) {
// -- Test için hazırlık adımları ------------------------------
    gBipolar1Coag.runtime.durum = BIPOLAR_STATE_ACTIVE;
    gBipolar1Coag.runtime.op.start = 1U;
    gBipolar1Coag.runtime.pol = 100.0f;
    gBipolar1Coag.runtime.okuma_tick = 0U;
    gFakeTickMs = 0U;
    gBipolar1Coag.runtime.user_mode = BIPOLAR_STD_COAGMODE_STOP;
    gLigasurePedal = 1U;
    const Bipolar_ModeInfo_t *pModBilgi = bipolar_modBul(gBipolar1Coag.pCfg->function, gBipolar1Coag.runtime.user_mode);
// -------------------------------------------------------------

    gLigasureWattYaz = pModBilgi->stop_high;
    bipolar_yonetCoag(&gBipolar1Coag);
    TEST_ASSERT_EQUAL(0U, gBipolar1Coag.runtime.autostop_etkin);

    gLigasureWattYaz = pModBilgi->stop_high + 1U;
    bipolar_yonetCoag(&gBipolar1Coag);
    TEST_ASSERT_EQUAL(1U, gBipolar1Coag.runtime.autostop_etkin);
    TEST_ASSERT_EQUAL(1U, gBipolar1Coag.runtime.op.start);
}

/**
 * @brief gLigasurePedal bayrağı yokken autostop devreye girmemeli
 */
void test_bipolar_yonetCoag_autostop_pedalFlagClear_doesNotArm(void) {
// -- Test için hazırlık adımları ------------------------------
    gBipolar1Coag.runtime.durum = BIPOLAR_STATE_ACTIVE;
    gBipolar1Coag.runtime.op.start = 1U;
    gBipolar1Coag.runtime.pol = 100.0f;
    gBipolar1Coag.runtime.okuma_tick = 0U;
    gFakeTickMs = 0U;
    gBipolar1Coag.runtime.user_mode = BIPOLAR_STD_COAGMODE_STOP;
    gLigasurePedal = 0U;
    gLigasureWattYaz = 501U;
// -------------------------------------------------------------

    bipolar_yonetCoag(&gBipolar1Coag);

    TEST_ASSERT_EQUAL(0U, gBipolar1Coag.runtime.autostop_etkin);
}

/**
 * @brief Autostopsuz veya tanımsız modda autostop devreye girmemeli
 */
void test_bipolar_yonetCoag_autostop_noStopMode_doesNotArm(void) {
// -- Test için hazırlık adımları ------------------------------
    gBipolar1Coag.runtime.durum = BIPOLAR_STATE_ACTIVE;
    gBipolar1Coag.runtime.op.start = 1U;
    gBipolar1Coag.runtime.pol = 100.0f;
    gBipolar1Coag.runtime.okuma_tick = 0U;
    gFakeTickMs = 0U;
    gLigasurePedal = 1U;
    gLigasureWattYaz = 1000U;
// -------------------------------------------------------------

    bipolar_yonetCoag(&gBipolar1Coag); // standart
    TEST_ASSERT_EQUAL(0U, gBipolar1Coag.runtime.autostop_etkin);

    gBipolar1Coag.runtime.user_mode = 42U; // tanımsız
    bipolar_yonetCoag(&gBipolar1Coag);
    TEST_ASSERT_EQUAL(0U, gBipolar1Coag.runtime.autostop_etkin);
}

/**
 * @brief Seal modunda autostop üst sınır
 */
void test_bipolar_yonetCoag_autostop_sealMode_armsAboveHighLimit(void) {
// -- Test için hazırlık adımları ------------------------------
    gBipolar1Coag.runtime.durum = BIPOLAR_STATE_ACTIVE;
    gBipolar1Coag.runtime.op.start = 1U;
    gBipolar1Coag.runtime.pol = 100.0f;
    gBipolar1Coag.runtime.okuma_tick = 0U;
    gFakeTickMs = 0U;
    gBipolar1Coag.runtime.user_mode = BIPOLAR_SEAL_COAGMODE_LIGATION;
    gLigasurePedal = 1U;
    const Bipolar_ModeInfo_t *pModBilgi = bipolar_modBul(gBipolar1Coag.pCfg->function, gBipolar1Coag.runtime.user_mode);
// -------------------------------------------------------------

    gLigasureWattYaz = pModBilgi->stop_high;
    bipolar_yonetCoag(&gBipolar1Coag);
    TEST_ASSERT_EQUAL_UINT8(0U, gBipolar1Coag.runtime.autostop_etkin);

    gLigasureWattYaz = pModBilgi->stop_high + 1U;
    bipolar_yonetCoag(&gBipolar1Coag);
    TEST_ASSERT_EQUAL_UINT8(1U, gBipolar1Coag.runtime.autostop_etkin);
}

/**
 * @brief Çıkış gücü alt limitinin altına düşünce start düşürülmeli, bayraklar temizlenmeli 
 *      ve bir sonraki çağrıda çıkış durdurulmalı
 */
void test_bipolar_yonetCoag_autostop_belowLowLimit_stopsOutput(void) {
// -- Test için hazırlık adımları ------------------------------
    gBipolar1Coag.runtime.durum = BIPOLAR_STATE_ACTIVE;
    gBipolar1Coag.runtime.op.start = 1U;
    gBipolar1Coag.runtime.pol = 100.0f;
    gBipolar1Coag.runtime.okuma_tick = 0U;
    gFakeTickMs = 0U;
    gBipolar1Coag.runtime.user_mode = BIPOLAR_STD_COAGMODE_STOP;
    gBipolar1Coag.runtime.autostop_etkin = 1U;
    gBipolar1Coag.runtime.basma = 7U;
    gBipolar1Coag.runtime.birakma = 9U;
    gLigasurePedal = 1U;
    gLigasureWattYaz = 399U;
// -------------------------------------------------------------

    // İlk çağrıda yalnızca start düşürülür, çıkış durdurma bir sonraki çağrıya kalır
    bipolar_yonetCoag(&gBipolar1Coag);

    TEST_ASSERT_EQUAL_UINT8(0U, gBipolar1Coag.runtime.autostop_etkin);
    TEST_ASSERT_EQUAL_UINT8(1U, gAutoStop2);
    TEST_ASSERT_EQUAL_UINT32(0U, gBipolar1Coag.runtime.basma);
    TEST_ASSERT_EQUAL_UINT32(0U, gBipolar1Coag.runtime.birakma);
    TEST_ASSERT_EQUAL_UINT8(0U, gBipolar1Coag.runtime.op.start);
    TEST_ASSERT_EQUAL_UINT8(0U, gLigasurePedal);
    TEST_ASSERT_EQUAL_INT(BIPOLAR_STATE_ACTIVE, gBipolar1Coag.runtime.durum);

    // Sıra önemli: röle kapatma -> sahiplik bırakma (callback) -> ekran
    genx_delay_Expect(100U);
    genx_bipolarKapat_Expect();
    genx_delay_Expect(100U);
    genx_sendCmd_ExpectAndReturn("tsw 255,1", GENX_SUCCESS);

    bipolar_yonetCoag(&gBipolar1Coag);

    TEST_ASSERT_EQUAL_INT(BIPOLAR_STATE_IDLE, gBipolar1Coag.runtime.durum);
    TEST_ASSERT_EQUAL_PTR(&gBipolar1Coag.runtime.op, pReleaseArg);
}

/**
 * @brief Çıkış gücü alt eşiğe eşitken autostop bırakılmamalı
 */
void test_bipolar_yonetCoag_autostop_atLowLimit_keepsOutput(void) {
// -- Test için hazırlık adımları ------------------------------
    gBipolar1Coag.runtime.durum = BIPOLAR_STATE_ACTIVE;
    gBipolar1Coag.runtime.op.start = 1U;
    gBipolar1Coag.runtime.pol = 100.0f;
    gBipolar1Coag.runtime.okuma_tick = 0U;
    gFakeTickMs = 0U;
    gBipolar1Coag.runtime.user_mode = BIPOLAR_STD_COAGMODE_STOP;
    gBipolar1Coag.runtime.autostop_etkin = 1U;
    gLigasurePedal = 1U;
    gLigasureWattYaz = 400U;
// -------------------------------------------------------------

    bipolar_yonetCoag(&gBipolar1Coag);

    TEST_ASSERT_EQUAL_UINT8(1U, gBipolar1Coag.runtime.autostop_etkin);
    TEST_ASSERT_EQUAL_UINT8(1U, gBipolar1Coag.runtime.op.start);
    TEST_ASSERT_EQUAL_UINT8(0U, gAutoStop2);
    TEST_ASSERT_EQUAL_UINT8(1U, gLigasurePedal);
}