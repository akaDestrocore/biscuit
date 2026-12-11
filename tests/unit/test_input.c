/**
 * @file   test_input.c
 * @brief  Core/Src/input.c için host tarafında çalışan birim testleri.
 *
 * @details input.c doğrudan include edilir (beyaz kutu): statik fonksiyonlar ve modül sayaçları
 *          (`gHandBasma`, `gTekPedalBirakma` vb.) testler tarafından okunup sıfırlanabilir.
 */

#include "unity.h"

#include <string.h>
#include <stdint.h>
#include <stddef.h>

#include "input.c"
#include "memory_setup.h"
#include "mock_stm32f4xx_hal_gpio.h"
#include "mock_core.h"
#include "mock_monopolar.h"
#include "mock_bipolar.h"
#include "model_setup.h"

/* =========================================================================
 * input.c'nin beklediği değişkenler
 * ========================================================================= */
UI_Page_e gAcikSayfa;
uint8_t gAlarmPlate;
uint8_t gPedalError3;
Pedal_e gSeciliPedal;
uint8_t gBipolarHand;
uint8_t gAutoStopTekPedal;
uint8_t gAutoStopCiftPedal;
uint8_t gAutoStop2;
uint8_t gLigasurePedal;
uint32_t gLigasureWattYaz;

Monopolar_Handle_t gMono1Cut;
Monopolar_Handle_t gMono1Coag;
Monopolar_Handle_t gMono2Cut;
Monopolar_Handle_t gMono2Coag;
Bipolar_Handle_t gBipolar1Cut;
Bipolar_Handle_t gBipolar1Coag;
Bipolar_Handle_t *gBipolarHandSahibi;
Bipolar_Handle_t gBipolar2Cut;
Bipolar_Handle_t gBipolar2Coag;

/* =========================================================================
 * Özel değişkenler
 * ========================================================================= */

static const Bipolar_Config_t gTestCoagCfg = {
    .function = BIPOLAR_ISLEV_COAG
};

static const Bipolar_ModeInfo_t gModeNoAutoStop = {
    .function = BIPOLAR_ISLEV_COAG,
    .stop_high = 0U
};

static const Bipolar_ModeInfo_t gModeAutoStop = {
    .function = BIPOLAR_ISLEV_COAG,
    .stop_high = 550U,
    .stop_low = 450U 
};

static const Bipolar_ModeInfo_t *pModeInfo = NULL;
static bool gDebounceDone = false;
static bool gOtherActive = false;

/* =========================================================================
 * Yardımcı fonksiyonlar
 * ========================================================================= */

/**
 * @brief Bir giriş pinini lojik 0 yapar
 * @param pPort GPIO portu
 * @param pin Pin maskesi
 * @retval None
 */
static void pressPin(GPIO_TypeDef *pPort, uint16_t pin) {

    pPort->IDR &= ~((uint32_t)pin);
}

/**
 * @brief Monopolar tarama beklentilerini kurup input_yonet() fonksiyonunu çağırır
 * @retval None
  */
static void runInputYonet(void) {

    monopolar_girisTara_Expect(&gMono1Cut);
    monopolar_girisTara_Expect(&gMono1Coag);
    monopolar_girisTara_Expect(&gMono2Cut);
    monopolar_girisTara_Expect(&gMono2Coag);
    input_yonet();
}

/**
 * @brief CUT pedalına basılı ve debounce dolmuş halde input_yonet() fonksiyonunu çağırır
 * @retval None
 */
static void runWithPedalPressed(GPIO_TypeDef *pPort, uint16_t pin) {

    pressPin(pPort, pin);
    gDebounceDone = true;
    runInputYonet();
}

/* =========================================================================
 * HAL ve core callback'leri
 * ========================================================================= */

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
 * @brief genx_sayacBittiMi() için CMock callback'i. Koşul sağlanıyorsa ve debounce dolduysa başarılı döner
 * @param kosul Sayacın çalışma koşulu
 * @param pBasla Sayaç değişkeni (kullanılmıyor)
 * @param numCalls CMock çağrı sayacı (kullanılmıyor)
 * @retval GENX_SUCCESS süre doldu, GENX_ERROR dolmadı
 */
static Genx_Status_t cbGenxSayacBittiMi(bool kosul, uint32_t *pBasla, int numCalls) {

    (void)pBasla;
    (void)numCalls;

    return ((true == kosul) && (true == gDebounceDone)) ? GENX_SUCCESS : GENX_ERROR;
}

/**
 * @brief genx_baskaAktifVarMi() için CMock callback'i
 * @param pSelf Sorgulayan kanal, yoksa NULL
 * @param numCalls CMock çağrı sayacı (kullanılmıyor)
 * @retval true başka kanal aktif, false hiçbiri aktif değil
 */
static bool cbGenxBaskaAktifVarMi(const Core_Channel_t *pSelf, int numCalls) {

    const Core_Channel_t * const pChannels[] = {
        
        &gMono1Cut.runtime.op, 
        &gMono1Coag.runtime.op,
        &gMono2Cut.runtime.op, 
        &gMono2Coag.runtime.op,
        &gBipolar1Cut.runtime.op, 
        &gBipolar1Coag.runtime.op,
        &gBipolar2Cut.runtime.op, 
        &gBipolar2Coag.runtime.op
    };
    
    bool isActive = gOtherActive;
    (void)numCalls;

    for (uint32_t i = 0U; i < (sizeof(pChannels) / sizeof(pChannels[0])); i++) {
        
        if ((pSelf != pChannels[i]) && (0U != pChannels[i]->start)) {
            isActive = true;
        }
    }

    return isActive;
}

/**
 * @brief bipolar_modBul() için CMock callback'i
 * @param func CUT veya COAG (kullanılmıyor)
 * @param modeId Mod değeri (kullanılmıyor)
 * @param numCalls CMock çağrı sayacı (kullanılmıyor)
 * @retval Testin ayarladığı mod bilgisi, yoksa NULL
 */
static const Bipolar_ModeInfo_t *cbBipolarModBul(Bipolar_Function_e func, uint32_t modeId, int numCalls) {

    (void)func;
    (void)modeId;
    (void)numCalls;

    return pModeInfo;
}

/**
 * @brief Bipolar kanallarına REF203 mod maskelerini yazar
 * @retval None
 * @note Gerçekte genx_kanalUygula() yazar
 */
static void applyModelMasks(void) {

    gBipolar1Cut.runtime.op.mode_mask = REF203_BIP_CUT;
    gBipolar1Coag.runtime.op.mode_mask = REF203_BIP1_COAG;
    gBipolar2Cut.runtime.op.mode_mask = REF203_BIP_CUT;
    gBipolar2Coag.runtime.op.mode_mask = REF203_BIP2_COAG;
}

/* =========================================================================
 * setUp / tearDown
 * ========================================================================= */

void setUp(void) {

    virtual_mem_set_all();

    // Tüm giriş pinleri serbest
    GPIOC->IDR = 0xFFFFU;
    GPIOD->IDR = 0xFFFFU;
    GPIOE->IDR = 0xFFFFU;

    HAL_GPIO_ReadPin_StubWithCallback(cbHalGpioReadPin);
    genx_sayacBittiMi_StubWithCallback(cbGenxSayacBittiMi);
    genx_baskaAktifVarMi_StubWithCallback(cbGenxBaskaAktifVarMi);
    bipolar_modBul_StubWithCallback(cbBipolarModBul);

    // input.c durumu
    (void)memset(&gMono1Cut, 0x00U, sizeof(gMono1Cut));
    (void)memset(&gMono1Coag, 0x00U, sizeof(gMono1Coag));
    (void)memset(&gMono2Cut, 0x00U, sizeof(gMono2Cut));
    (void)memset(&gMono2Coag, 0x00U, sizeof(gMono2Coag));
    (void)memset(&gBipolar1Cut, 0x00U, sizeof(gBipolar1Cut));
    (void)memset(&gBipolar1Coag, 0x00U, sizeof(gBipolar1Coag));
    gBipolar1Coag.pCfg = &gTestCoagCfg;
    (void)memset(&gBipolar2Cut, 0x00U, sizeof(gBipolar2Cut));
    (void)memset(&gBipolar2Coag, 0x00U, sizeof(gBipolar2Coag));
    gBipolar2Coag.pCfg = &gTestCoagCfg;
    applyModelMasks();

    gBipolarHandSahibi = NULL;

    gAcikSayfa = UI_PAGE_MAIN;
    gAlarmPlate = ALARM_PLATE_OFF;
    gPedalError3 = 0U;
    gSeciliPedal = PEDAL_NONE;
    gBipolarHand = 0U;
    gAutoStopTekPedal = 0U;
    gAutoStopCiftPedal = 0U;
    gAutoStop2 = 0U;
    gLigasurePedal = 0U;
    gLigasureWattYaz = 0U;

    gPedalError2Burst = 0U;
    gHandBirakma = 0U;
    gHandBasma = 0U;
    gTekPedalBirakma = 0U;
    gTekPedalBasma = 0U;

    // Sahte ortam durumu
    pModeInfo = &gModeNoAutoStop;
    gDebounceDone = false;
    gOtherActive = false;
}

void tearDown(void) {

    gDebounceDone = false;
    gOtherActive = false;
}

/* =========================================================================
 * input_yonet() testleri
 * ========================================================================= */

/**
 * @brief Ana sayfada değilken hiçbir giriş taranmamalı ve Error-3 üretilmemeli
 */
void test_input_yonet_notMainPage_skipsScanning(void) {
// -- Test için hazırlık adımları ------------------------------
    gAcikSayfa = UI_PAGE_PLATE;
    gDebounceDone = true;
    pressPin(CIFT_PEDAL_CUT_GPIO_Port, CIFT_PEDAL_CUT_Pin);
// -------------------------------------------------------------

    input_yonet();

    TEST_ASSERT_EQUAL(0U, gPedalError3);
}

/**
 * @brief Ana sayfada dört monopolar kanal sırayla taranmalı
 */
void test_input_yonet_mainPage_scansMonopolarChannelsInOrder(void) {
// -- Test için hazırlık adımları ------------------------------
    // Sıfırlanmış yapılar birbirinden ayırt edilemediği için farklı değerler verilir
    gMono1Cut.runtime.user_watt = 1U;
    gMono1Coag.runtime.user_watt = 2U;
    gMono2Cut.runtime.user_watt = 3U;
    gMono2Coag.runtime.user_watt = 4U;
// -------------------------------------------------------------

    runInputYonet();    // sıra ve çağrı sayısı CMock tarafından doğrulanır
}

/**
 * @brief Pedal seçili değilken CUT pedalına basılıp debounce dolunca Error-3 setlenmeli
 */
void test_input_yonet_cutPedalPressedNoSelection_raisesError3(void) {

    runWithPedalPressed(CIFT_PEDAL_CUT_GPIO_Port, CIFT_PEDAL_CUT_Pin);

    TEST_ASSERT_EQUAL(1U, gPedalError3);
}

/**
 * @brief Pedal seçili değilken COAG pedalına basılıp debounce dolunca Error-3 setlenmeli
 */
void test_input_yonet_coagPedalPressedNoSelection_raisesError3(void) {
// -- Test için hazırlık adımları ------------------------------
    pressPin(CIFT_PEDAL_COAG_GPIO_Port, CIFT_PEDAL_COAG_Pin);
    gDebounceDone = true;
// -------------------------------------------------------------

    runInputYonet();

    TEST_ASSERT_EQUAL(1U, gPedalError3);
}

/**
 * @brief Debounce süresi dolmadıysa Error-3 setlenmemeli
 */
void test_input_yonet_pedalPressedDebounceNotElapsed_noError3(void) {

    pressPin(CIFT_PEDAL_CUT_GPIO_Port, CIFT_PEDAL_CUT_Pin);

    runInputYonet();

    TEST_ASSERT_EQUAL(0U, gPedalError3);
}

/**
 * @brief Pedala basılmadıysa Error-3 setlenmemeli
 */
void test_input_yonet_nothingPressed_noError3(void) {

    gDebounceDone = true;

    runInputYonet();

    TEST_ASSERT_EQUAL(0U, gPedalError3);
}

/**
 * @brief Error-3 zaten setliyse tekrar tetiklenmemeli ve değer korunmalı
 */
void test_input_yonet_error3AlreadySet_isKept(void) {

    gPedalError3 = 1U;

    runWithPedalPressed(CIFT_PEDAL_CUT_GPIO_Port, CIFT_PEDAL_CUT_Pin);

    TEST_ASSERT_EQUAL(1U, gPedalError3);
}

/**
 * @brief Mono1 CUT çalışıyorsa Error-3 setlenmemeli
 */
void test_input_yonet_mono1CutRunning_noError3(void) {

    gMono1Cut.runtime.op.start = 1U;

    runWithPedalPressed(CIFT_PEDAL_CUT_GPIO_Port, CIFT_PEDAL_CUT_Pin);

    TEST_ASSERT_EQUAL(0U, gPedalError3);
}

/**
 * @brief Mono1 COAG çalışıyorsa Error-3 setlenmemeli
 */
void test_input_yonet_mono1CoagRunning_noError3(void) {

    gMono1Coag.runtime.op.start = 1U;

    runWithPedalPressed(CIFT_PEDAL_COAG_GPIO_Port, CIFT_PEDAL_COAG_Pin);

    TEST_ASSERT_EQUAL(0U, gPedalError3);
}

/**
 * @brief Mono2 CUT çalışıyorsa Error-3 setlenmemeli
 */
void test_input_yonet_mono2CutRunning_noError3(void) {

    gMono2Cut.runtime.op.start = 1U;

    runWithPedalPressed(CIFT_PEDAL_CUT_GPIO_Port, CIFT_PEDAL_CUT_Pin);

    TEST_ASSERT_EQUAL(0U, gPedalError3);
}

/**
 * @brief Mono2 COAG çalışıyorsa Error-3 setlenmemeli
 */
void test_input_yonet_mono2CoagRunning_noError3(void) {

    gMono2Coag.runtime.op.start = 1U;

    runWithPedalPressed(CIFT_PEDAL_COAG_GPIO_Port, CIFT_PEDAL_COAG_Pin);

    TEST_ASSERT_EQUAL(0U, gPedalError3);
}

/**
 * @brief Bipolar1 CUT çalışıyorsa Error-3 setlenmemeli
 */
void test_input_yonet_bipolar1CutRunning_noError3(void) {

    gBipolar1Cut.runtime.op.start = 1U;

    runWithPedalPressed(CIFT_PEDAL_CUT_GPIO_Port, CIFT_PEDAL_CUT_Pin);

    TEST_ASSERT_EQUAL(0U, gPedalError3);
}

/**
 * @brief Bipolar1 COAG çalışıyorsa Error-3 setlenmemeli
 */
void test_input_yonet_bipolar1CoagRunning_noError3(void) {

    gBipolar1Coag.runtime.op.start = 1U;

    runWithPedalPressed(CIFT_PEDAL_COAG_GPIO_Port, CIFT_PEDAL_COAG_Pin);

    TEST_ASSERT_EQUAL(0U, gPedalError3);
}

/**
 * @brief Mono1 pedalı seçiliyse Error-3 setlenmemeli
 */
void test_input_yonet_mono1PedalSelected_noError3(void) {

    gSeciliPedal = PEDAL_MONO1;

    runWithPedalPressed(CIFT_PEDAL_CUT_GPIO_Port, CIFT_PEDAL_CUT_Pin);

    TEST_ASSERT_EQUAL(0U, gPedalError3);
}

/**
 * @brief Mono2 pedalı seçiliyse Error-3 setlenmemeli
 */
void test_input_yonet_mono2PedalSelected_noError3(void) {

    gSeciliPedal = PEDAL_MONO2;

    runWithPedalPressed(CIFT_PEDAL_CUT_GPIO_Port, CIFT_PEDAL_CUT_Pin);

    TEST_ASSERT_EQUAL(0U, gPedalError3);
}

/**
 * @brief Bipolar1 çift pedal seçiliyse Error-3 setlenmemeli
 */
void test_input_yonet_bipolar1PedalSelected_noError3(void) {

    gSeciliPedal = PEDAL_BIPOLAR1;

    runWithPedalPressed(CIFT_PEDAL_CUT_GPIO_Port, CIFT_PEDAL_CUT_Pin);

    TEST_ASSERT_EQUAL(0U, gPedalError3);
}

/**
 * @brief Bipolar2 çift pedal seçiliyse Error-3 setlenmemeli
 */
void test_input_yonet_bipolar2PedalSelected_noError3(void) {

    gSeciliPedal = PEDAL_BIPOLAR2;

    runWithPedalPressed(CIFT_PEDAL_CUT_GPIO_Port, CIFT_PEDAL_CUT_Pin);

    TEST_ASSERT_EQUAL(0U, gPedalError3);
}

/**
 * @brief Plate alarmı aktifken Error-3 setlenmemeli
 */
void test_input_yonet_plateAlarmActive_noError3(void) {

    gAlarmPlate = ALARM_PLATE_ENABLE;

    runWithPedalPressed(CIFT_PEDAL_CUT_GPIO_Port, CIFT_PEDAL_CUT_Pin);

    TEST_ASSERT_EQUAL(0U, gPedalError3);
}

/* =========================================================================
 * input_bipolarTara() testleri
 * ========================================================================= */

/**
 * @brief Seçili CUT pedalına basılıp debounce dolunca start setlenmeli
 */
void test_input_bipolar1Cut_pedalPressed_startsAfterDebounce(void) {
// -- Test için hazırlık adımları ------------------------------
    gSeciliPedal = PEDAL_BIPOLAR1;
    gBipolar1Cut.runtime.birakma = 7U;
    pressPin(CIFT_PEDAL_CUT_GPIO_Port, CIFT_PEDAL_CUT_Pin);
    gDebounceDone = true;
// -------------------------------------------------------------

    input_bipolarTara();

    TEST_ASSERT_EQUAL(1U, gBipolar1Cut.runtime.op.start);
    TEST_ASSERT_EQUAL_UINT32(0U, gBipolar1Cut.runtime.birakma);
}

/**
 * @brief Debounce süresi dolmadıysa start setlenmemeli
 */
void test_input_bipolar1Cut_pedalPressedDebounceNotElapsed_doesNotStart(void) {
// -- Test için hazırlık adımları ------------------------------
    gSeciliPedal = PEDAL_BIPOLAR1;
    pressPin(CIFT_PEDAL_CUT_GPIO_Port, CIFT_PEDAL_CUT_Pin);
// -------------------------------------------------------------

    input_bipolarTara();

    TEST_ASSERT_EQUAL(0U, gBipolar1Cut.runtime.op.start);
}

/**
 * @brief Çift pedal seçili değilse CUT pedalı yok sayılmalı
 */
void test_input_bipolar1Cut_pedalNotSelected_isIgnored(void) {
// -- Test için hazırlık adımları ------------------------------
    pressPin(CIFT_PEDAL_CUT_GPIO_Port, CIFT_PEDAL_CUT_Pin);
    gDebounceDone = true;
// -------------------------------------------------------------

    input_bipolarTara();

    TEST_ASSERT_EQUAL(0U, gBipolar1Cut.runtime.op.start);
}

/**
 * @brief Başka bir kanal aktifse start setlenmemeli
 */
void test_input_bipolar1Cut_otherChannelActive_blocksStart(void) {
// -- Test için hazırlık adımları ------------------------------
    gSeciliPedal = PEDAL_BIPOLAR1;
    gOtherActive = true;
    pressPin(CIFT_PEDAL_CUT_GPIO_Port, CIFT_PEDAL_CUT_Pin);
    gDebounceDone = true;
// -------------------------------------------------------------

    input_bipolarTara();

    TEST_ASSERT_EQUAL(0U, gBipolar1Cut.runtime.op.start);
}

/**
 * @brief Başlamış kanalda pedal bırakılıp debounce dolunca start temizlenmeli
 */
void test_input_bipolar1Cut_releaseAfterStart_clearsStartAfterDebounce(void) {
// -- Test için hazırlık adımları ------------------------------
    gSeciliPedal = PEDAL_BIPOLAR1;
    gBipolar1Cut.runtime.op.start = 1U;
    gBipolar1Cut.runtime.basma = 42U;
    gDebounceDone = true;
// -------------------------------------------------------------

    input_bipolarTara();

    TEST_ASSERT_EQUAL(0U, gBipolar1Cut.runtime.op.start);
    TEST_ASSERT_EQUAL_UINT32(0U, gBipolar1Cut.runtime.basma);
}

/**
 * @brief Bırakma debounce süresi dolmadıysa start korunmalı
 */
void test_input_bipolar1Cut_releaseDebounceNotElapsed_keepsStart(void) {
// -- Test için hazırlık adımları ------------------------------
    gSeciliPedal = PEDAL_BIPOLAR1;
    gBipolar1Cut.runtime.op.start = 1U;
// -------------------------------------------------------------

    input_bipolarTara();

    TEST_ASSERT_EQUAL(1U, gBipolar1Cut.runtime.op.start);
}

/**
 * @brief Seçili COAG pedalına basılınca start ve çift pedal bayrağı setlenmeli, autostopsuz modda gLigasurePedal setlenmemeli
 */
void test_input_bipolar1Coag_pedalPressed_startsAndSetsPedalFlag(void) {
// -- Test için hazırlık adımları ------------------------------
    gSeciliPedal = PEDAL_BIPOLAR1;
    gBipolar1Coag.runtime.birakma = 24U;
    pressPin(CIFT_PEDAL_COAG_GPIO_Port, CIFT_PEDAL_COAG_Pin);
    gDebounceDone = true;
// -------------------------------------------------------------

    input_bipolarTara();

    TEST_ASSERT_EQUAL(1U, gBipolar1Coag.runtime.op.start);
    TEST_ASSERT_EQUAL(1U, gAutoStopCiftPedal);
    TEST_ASSERT_EQUAL(0U, gLigasurePedal);
    TEST_ASSERT_EQUAL_UINT32(0U, gBipolar1Coag.runtime.birakma);
}

/**
 * @brief Autostoplu modda COAG pedalına basılınca gLigasurePedal bayrağı da setlenmeli
 */
void test_input_bipolar1Coag_pedalPressedAutoStopMode_setsLigasurePedal(void) {
// -- Test için hazırlık adımları ------------------------------
    pModeInfo = &gModeAutoStop;
    gSeciliPedal = PEDAL_BIPOLAR1;
    pressPin(CIFT_PEDAL_COAG_GPIO_Port, CIFT_PEDAL_COAG_Pin);
    gDebounceDone = true;
// -------------------------------------------------------------

    input_bipolarTara();

    TEST_ASSERT_EQUAL(1U, gBipolar1Coag.runtime.op.start);
    TEST_ASSERT_EQUAL(1U, gLigasurePedal);
}

/**
 * @brief Mod bilgisi bulunamazsa start setlenmeli ama gLigasurePedal bayrağı setlenmemeli
 */
void test_input_bipolar1Coag_pedalPressedUnknownMode_startsWithoutLigasurePedal(void) {
// -- Test için hazırlık adımları ------------------------------
    pModeInfo = NULL;
    gSeciliPedal = PEDAL_BIPOLAR1;
    pressPin(CIFT_PEDAL_COAG_GPIO_Port, CIFT_PEDAL_COAG_Pin);
    gDebounceDone = true;
// -------------------------------------------------------------

    input_bipolarTara();

    TEST_ASSERT_EQUAL(1U, gBipolar1Coag.runtime.op.start);
    TEST_ASSERT_EQUAL(0U, gLigasurePedal);
}

/**
 * @brief Çift pedal seçili değilse COAG pedalı yok sayılmalı
 */
void test_input_bipolar1Coag_pedalNotSelected_isIgnored(void) {
// -- Test için hazırlık adımları ------------------------------
    pressPin(CIFT_PEDAL_COAG_GPIO_Port, CIFT_PEDAL_COAG_Pin);
    gDebounceDone = true;
// -------------------------------------------------------------

    input_bipolarTara();

    TEST_ASSERT_EQUAL(0U, gBipolar1Coag.runtime.op.start);
}

/**
 * @brief Hand modu seçiliyken COAG pedalı start vermemeli
 */
void test_input_bipolar1Coag_handModeSelected_blocksPedalStart(void) {
// -- Test için hazırlık adımları ------------------------------
    gBipolarHand = 1U;
    gSeciliPedal = PEDAL_BIPOLAR1;
    pressPin(CIFT_PEDAL_COAG_GPIO_Port, CIFT_PEDAL_COAG_Pin);
    gDebounceDone = true;
// -------------------------------------------------------------

    input_bipolarTara();

    TEST_ASSERT_EQUAL(0U, gBipolar1Coag.runtime.op.start);
    TEST_ASSERT_EQUAL(0U, gAutoStopCiftPedal);
}

/**
 * @brief COAG pedalı bırakılıp debounce dolunca start ve autostop durumu temizlenmeli
 */
void test_input_bipolar1Coag_releaseAfterStart_clearsStartAndAutoStop(void) {
// -- Test için hazırlık adımları ------------------------------
    pModeInfo = &gModeAutoStop;
    gSeciliPedal = PEDAL_BIPOLAR1;
    gBipolar1Coag.runtime.op.start = 1U;
    gBipolar1Coag.runtime.autostop_etkin = 1U;
    gAutoStopCiftPedal = 1U;
    gLigasurePedal = 1U;
    gLigasureWattYaz = 500U;
    gDebounceDone = true;
// -------------------------------------------------------------

    input_bipolarTara();

    TEST_ASSERT_EQUAL(0U, gBipolar1Coag.runtime.op.start);
    TEST_ASSERT_EQUAL_UINT32(0U, gBipolar1Coag.runtime.basma);
    TEST_ASSERT_EQUAL(0U, gAutoStopCiftPedal);
    TEST_ASSERT_EQUAL(0U, gBipolar1Coag.runtime.autostop_etkin);
    TEST_ASSERT_EQUAL_UINT32(0U, gLigasureWattYaz);
    TEST_ASSERT_EQUAL(0U, gLigasurePedal);
}

/**
 * @brief Autostop start'ı zaten düşürmüşse, pedal bırakılınca çift pedal bayrağı ve gLigasurePedal temizlenmeli
 */
void test_input_bipolar1Coag_releaseAfterAutoStop_clearsPedalFlags(void) {
// -- Test için hazırlık adımları ------------------------------
    pModeInfo = &gModeAutoStop;
    gSeciliPedal = PEDAL_BIPOLAR1;
    gAutoStopCiftPedal = 1U;
    gLigasurePedal = 1U;
    gDebounceDone = true;
// -------------------------------------------------------------

    input_bipolarTara();

    TEST_ASSERT_EQUAL(0U, gBipolar1Coag.runtime.op.start);
    TEST_ASSERT_EQUAL(0U, gAutoStopCiftPedal);
    TEST_ASSERT_EQUAL(0U, gLigasurePedal);
}

/**
 * @brief Autostopsuz modda bırakma gLigasurePedal bayrağına dokunmamalı
 */
void test_input_bipolar1Coag_releaseNoStopMode_keepsLigasurePedal(void) {
// -- Test için hazırlık adımları ------------------------------
    pModeInfo = &gModeNoAutoStop;
    gSeciliPedal = PEDAL_BIPOLAR1;
    gBipolar1Coag.runtime.op.start = 1U;
    gAutoStopCiftPedal = 1U;
    gLigasurePedal = 1U;
    gDebounceDone = true;
// -------------------------------------------------------------

    input_bipolarTara();

    TEST_ASSERT_EQUAL(0U, gBipolar1Coag.runtime.op.start);
    TEST_ASSERT_EQUAL(0U, gAutoStopCiftPedal);
    TEST_ASSERT_EQUAL(1U, gLigasurePedal);
}

/**
 * @brief Mod bilgisi bulunamazsa bırakma gLigasurePedal bayrağına dokunmamalı
 */
void test_input_bipolar1Coag_releaseUnknownMode_keepsLigasurePedal(void) {
// -- Test için hazırlık adımları ------------------------------
    pModeInfo = NULL;
    gSeciliPedal = PEDAL_BIPOLAR1;
    gBipolar1Coag.runtime.op.start = 1U;
    gAutoStopCiftPedal = 1U;
    gLigasurePedal = 1U;
    gDebounceDone = true;
// -------------------------------------------------------------

    input_bipolarTara();

    TEST_ASSERT_EQUAL(0U, gBipolar1Coag.runtime.op.start);
    TEST_ASSERT_EQUAL(1U, gLigasurePedal);
}

/**
 * @brief Bırakma debounce süresi dolmadıysa COAG durumu korunmalı
 */
void test_input_bipolar1Coag_releaseDebounceNotElapsed_keepsState(void) {
// -- Test için hazırlık adımları ------------------------------
    pModeInfo = &gModeAutoStop;
    gSeciliPedal = PEDAL_BIPOLAR1;
    gBipolar1Coag.runtime.op.start = 1U;
    gAutoStopCiftPedal = 1U;
    gLigasurePedal = 1U;
// -------------------------------------------------------------

    input_bipolarTara();

    TEST_ASSERT_EQUAL(1U, gBipolar1Coag.runtime.op.start);
    TEST_ASSERT_EQUAL(1U, gAutoStopCiftPedal);
    TEST_ASSERT_EQUAL(1U, gLigasurePedal);
}

/**
 * @brief Bipolar1 pedalı seçili değil, Bipolar2 seçiliyse Bipolar1 COAG bırakma koşulu sağlanmamalı
 */
void test_input_bipolar1Coag_onlyBipolar2PedalSelected_keepsStart(void) {
// -- Test için hazırlık adımları ------------------------------
    gSeciliPedal = PEDAL_BIPOLAR2;
    gBipolar1Coag.runtime.op.start = 1U;
    gDebounceDone = true;
// -------------------------------------------------------------

    input_bipolarTara();

    TEST_ASSERT_EQUAL(1U, gBipolar1Coag.runtime.op.start);
}

/**
 * @brief Tek pedala basılıp debounce dolunca Bipolar1 COAG Start almalı
 */
void test_input_tekPedal_pressed_startsBipolar1Coag(void) {
// -- Test için hazırlık adımları ------------------------------
    gTekPedalBirakma = 5U;
    pressPin(GPIOC, GPIO_PIN_1);
    gDebounceDone = true;
// -------------------------------------------------------------

    input_bipolarTara();

    TEST_ASSERT_EQUAL(1U, gBipolar1Coag.runtime.op.start);
    TEST_ASSERT_EQUAL(1U, gAutoStopTekPedal);
    TEST_ASSERT_EQUAL_UINT32(0U, gTekPedalBirakma);
}

/**
 * @brief Başka bir kanal aktifken tek pedal basılı olsa bile start verilmemeli
 */
void test_input_tekPedal_pressedOtherChannelActive_blocksStart(void) {
// -- Test için hazırlık adımları ------------------------------
    gOtherActive = true;
    pressPin(BIPOLAR_TEK_PEDAL_GPIO_Port, BIPOLAR_TEK_PEDAL_Pin);
    gDebounceDone = true;
// -------------------------------------------------------------

    input_bipolarTara();

    TEST_ASSERT_EQUAL(0U, gBipolar1Coag.runtime.op.start);
    TEST_ASSERT_EQUAL(0U, gAutoStopTekPedal);
}

/**
 * @brief Tek pedal bırakılıp debounce dolunca start ve autostop durumu temizlenmeli
 */
void test_input_tekPedal_release_stopsBipolar1Coag(void) {
// -- Test için hazırlık adımları ------------------------------
    gBipolar1Coag.runtime.op.start = 1U;
    gAutoStopTekPedal = 1U;
    gTekPedalBasma = 3U;
    gLigasureWattYaz = 500U;
    gDebounceDone = true;
// -------------------------------------------------------------

    input_bipolarTara();

    TEST_ASSERT_EQUAL(0U, gBipolar1Coag.runtime.op.start);
    TEST_ASSERT_EQUAL(0U, gAutoStopTekPedal);
    TEST_ASSERT_EQUAL_UINT32(0U, gTekPedalBasma);
    TEST_ASSERT_EQUAL_UINT32(0U, gLigasureWattYaz);
}

/**
 * @brief Hand modu seçiliyken tek pedal bırakma koşulu sağlanmamalı, start korunmalı
 */
void test_input_tekPedal_release_handModeSelected_keepsStart(void) {
// -- Test için hazırlık adımları ------------------------------
    gBipolarHand = 1U;
    gBipolar1Coag.runtime.op.start = 1U;
    gAutoStopTekPedal = 1U;
    gDebounceDone = true;
// -------------------------------------------------------------

    input_bipolarTara();

    TEST_ASSERT_EQUAL(1U, gBipolar1Coag.runtime.op.start);
    TEST_ASSERT_EQUAL(1U, gAutoStopTekPedal);
}

/**
 * @brief Hand tetiğine basılınca hand sahibi kanal start almalı, autostoplu modda gLigasurePedal setlenmeli
 */
void test_input_hand_pressed_startsOwner(void) {
// -- Test için hazırlık adımları ------------------------------
    pModeInfo = &gModeAutoStop;
    gBipolarHand = 1U;
    gBipolarHandSahibi = &gBipolar1Coag;
    gHandBirakma = 4U;
    pressPin(BIPOLAR_TEK_PEDAL_GPIO_Port, BIPOLAR_TEK_PEDAL_Pin);
    gDebounceDone = true;
// -------------------------------------------------------------

    input_bipolarTara();

    TEST_ASSERT_EQUAL(1U, gBipolar1Coag.runtime.op.start);
    TEST_ASSERT_EQUAL(1U, gLigasurePedal);
    TEST_ASSERT_EQUAL_UINT32(0U, gHandBirakma);
}

/**
 * @brief Autostopsuz modda hand tetiği start vermeli ama gLigasurePedalnı setlememeli
 */
void test_input_hand_pressedNoStopMode_startsWithoutLigasurePedal(void) {
// -- Test için hazırlık adımları ------------------------------
    gBipolarHand = 1U;
    gBipolarHandSahibi = &gBipolar1Coag;
    pressPin(BIPOLAR_TEK_PEDAL_GPIO_Port, BIPOLAR_TEK_PEDAL_Pin);
    gDebounceDone = true;
// -------------------------------------------------------------

    input_bipolarTara();

    TEST_ASSERT_EQUAL(1U, gBipolar1Coag.runtime.op.start);
    TEST_ASSERT_EQUAL(0U, gLigasurePedal);
}

/**
 * @brief Mod bilgisi bulunamazsa hand tetiği start vermeli ama gLigasurePedalnı setlememeli
 */
void test_input_hand_pressedUnknownMode_startsWithoutLigasurePedal(void) {
// -- Test için hazırlık adımları ------------------------------
    pModeInfo = NULL;
    gBipolarHand = 1U;
    gBipolarHandSahibi = &gBipolar1Coag;
    pressPin(BIPOLAR_TEK_PEDAL_GPIO_Port, BIPOLAR_TEK_PEDAL_Pin);
    gDebounceDone = true;
// -------------------------------------------------------------

    input_bipolarTara();

    TEST_ASSERT_EQUAL(1U, gBipolar1Coag.runtime.op.start);
    TEST_ASSERT_EQUAL(0U, gLigasurePedal);
}

/**
 * @brief Hand sahibi yoksa tetik hiçbir kanala start vermemeli (tek pedal da devreye girmemeli)
 */
void test_input_hand_pressedNoOwner_doesNotStartAnything(void) {
// -- Test için hazırlık adımları ------------------------------
    gBipolarHand = 1U;
    pressPin(BIPOLAR_TEK_PEDAL_GPIO_Port, BIPOLAR_TEK_PEDAL_Pin);
    gDebounceDone = true;
// -------------------------------------------------------------

    input_bipolarTara();

    TEST_ASSERT_EQUAL(0U, gBipolar1Coag.runtime.op.start);
    TEST_ASSERT_EQUAL(0U, gAutoStopTekPedal);
    TEST_ASSERT_EQUAL(0U, gLigasurePedal);
}

/**
 * @brief Hand röle pini düşükken tetik yok sayılmalı
 */
void test_input_hand_pressedRelayPinLow_isIgnored(void) {
// -- Test için hazırlık adımları ------------------------------
    gBipolarHand = 1U;
    gBipolarHandSahibi = &gBipolar1Coag;
    pressPin(BIPOLAR_TEK_PEDAL_GPIO_Port, BIPOLAR_TEK_PEDAL_Pin);
    pressPin(HAND_RELAY_GPIO_Port, HAND_RELAY_Pin);
    gDebounceDone = true;
// -------------------------------------------------------------

    input_bipolarTara();

    TEST_ASSERT_EQUAL(0U, gBipolar1Coag.runtime.op.start);
}

/**
 * @brief Çift pedal seçiliyken, autostop sonrası veya başka kanal aktifken hand tetiği start vermemeli
 */
void test_input_hand_pressed_blockedByPedalAutoStopOrOtherChannel(void) {
// -- Test için hazırlık adımları ------------------------------
    gBipolarHand = 1U;
    gBipolarHandSahibi = &gBipolar1Coag;
    pressPin(BIPOLAR_TEK_PEDAL_GPIO_Port, BIPOLAR_TEK_PEDAL_Pin);
    gDebounceDone = true;
    gSeciliPedal = PEDAL_BIPOLAR2;
// -------------------------------------------------------------

    input_bipolarTara();
    TEST_ASSERT_EQUAL(0U, gBipolar1Coag.runtime.op.start);

    gSeciliPedal = PEDAL_NONE;
    gAutoStop2 = 1U;
    input_bipolarTara();
    TEST_ASSERT_EQUAL(0U, gBipolar1Coag.runtime.op.start);

    gAutoStop2 = 0U;
    gSeciliPedal = PEDAL_BIPOLAR2;
    input_bipolarTara();
    TEST_ASSERT_EQUAL(0U, gBipolar1Coag.runtime.op.start);

    gSeciliPedal = PEDAL_NONE;
    gOtherActive = true;
    input_bipolarTara();
    TEST_ASSERT_EQUAL(0U, gBipolar1Coag.runtime.op.start);
}

/**
 * @brief Hand tetiği bırakılınca sahip kanal durdurulmalı, autostop durumu temizlenmeli
 */
void test_input_hand_release_stopsOwnerAndClearsAutoStop(void) {
// -- Test için hazırlık adımları ------------------------------
    pModeInfo = &gModeAutoStop;
    gBipolarHand = 1U;
    gBipolarHandSahibi = &gBipolar1Coag;
    gBipolar1Coag.runtime.op.start = 1U;
    gLigasurePedal = 1U;
    gLigasureWattYaz = 500U;
    gHandBasma = 6U;
    gDebounceDone = true;
// -------------------------------------------------------------

    input_bipolarTara();

    TEST_ASSERT_EQUAL(0U, gBipolar1Coag.runtime.op.start);
    TEST_ASSERT_EQUAL(0U, gAutoStop2);
    TEST_ASSERT_EQUAL(0U, gLigasurePedal);
    TEST_ASSERT_EQUAL_UINT32(0U, gLigasureWattYaz);
    TEST_ASSERT_EQUAL_UINT32(0U, gHandBasma);
}

/**
 * @brief Autostop start'ı düşürmüşse, tetik bırakılınca gAutoStop2 ve gLigasurePedal temizlenmeli
 */
void test_input_hand_releaseAfterAutoStop_clearsAutoStop2(void) {
// -- Test için hazırlık adımları ------------------------------
    pModeInfo = &gModeAutoStop;
    gBipolarHand = 1U;
    gBipolarHandSahibi = &gBipolar1Coag;
    gAutoStop2 = 1U;
    gLigasurePedal = 1U;
    gDebounceDone = true;
// -------------------------------------------------------------

    input_bipolarTara();

    TEST_ASSERT_EQUAL(0U, gBipolar1Coag.runtime.op.start);
    TEST_ASSERT_EQUAL(0U, gAutoStop2);
    TEST_ASSERT_EQUAL(0U, gLigasurePedal);
}

/**
 * @brief Autostopsuz modda tetik bırakılınca start temizlenmeli, gAutoStop2 ve gLigasurePedal'ına dokunulmamalı
 */
void test_input_hand_releaseNoStopMode_keepsAutoStopFlags(void) {
// -- Test için hazırlık adımları ------------------------------
    gBipolarHand = 1U;
    gBipolarHandSahibi = &gBipolar1Coag;
    gBipolar1Coag.runtime.op.start = 1U;
    gLigasurePedal = 1U;
    gDebounceDone = true;
// -------------------------------------------------------------

    input_bipolarTara();

    TEST_ASSERT_EQUAL(0U, gBipolar1Coag.runtime.op.start);
    TEST_ASSERT_EQUAL(1U, gLigasurePedal);
}

/**
 * @brief Mod bilgisi bulunamazsa tetik bırakılınca Start temizlenmeli, gLigasurePedalına dokunulmamalı
 */
void test_input_hand_releaseUnknownMode_keepsAutoStopFlags(void) {
// -- Test için hazırlık adımları ------------------------------
    pModeInfo = NULL;
    gBipolarHand = 1U;
    gBipolarHandSahibi = &gBipolar1Coag;
    gBipolar1Coag.runtime.op.start = 1U;
    gLigasurePedal = 1U;
    gDebounceDone = true;
// -------------------------------------------------------------

    input_bipolarTara();

    TEST_ASSERT_EQUAL(0U, gBipolar1Coag.runtime.op.start);
    TEST_ASSERT_EQUAL(1U, gLigasurePedal);
}

/**
 * @brief Hand sahibi yokken tetik bırakılınca yalnızca sayaç ve ligasure watt değeri temizlenmeli
 */
void test_input_hand_releaseNoOwner_clearsOnlyCounters(void) {
// -- Test için hazırlık adımları ------------------------------
    gBipolarHand = 1U;
    gBipolar1Coag.runtime.op.start = 1U;
    gLigasureWattYaz = 500U;
    gHandBasma = 6U;
    gDebounceDone = true;
// -------------------------------------------------------------

    input_bipolarTara();

    TEST_ASSERT_EQUAL(1U, gBipolar1Coag.runtime.op.start);
    TEST_ASSERT_EQUAL_UINT32(0U, gLigasureWattYaz);
    TEST_ASSERT_EQUAL_UINT32(0U, gHandBasma);
}

/**
 * @brief Hand röle pini düşükken bırakma koşulu sağlanmamalı, start korunmalı
 */
void test_input_hand_releaseRelayPinLow_keepsStart(void) {
// -- Test için hazırlık adımları ------------------------------
    gBipolarHand = 1U;
    gBipolarHandSahibi = &gBipolar1Coag;
    gBipolar1Coag.runtime.op.start = 1U;
    pressPin(HAND_RELAY_GPIO_Port, HAND_RELAY_Pin);
    gDebounceDone = true;
// -------------------------------------------------------------

    input_bipolarTara();

    TEST_ASSERT_EQUAL(1U, gBipolar1Coag.runtime.op.start);
}

/**
 * @brief Maskesi 0 olan Bipolar2 kanallarında pedal yok sayılmalı
 * @retval None
 */
void test_input_bipolar2_maskZero_isIgnored(void) {
// -- Test için hazırlık adımları ------------------------------
    gBipolar2Cut.runtime.op.mode_mask = 0U;
    gBipolar2Coag.runtime.op.mode_mask = 0U;
    gSeciliPedal = PEDAL_BIPOLAR2;
    pressPin(CIFT_PEDAL_CUT_GPIO_Port, CIFT_PEDAL_CUT_Pin);
    pressPin(CIFT_PEDAL_COAG_GPIO_Port, CIFT_PEDAL_COAG_Pin);
    gDebounceDone = true;
// -------------------------------------------------------------

    input_bipolarTara();

    TEST_ASSERT_EQUAL(0U, gBipolar2Cut.runtime.op.start);
    TEST_ASSERT_EQUAL(0U, gBipolar2Coag.runtime.op.start);
}

/**
 * @brief Seçili CUT pedalına basılıp debounce dolunca Bipolar2 CUT Start almalı
 */
void test_input_bipolar2Cut_pedalPressed_startsAfterDebounce(void) {
// -- Test için hazırlık adımları ------------------------------
    gSeciliPedal = PEDAL_BIPOLAR2;
    gBipolar2Cut.runtime.birakma = 5U;
    pressPin(CIFT_PEDAL_CUT_GPIO_Port, CIFT_PEDAL_CUT_Pin);
    gDebounceDone = true;
// -------------------------------------------------------------

    input_bipolarTara();

    TEST_ASSERT_EQUAL(1U, gBipolar2Cut.runtime.op.start);
    TEST_ASSERT_EQUAL_UINT32(0U, gBipolar2Cut.runtime.birakma);
}

/**
 * @brief Bipolar2 çift pedal seçili değilse CUT pedalı yok sayılmalı
 */
void test_input_bipolar2Cut_pedalNotSelected_isIgnored(void) {
// -- Test için hazırlık adımları ------------------------------
    pressPin(CIFT_PEDAL_CUT_GPIO_Port, CIFT_PEDAL_CUT_Pin);
    gDebounceDone = true;
// -------------------------------------------------------------

    input_bipolarTara();

    TEST_ASSERT_EQUAL(0U, gBipolar2Cut.runtime.op.start);
}

/**
 * @brief Başka bir kanal aktifse Bipolar2 CUT Start almamalı
 */
void test_input_bipolar2Cut_otherChannelActive_blocksStart(void) {
// -- Test için hazırlık adımları ------------------------------
    gSeciliPedal = PEDAL_BIPOLAR2;
    gOtherActive = true;
    pressPin(GPIOE, GPIO_PIN_9);
    gDebounceDone = true;
// -------------------------------------------------------------

    input_bipolarTara();

    TEST_ASSERT_EQUAL(0U, gBipolar2Cut.runtime.op.start);
}

/**
 * @brief Pedal bırakılıp debounce dolunca Bipolar2 CUT Start temizlenmeli
 */
void test_input_bipolar2Cut_releaseAfterStart_clearsStartAfterDebounce(void) {
// -- Test için hazırlık adımları ------------------------------
    gSeciliPedal = PEDAL_BIPOLAR2;
    gBipolar2Cut.runtime.op.start = 1U;
    gBipolar2Cut.runtime.basma = 42U;
    gDebounceDone = true;
// -------------------------------------------------------------

    input_bipolarTara();

    TEST_ASSERT_EQUAL(0U, gBipolar2Cut.runtime.op.start);
    TEST_ASSERT_EQUAL_UINT32(0U, gBipolar2Cut.runtime.basma);
}

/**
 * @brief Bırakma debounce süresi dolmadıysa Bipolar2 CUT start korunmalı
 */
void test_input_bipolar2Cut_releaseDebounceNotElapsed_keepsStart(void) {
// -- Test için hazırlık adımları ------------------------------
    gSeciliPedal = PEDAL_BIPOLAR2;
    gBipolar2Cut.runtime.op.start = 1U;
// -------------------------------------------------------------

    input_bipolarTara();

    TEST_ASSERT_EQUAL(1U, gBipolar2Cut.runtime.op.start);
}

/**
 * @brief Bipolar2 CUT çalışıyorsa hand tetiği start vermemeli
 */
void test_input_hand_pressed_blockedByBipolar2Cut(void) {
// -- Test için hazırlık adımları ------------------------------
    gBipolarHand = 1U;
    gBipolarHandSahibi = &gBipolar1Coag;
    gBipolar2Cut.runtime.op.start = 1U;
    pressPin(BIPOLAR_TEK_PEDAL_GPIO_Port, BIPOLAR_TEK_PEDAL_Pin);
    gDebounceDone = true;
// -------------------------------------------------------------

    input_bipolarTara();

    TEST_ASSERT_EQUAL(0U, gBipolar1Coag.runtime.op.start);
}

/**
 * @brief Seçili COAG pedalına basılınca start ve çift pedal bayrağı setlenmeli, autostoplu modda gLigasurePedalı da setlenmeli
 */
void test_input_bipolar2Coag_pedalPressed_startsAndSetsLigasurePedal(void) {
// -- Test için hazırlık adımları ------------------------------
    pModeInfo = &gModeAutoStop;
    gSeciliPedal = PEDAL_BIPOLAR2;
    gBipolar2Coag.runtime.birakma = 7U;
    pressPin(CIFT_PEDAL_COAG_GPIO_Port, CIFT_PEDAL_COAG_Pin);
    gDebounceDone = true;
// -------------------------------------------------------------

    input_bipolarTara();

    TEST_ASSERT_EQUAL(1U, gBipolar2Coag.runtime.op.start);
    TEST_ASSERT_EQUAL(1U, gAutoStopCiftPedal);
    TEST_ASSERT_EQUAL(1U, gLigasurePedal);
    TEST_ASSERT_EQUAL_UINT32(0U, gBipolar2Coag.runtime.birakma);

}

/**
 * @brief Autostopsuz modda COAG pedalı start vermeli ama gLigasurePedal'ını setlememeli
 */
void test_input_bipolar2Coag_pedalPressedNoStopMode_startsWithoutLigasurePedal(void) {
// -- Test için hazırlık adımları ------------------------------
    gSeciliPedal = PEDAL_BIPOLAR2;
    pressPin(CIFT_PEDAL_COAG_GPIO_Port, CIFT_PEDAL_COAG_Pin);
    gDebounceDone = true;
// -------------------------------------------------------------

    input_bipolarTara();

    TEST_ASSERT_EQUAL(1U, gBipolar2Coag.runtime.op.start);
    TEST_ASSERT_EQUAL(0U, gLigasurePedal);
}

/**
 * @brief Mod bilgisi bulunamazsa Bipolar2 COAG start almalı ama gLigasurePedal setlenmemeli
 */
void test_input_bipolar2Coag_pedalPressedUnknownMode_startsWithoutLigasurePedal(void) {
// -- Test için hazırlık adımları ------------------------------
    pModeInfo = NULL;
    gSeciliPedal = PEDAL_BIPOLAR2;
    pressPin(CIFT_PEDAL_COAG_GPIO_Port, CIFT_PEDAL_COAG_Pin);
    gDebounceDone = true;
// -------------------------------------------------------------

    input_bipolarTara();

    TEST_ASSERT_EQUAL(1U, gBipolar2Coag.runtime.op.start);
    TEST_ASSERT_EQUAL(1U, gAutoStopCiftPedal);
    TEST_ASSERT_EQUAL(0U, gLigasurePedal);
}

/**
 * @brief Bipolar2 çift pedal seçili değilse COAG pedalı yok sayılmalı
 */
void test_input_bipolar2Coag_pedalNotSelected_isIgnored(void) {
// -- Test için hazırlık adımları ------------------------------
    pressPin(CIFT_PEDAL_COAG_GPIO_Port, CIFT_PEDAL_COAG_Pin);
    gDebounceDone = true;
// -------------------------------------------------------------

    input_bipolarTara();

    TEST_ASSERT_EQUAL(0U, gBipolar2Coag.runtime.op.start);
}

/**
 * @brief Hand modu seçiliyken COAG pedalı Start vermemeli
 */
void test_input_bipolar2Coag_handModeSelected_blocksPedalStart(void) {
// -- Test için hazırlık adımları ------------------------------
    gBipolarHand = 1U;
    gSeciliPedal = PEDAL_BIPOLAR2;
    pressPin(CIFT_PEDAL_COAG_GPIO_Port, CIFT_PEDAL_COAG_Pin);
    gDebounceDone = true;
// -------------------------------------------------------------

    input_bipolarTara();

    TEST_ASSERT_EQUAL(0U, gBipolar2Coag.runtime.op.start);
}

/**
 * @brief COAG pedalı bırakılıp debounce dolunca start ve autostop durumu temizlenmeli
 */
void test_input_bipolar2Coag_releaseAfterStart_clearsStartAndAutoStop(void) {
// -- Test için hazırlık adımları ------------------------------
    pModeInfo = &gModeAutoStop;
    gSeciliPedal = PEDAL_BIPOLAR2;
    gBipolar2Coag.runtime.op.start = 1U;
    gBipolar2Coag.runtime.basma = 13U;
    gBipolar2Coag.runtime.autostop_etkin = 1U;
    gAutoStopCiftPedal = 1U;
    gLigasurePedal = 1U;
    gLigasureWattYaz = 500U;
    gDebounceDone = true;
// -------------------------------------------------------------

    input_bipolarTara();

    TEST_ASSERT_EQUAL(0U, gBipolar2Coag.runtime.op.start);
    TEST_ASSERT_EQUAL_UINT32(0U, gBipolar2Coag.runtime.basma);
    TEST_ASSERT_EQUAL(0U, gAutoStopCiftPedal);
    TEST_ASSERT_EQUAL(0U, gBipolar2Coag.runtime.autostop_etkin);
    TEST_ASSERT_EQUAL_UINT32(0U, gLigasureWattYaz);
    TEST_ASSERT_EQUAL(0U, gLigasurePedal);
}

/**
 * @brief Autostop start'ı zaten düşürmüşse, pedal bırakılınca çift pedal bayrağı ve gLigasurePedal temizlenmeli
 */
void test_input_bipolar2Coag_releaseAfterAutoStop_clearsPedalFlags(void) {
// -- Test için hazırlık adımları ------------------------------
    pModeInfo = &gModeAutoStop;
    gSeciliPedal = PEDAL_BIPOLAR2;
    gAutoStopCiftPedal = 1U;
    gLigasurePedal = 1U;
    gDebounceDone = true;
// -------------------------------------------------------------

    input_bipolarTara();

    TEST_ASSERT_EQUAL(0U, gBipolar2Coag.runtime.op.start);
    TEST_ASSERT_EQUAL(0U, gAutoStopCiftPedal);
    TEST_ASSERT_EQUAL(0U, gLigasurePedal);
}

/**
 * @brief Autostopsuz modda bırakma gLigasurePedal bayrağına dokunmamalı
 */
void test_input_bipolar2Coag_releaseNoStopMode_keepsLigasurePedal(void) {
// -- Test için hazırlık adımları ------------------------------
    gSeciliPedal = PEDAL_BIPOLAR2;
    gBipolar2Coag.runtime.op.start = 1U;
    gAutoStopCiftPedal = 1U;
    gLigasurePedal = 1U;
    gDebounceDone = true;
// -------------------------------------------------------------

    input_bipolarTara();

    TEST_ASSERT_EQUAL(0U, gBipolar2Coag.runtime.op.start);
    TEST_ASSERT_EQUAL(1U, gLigasurePedal);
}

/**
 * @brief Mod bilgisi bulunamazsa bırakma gLigasurePedal bayrağına dokunmamalı
 */
void test_input_bipolar2Coag_releaseUnknownMode_keepsLigasurePedal(void) {
// -- Test için hazırlık adımları ------------------------------
    pModeInfo = NULL;
    gSeciliPedal = PEDAL_BIPOLAR2;
    gBipolar2Coag.runtime.op.start = 1U;
    gAutoStopCiftPedal = 1U;
    gLigasurePedal = 1U;
    gDebounceDone = true;
// -------------------------------------------------------------

    input_bipolarTara();

    TEST_ASSERT_EQUAL(0U, gBipolar2Coag.runtime.op.start);
    TEST_ASSERT_EQUAL(1U, gLigasurePedal);
}

/**
 * @brief Bipolar2 COAG çalışıyorsa hand tetiği start vermemeli
 */
void test_input_hand_pressed_blockedByBipolar2Coag(void) {
// -- Test için hazırlık adımları ------------------------------
    gBipolarHand = 1U;
    gBipolarHandSahibi = &gBipolar1Coag;
    gBipolar2Coag.runtime.op.start = 1U;
    pressPin(BIPOLAR_TEK_PEDAL_GPIO_Port, BIPOLAR_TEK_PEDAL_Pin);
    gDebounceDone = true;
// -------------------------------------------------------------

    input_bipolarTara();

    TEST_ASSERT_EQUAL(0U, gBipolar1Coag.runtime.op.start);
}

/**
 * @brief Hand sahibi Bipolar2 COAG ise tetik bırakılınca o kanal durdurulmalı
 */
void test_input_hand_release_stopsBipolar2CoagOwner(void) {
// -- Test için hazırlık adımları ------------------------------
    pModeInfo = &gModeAutoStop;
    gBipolarHand = 1U;
    gBipolarHandSahibi = &gBipolar2Coag;
    gBipolar2Coag.runtime.op.start = 1U;
    gLigasurePedal = 1U;
    gDebounceDone = true;
// -------------------------------------------------------------

    input_bipolarTara();

    TEST_ASSERT_EQUAL(0U, gBipolar2Coag.runtime.op.start);
    TEST_ASSERT_EQUAL(0U, gLigasurePedal);
}
