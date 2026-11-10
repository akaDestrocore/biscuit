/**
 * @file   test_touch.c
 * @brief  Core/Src/touch.c için host tarafında çalışan birim testleri.
 *
 * @details touch.c doğrudan include edilir (beyaz kutu): statik fonksiyonlar, `gVeriKayit`, `gVolumeData` 
 *          ve `gSaveSteps[]` testler tarafından okunup sıfırlanabilir. 
 *          Nextion'dan gelen frame'ler `nextion_readFrame()` callback'i ile enjekte edilir. 
 *          Bipolar2 testleri yalnızca ilgili maskeler açıkken (GENX_400HF_L) derlenir.
 */

#include "unity.h"

#include <string.h>
#include <stdint.h>
#include <stddef.h>

#include "touch.c"
#include "memory_setup.h"
#include "mock_stm32f4xx_hal_gpio.h"
#include "mock_core.h"
#include "mock_nextion.h"
#include "mock_monopolar.h"
#include "mock_bipolar.h"
#include "channels_cfg.h"

/* =========================================================================
 * touch.c'nin beklediği değişkenler
 * ========================================================================= */
Monopolar_Handle_t gMono1Cut;
Monopolar_Handle_t gMono1Coag;
Monopolar_Handle_t gMono2Cut;
Monopolar_Handle_t gMono2Coag;
Bipolar_Handle_t gBipolar1Cut;
Bipolar_Handle_t gBipolar1Coag;
Bipolar_Handle_t *gBipolarHandSahibi;

UI_Page_e gAcikSayfa;
uint8_t gMonopolarCutSes;
uint32_t gPlate;
Pedal_e gSeciliPedal;
uint32_t gEndoCutKademe;
uint32_t gEndoCoagKademe;
uint32_t gEndoCutSure;
uint32_t gEndoCoagSure;
char gNumBuff[NEXTION_CMD_MAX_LEN + 1U];
uint8_t gAlarmPlate;
uint8_t gPedalError3;
uint8_t gPlateError;
uint8_t gMono1Koruma;
uint8_t gMono2Koruma;
uint8_t gBipolarKoruma;
uint8_t gBiPwrKoruma;
uint8_t gMonoPwrKoruma;
uint8_t gPwrKoruma;
uint32_t gSesVeri;
uint8_t gLigasureStart;
uint8_t gBipolarAutoStop;
uint8_t gAutoStop2;
uint8_t gBipolarHand;

#if (0 != BIPOLAR2_CUT_MASK)
Bipolar_Handle_t gBipolar2Cut;
#endif

#if (0 != BIPOLAR2_COAG_MASK)
Bipolar_Handle_t gBipolar2Coag;
#endif

/* =========================================================================
 * Özel değişkenler
 * ========================================================================= */

// Kanal 2 yolları kanal 1 ile aynı komut metinlerini kullanır, hangi kanalın okunduğu pointer ile ayırt edilir
static const Monopolar_Config_t gTestMonoCutCfg = {
    .function = MONOPOLAR_ISLEV_CUT,
    .varsayilan_mod = MONOPOLAR_CUTMODE_CUT,
    .max_watt = 400U,
    .pWattGetCmd = "S2_m1_cut_watt.USER_VALUE.val",
    .pModeGetCmd = "S3_m1_cut_mod.USER_MODE.val",
    .pMainSetCmd = "S1_anasayfa.n0.val=S2_m1_cut_watt.USER_VALUE.val"
};

static const Monopolar_Config_t gTestMonoCoagCfg = {
    .function = MONOPOLAR_ISLEV_COAG,
    .varsayilan_mod = MONOPOLAR_COAGMODE_CONTACT,
    .max_watt = 120U,
    .pWattGetCmd = "S4_m1_cog_watt.USER_VALUE.val",
    .pModeGetCmd = "S5_m1_cog_mod.USER_MODE.val",
    .pMainSetCmd = "S1_anasayfa.n1.val=S4_m1_cog_watt.USER_VALUE.val"
};

static const Bipolar_Config_t gTestBipolarCutCfg = {
    .function = BIPOLAR_ISLEV_CUT,
    .varsayilan_mod = BIPOLAR_CUTMODE_CUTTING,
    .pWattGetCmd = "S10_b1_cut_wat.USER_VALUE.val",
    .pModeGetCmd = "S12_b1_cut_mod.USER_MODE.val",
    .pMainSetCmd = "S1_anasayfa.n4.val=S10_b1_cut_wat.USER_VALUE.val"
};

static const Bipolar_Config_t gTestBipolarCoagCfg = {
    .function = BIPOLAR_ISLEV_COAG,
    .varsayilan_mod = BIPOLAR_STD_COAGMODE_STANDARD,
    .pWattGetCmd = "S11_b1_cog_wat.USER_VALUE.val",
    .pModeGetCmd = "S13_b1_cog_mod.USER_MODE.val",
    .pMainSetCmd = "S1_anasayfa.n5.val=S11_b1_cog_wat.USER_VALUE.val"
};

static const Bipolar_ModeInfo_t gModeStd = {
    .function = BIPOLAR_ISLEV_COAG,
    .trigger = BIPOLAR_TRIGGER_PEDAL,
    .max_watt = 400U,
    .stop_high = 0U,
    .ligature_mu = false
};

static const Bipolar_ModeInfo_t gModeLigature = {
    .function = BIPOLAR_ISLEV_COAG,
    .trigger = BIPOLAR_TRIGGER_HAND,
    .max_watt = 400U,
    .stop_high = 550U,
    .stop_low = 450U,
    .ligature_mu = true
};

static const Bipolar_ModeInfo_t gModeHand = {
    .function = BIPOLAR_ISLEV_COAG,
    .trigger = BIPOLAR_TRIGGER_HAND,
    .max_watt = 400U,
    .stop_high = 0U,
    .ligature_mu = false
};

static bool gFramePending = false;
static uint32_t gGetVarFailCount = 0U;
static uint8_t gAlarmPlateSeen = 0xFFU;
static Nextion_Frame_t gTestFrame;

static const char gLongModeCmd[] = "S1000_cok_uzun_test_sayfasi_ismi.COK_UZUN_OBJE_ISMI.USER_MODE.val";

/* =========================================================================
 * Yardımcı fonksiyonlar
 * ========================================================================= */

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
 * @brief nextion_readFrame() için CMock callback'i
 * @param pFrame Çıkış frame yapısı
 * @param numCalls CMock çağrı sayacı (kullanılmıyor)
 * @retval Frame varsa NEXTION_STATUS_OK, yoksa NEXTION_STATUS_EMPTY
 * @note Hazırlanmış frame'i bir kez döndürür
 */
static Nextion_Status_e cbNextionReadFrame(Nextion_Frame_t *pFrame, int numCalls) {

    Nextion_Status_e status = NEXTION_STATUS_EMPTY;
    (void)numCalls;

    if (true == gFramePending) {

        *pFrame = gTestFrame;
        gFramePending = false;
        status = NEXTION_STATUS_OK;
    }

    return status;
}

/**
 * @brief alarm_yonet() için test stub'ı
 * @retval None
 */
void alarm_yonet(void) {

    gAlarmPlateSeen = gAlarmPlate;
}

/**
 * @brief Bir sonraki nextion_readFrame() çağrısında dönecek TOUCH frame'ini hazırlar
 * @param type Frame tipi
 * @param page Sayfa numarası
 * @param id Nesne ID'si
 * @param event 1 basma, 0 bırakma
 * @retval None
 */
static void injectFrame(Nextion_FrameType_e type, uint8_t page, uint8_t id, uint8_t event) {

    (void)memset(&gTestFrame, 0x00, sizeof(gTestFrame));
    gTestFrame.type = type;
    gTestFrame.code = 0x65U;
    gTestFrame.length = 3U;
    gTestFrame.data[0] = page;
    gTestFrame.data[1] = id;
    gTestFrame.data[2] = event;
    gFramePending = true;
}

/**
 * @brief Program yükleme sırasında çağrılan hesaplama ve doğrulama fonksiyonlarını yok sayar
 * @param pModeInfo bipolar_modBul() her çağrıda bu değeri döndürür
 * @retval None
 */
static void ignoreHelperCalls(const Bipolar_ModeInfo_t *pModeInfo) {

    monopolar_modKontrol_IgnoreAndReturn(false);
    bipolar_modKontrol_IgnoreAndReturn(false);
    monopolar_polHesap_Ignore();
    bipolar_polHesap_Ignore();
    monopolar_endoHesap_Ignore();
    bipolar_modBul_IgnoreAndReturn(pModeInfo);
}

/**
 * @brief Program yükleme sırasında ekrana giden komutları yok sayar
 * @retval None
 */
static void ignoreDisplayCalls(void) {

    genx_sendNum_IgnoreAndReturn(GENX_SUCCESS);
    genx_sendCmd_IgnoreAndReturn(GENX_SUCCESS);
    genx_setPage_IgnoreAndReturn(GENX_SUCCESS);
    genx_delay_Ignore();
}

/**
 * @brief Watt oku, hesapla, ana sayfaya yaz, sayfaya dön
 * @param pWatt Okunacak olan değişkenin depolanacağı yer
 * @param pGetCmd Okuma komutu
 * @param pSetCmd Ana sayfaya yazma komutu
 * @retval None
 */
static void expectWattOkCalls(uint32_t *pWatt, const char *pGetCmd, const char *pSetCmd) {

    genx_getVarRetry_ExpectAndReturn(pWatt, pGetCmd, sizeof(*pWatt), GENX_SUCCESS);
    monopolar_polHesap_Ignore();
    bipolar_polHesap_Ignore();
    genx_sendCmd_ExpectAndReturn(pSetCmd, GENX_SUCCESS);
    genx_setPage_ExpectAndReturn(UI_PAGE_MAIN, GENX_SUCCESS);
}

/**
 * @brief nextion_getVarBlocking() için CMock callback'i
 * @param pContent Değerin yazılacağı buffer (kullanılmıyor)
 * @param pCmd Sorgu komutu (kullanılmıyor)
 * @param contentSize Buffer boyutu (kullanılmıyor)
 * @param numCalls CMock çağrı sayacı (kullanılmıyor)
 * @retval Önce gGetVarFailCount kadar TIMEOUT, ardından OK
 */
static Nextion_Status_e cbNextionGetVarBlocking(void *pContent, const char *pCmd, uint16_t contentSize, int numCalls) {

    Nextion_Status_e status = NEXTION_STATUS_OK;

    (void)pContent;
    (void)pCmd;
    (void)contentSize;
    (void)numCalls;

    if (gGetVarFailCount > 0U) {

        gGetVarFailCount--;
        status = NEXTION_STATUS_TIMEOUT;
    }

    return status;
}

/* =========================================================================
 * setUp / tearDown
 * ========================================================================= */

void setUp(void) {

    virtual_mem_set_all();

    HAL_GPIO_WritePin_StubWithCallback(cbHalGpioWritePin);
    nextion_readFrame_StubWithCallback(cbNextionReadFrame);

    // touch.c durumu
    (void)memset(&gMono1Cut, 0x00, sizeof(gMono1Cut));
    (void)memset(&gMono1Coag, 0x00, sizeof(gMono1Coag));
    (void)memset(&gMono2Cut, 0x00, sizeof(gMono2Cut));
    (void)memset(&gMono2Coag, 0x00, sizeof(gMono2Coag));
    (void)memset(&gBipolar1Cut, 0x00, sizeof(gBipolar1Cut));
    (void)memset(&gBipolar1Coag, 0x00, sizeof(gBipolar1Coag));

    gMono1Cut.pCfg = &gTestMonoCutCfg;
    gMono1Coag.pCfg = &gTestMonoCoagCfg;
    gMono2Cut.pCfg = &gTestMonoCutCfg;
    gMono2Coag.pCfg = &gTestMonoCoagCfg;
    gBipolar1Cut.pCfg = &gTestBipolarCutCfg;
    gBipolar1Coag.pCfg = &gTestBipolarCoagCfg;

    // CMock handle'ları içerikleriyle karşılaştırdığı için her kanala farklı bir watt değeri olsun
    gMono1Cut.runtime.user_watt = 1U;
    gMono1Coag.runtime.user_watt = 2U;
    gMono2Cut.runtime.user_watt = 3U;
    gMono2Coag.runtime.user_watt = 4U;
    gBipolar1Cut.runtime.user_watt = 5U;
    gBipolar1Coag.runtime.user_watt = 6U;

#if (0 != BIPOLAR2_CUT_MASK)
    (void)memset(&gBipolar2Cut, 0x00, sizeof(gBipolar2Cut));
    gBipolar2Cut.pCfg = &gTestBipolarCutCfg;
    gBipolar2Cut.runtime.user_watt = 7U;
#endif

#if (0 != BIPOLAR2_COAG_MASK)
    (void)memset(&gBipolar2Coag, 0x00, sizeof(gBipolar2Coag));
    gBipolar2Coag.pCfg = &gTestBipolarCoagCfg;
    gBipolar2Coag.runtime.user_watt = 8U;
#endif

    gBipolarHandSahibi = NULL;
    gAcikSayfa = UI_PAGE_MAIN;
    gPlate = PLATE_SINGLE;
    gPlateError = 0U;
    gSesVeri = 0U;
    gEndoCutKademe = 0U;
    gEndoCoagKademe = 0U;
    gEndoCutSure = 0U;
    gEndoCoagSure = 0U;
    gMonopolarCutSes = 0U;
    gSeciliPedal = PEDAL_NONE;
    gBipolarHand = 0U;
    gLigasureStart = 0U;
    gBipolarAutoStop = 0U;
    gAutoStop2 = 0U;
    gAlarmPlate = ALARM_PLATE_OFF;
    gPedalError3 = 0U;
    gMono1Koruma = 0U;
    gMono2Koruma = 0U;
    gBipolarKoruma = 0U;
    gBiPwrKoruma = 0U;
    gMonoPwrKoruma = 0U;
    gPwrKoruma = 0U;
    (void)memset(gNumBuff, 0x00, sizeof(gNumBuff));

    gVeriKayit = 0U;
    gVolumeData = 4U;

    // Sahte ortam durumu
    gFramePending = false;
    gGetVarFailCount = 0U;
    gAlarmPlateSeen = 0xFFU;
}

void tearDown(void) {

    gFramePending = false;
    gGetVarFailCount = 0U;
}

/* =========================================================================
 * touch_yonet() testleri
 * ========================================================================= */

/**
 * @brief Frame yokken hiçbir işlem yapılmamalı
 */
void test_touch_yonet_noFrame_doesNothing(void) {

    touch_yonet();

    TEST_ASSERT_EQUAL_INT(UI_PAGE_MAIN, gAcikSayfa);
}

/**
 * @brief Basma olayında açık sayfa güncellenmeli ve buton işlenmeli
 */
void test_touch_yonet_pressEvent_updatesPageAndHandlesButton(void) {
// -- Test için hazırlık adımları ------------------------------
    injectFrame(NEXTION_FRAME_TOUCH, UI_PAGE_MONO1_CUT_WATT, 7U, 1U);   // S2__BACK_BUTTON
    genx_baskaAktifVarMi_ExpectAndReturn(NULL, false);
    genx_setPage_ExpectAndReturn(UI_PAGE_MAIN, GENX_SUCCESS);
// -------------------------------------------------------------

    touch_yonet();

    TEST_ASSERT_EQUAL_INT(UI_PAGE_MONO1_CUT_WATT, gAcikSayfa);
}

/**
 * @brief Başka bir kanal aktifken basma olayı işlenmemeli
 */
void test_touch_yonet_pressEvent_otherChannelActive_isIgnored(void) {
// -- Test için hazırlık adımları ------------------------------
    injectFrame(NEXTION_FRAME_TOUCH, UI_PAGE_MAIN, 5U, 1U); // S1__MONO1_PEDAL_BUTTON
    genx_baskaAktifVarMi_ExpectAndReturn(NULL, true);
// -------------------------------------------------------------

    touch_yonet();

    TEST_ASSERT_EQUAL_INT(PEDAL_NONE, gSeciliPedal);
}

/**
 * @brief Ses sayfasında artırma/azaltma butonu bırakılınca ses susmalı
 */
void test_touch_yonet_releaseVolumeButtons_setsSoundFlag(void) {
// -- Test için hazırlık adımları ------------------------------
    gMonopolarCutSes = 1U;
    injectFrame(NEXTION_FRAME_TOUCH, UI_PAGE_VOLUME, 5U, 0U);   // S25__INCREASE_BUTTON
// -------------------------------------------------------------

    touch_yonet();
    TEST_ASSERT_EQUAL(2U, gMonopolarCutSes);

    gMonopolarCutSes = 1U;
    injectFrame(NEXTION_FRAME_TOUCH, UI_PAGE_VOLUME, 4U, 0U);   // S25__DECREASE_BUTTON
    touch_yonet();
    TEST_ASSERT_EQUAL(2U, gMonopolarCutSes);
}

/**
 * @brief Geçersiz olay değeri yok sayılmalı
 */
void test_touch_yonet_invalidEvent_isIgnored(void) {
// -- Test için hazırlık adımları ------------------------------
    gMonopolarCutSes = 1U;
    injectFrame(NEXTION_FRAME_TOUCH, UI_PAGE_VOLUME, 5U, 4U);   // 4 diye bir olay yoktur
// -------------------------------------------------------------

    touch_yonet();

    TEST_ASSERT_EQUAL(1U, gMonopolarCutSes);
}

/**
 * @brief TOUCH olmayan frame işlenmemeli, açık sayfa değişmemeli
 */
void test_touch_yonet_nonTouchFrame_isIgnored(void) {

    injectFrame(NEXTION_FRAME_PAGE, UI_PAGE_VOLUME, 5U, 1U);

    touch_yonet();

    TEST_ASSERT_EQUAL_INT(UI_PAGE_MAIN, gAcikSayfa);
}

/**
 * @brief Program yükleme bayrağı açıksa kayıtlı program okunmalı ve bayrak temizlenmeli
 */
void test_touch_yonet_dataLoadFlagSet_loadsProgram(void) {
// -- Test için hazırlık adımları ------------------------------
    gVeriKayit = 1U;
    nextion_getVarBlocking_IgnoreAndReturn(NEXTION_STATUS_OK);
    ignoreHelperCalls(NULL);
    ignoreDisplayCalls();
// -------------------------------------------------------------

    touch_yonet();

    TEST_ASSERT_EQUAL(0U, gVeriKayit);
}

/**
 * @brief Ses sayfasında artırma/azaltma dışındaki bir buton bırakılınca ses bayrağı değişmemeli
 */
void test_touch_yonet_releaseVolumePageOtherButton_keepsSoundFlag(void) {
// -- Test için hazırlık adımları ------------------------------
    gMonopolarCutSes = 1U;
    injectFrame(NEXTION_FRAME_TOUCH, UI_PAGE_VOLUME, 1U, 0U);
// -------------------------------------------------------------

    touch_yonet();

    TEST_ASSERT_EQUAL(1U, gMonopolarCutSes);
}

/**
 * @brief Ses sayfası dışındaki bir buton bırakılınca ses bayrağı değişmemeli
 */
void test_touch_yonet_releaseOtherButton_keepsSoundFlag(void) {
// -- Test için hazırlık adımları ------------------------------
    gMonopolarCutSes = 1U;
    injectFrame(NEXTION_FRAME_TOUCH, UI_PAGE_MAIN, 5U, 0U);
// -------------------------------------------------------------

    touch_yonet();

    TEST_ASSERT_EQUAL(1U, gMonopolarCutSes);
}

/* =========================================================================
 * touch_basmaOlayi() testleri
 * ========================================================================= */

/**
 * @brief objName 0 ise hiçbir işlem yapılmamalı
 */
void test_touch_basma_zeroObject_doesNothing(void) {

    touch_basmaOlayi(0U);
}

/**
 * @brief Tanımsız buton hiçbir işlem yapmamalı
 */
void test_touch_basma_unknownObject_doesNothing(void) {
// -- Test için hazırlık adımları ------------------------------
    uint16_t obj =  NEXTION_TOUCH_KEY(0xFF, 0xFF);
// -------------------------------------------------------------

    touch_basmaOlayi(obj);
}

/**
 * @brief Plate sayfasında DUAL seçiliyken DUAL görselleri çizilmeli
 */
void test_touch_basma_plateDual_restoresDualImages(void) {
// -- Test için hazırlık adımları ------------------------------
    gAcikSayfa = UI_PAGE_PLATE;
    gPlate = PLATE_DUAL;
    genx_sendCmd_ExpectAndReturn("S18_plate_sec.p3.pic=111", GENX_SUCCESS);
    genx_sendCmd_ExpectAndReturn("S18_plate_sec.p2.pic=103", GENX_SUCCESS);
    genx_sendCmd_ExpectAndReturn("S18_plate_sec.p5.pic=110", GENX_SUCCESS);
// -------------------------------------------------------------

    touch_basmaOlayi(0U);
}

/**
 * @brief Plate sayfasında SINGLE seçiliyken SINGLE görselleri çizilmeli
 */
void test_touch_basma_plateSingle_restoresSingleImages(void) {
// -- Test için hazırlık adımları ------------------------------
    gAcikSayfa = UI_PAGE_PLATE;
    gPlate = PLATE_SINGLE;
    genx_sendCmd_ExpectAndReturn("S18_plate_sec.p5.pic=111", GENX_SUCCESS);
    genx_sendCmd_ExpectAndReturn("S18_plate_sec.p0.pic=102", GENX_SUCCESS);
    genx_sendCmd_ExpectAndReturn("S18_plate_sec.p3.pic=110", GENX_SUCCESS);
// -------------------------------------------------------------

    touch_basmaOlayi(0U);
}

/**
 * @brief Plate sayfasında geçersiz plate değeri ekrana dokunmamalı
 */
void test_touch_basma_plateInvalid_sendsNothing(void) {
// -- Test için hazırlık adımları ------------------------------
    gAcikSayfa = UI_PAGE_PLATE;
    gPlate = 7U;
// -------------------------------------------------------------

    touch_basmaOlayi(0U);
}

/**
 * @brief Mono1 CUT watt butonu watt sayfasını açmalı
 */
void test_touch_basma_mono1CutWatt_normalMode_opensWattPage(void) {
#if (0 != MONO1_CUT_EN_CUT)
// -- Test için hazırlık adımları ------------------------------
    genx_setPage_ExpectAndReturn(UI_PAGE_MONO1_CUT_WATT, GENX_SUCCESS);
// -------------------------------------------------------------

    touch_basmaOlayi(S1__MONO1_CUT_WATT_BUTTON);

#endif /* (0 != MONO1_CUT_EN_CUT) */
}

/**
 * @brief Mono1 CUT watt butonu POLYPECTOMY modunda endo sayfasını açmalı
 */
void test_touch_basma_mono1CutWatt_polypectomy_opensEndoPage(void) {
#if (0 != MONO1_CUT_EN_POLYPECTOMY)
// -- Test için hazırlık adımları ------------------------------
    gMono1Cut.runtime.user_mode = MONOPOLAR_CUTMODE_POLYPECTOMY;
    monopolar_modEtkinMi_ExpectAndReturn(&gMono1Cut, MONOPOLAR_CUTMODE_POLYPECTOMY, true);
    genx_setPage_ExpectAndReturn(UI_PAGE_MONO1_ENDO, GENX_SUCCESS);
// -------------------------------------------------------------

    touch_basmaOlayi(S1__MONO1_CUT_WATT_BUTTON);

#endif /* (0 != MONO1_CUT_EN_POLYPECTOMY) */
}

/**
 * @brief Mono1 CUT watt butonu PAPILLOTOMES modunda endo sayfasını açmalı
 */
void test_touch_basma_mono1CutWatt_papillotomes_opensEndoPage(void) {
#if (0 != MONO1_CUT_EN_PAPILLOTOMES)
// -- Test için hazırlık adımları ------------------------------
    gMono1Cut.runtime.user_mode = MONOPOLAR_CUTMODE_PAPILLOTOMES;
    monopolar_modEtkinMi_ExpectAndReturn(&gMono1Cut, MONOPOLAR_CUTMODE_PAPILLOTOMES, true);
    genx_setPage_ExpectAndReturn(UI_PAGE_MONO1_ENDO, GENX_SUCCESS);
// -------------------------------------------------------------

    touch_basmaOlayi(S1__MONO1_CUT_WATT_BUTTON);

#endif /* (0 != MONO1_CUT_EN_PAPILLOTOMES) */
}

/**
 * @brief Kayıtlı mod endo ama bu kanalda kapalıysa normal watt sayfası açılmalı
 */
void test_touch_basma_mono1CutWatt_endoModeDisabled_opensWattPage(void) {
#if (0 != MONO1_CUT_EN_POLYPECTOMY)
// -- Test için hazırlık adımları ------------------------------
    gMono1Cut.runtime.user_mode = MONOPOLAR_CUTMODE_POLYPECTOMY;
    monopolar_modEtkinMi_ExpectAndReturn(&gMono1Cut, MONOPOLAR_CUTMODE_POLYPECTOMY, false);
    genx_setPage_ExpectAndReturn(UI_PAGE_MONO1_CUT_WATT, GENX_SUCCESS);
// -------------------------------------------------------------

    touch_basmaOlayi(S1__MONO1_CUT_WATT_BUTTON);

#endif /* (0 != MONO1_CUT_EN_POLYPECTOMY) */
}

/**
 * @brief Mono2 CUT watt butonu normal modda watt sayfasını açmalı
 */
void test_touch_basma_mono2CutWatt_normalMode_opensWattPage(void) {
#if (0 != MONO2_CUT_EN_CUT)
// -- Test için hazırlık adımları ------------------------------
    gMono2Cut.runtime.user_mode = MONOPOLAR_CUTMODE_CUT;
    genx_setPage_ExpectAndReturn(UI_PAGE_MONO2_CUT_WATT, GENX_SUCCESS);
// -------------------------------------------------------------

    touch_basmaOlayi(S1__MONO2_CUT_WATT_BUTTON);

#endif /* (0 != MONO2_CUT_EN_СUT) */
}

/**
 * @brief Mono2'nin endo sayfası yok, endo modunda sayfa değiştirilmemeli
 */
void test_touch_basma_mono2CutWatt_endoMode_doesNotChangePage(void) {
#if (1 != MONO2_CUT_EN_POLYPECTOMY)
// -- Test için hazırlık adımları ------------------------------
    gMono2Cut.runtime.user_mode = MONOPOLAR_CUTMODE_POLYPECTOMY;
    monopolar_modEtkinMi_ExpectAndReturn(&gMono2Cut, MONOPOLAR_CUTMODE_POLYPECTOMY, true);
// -------------------------------------------------------------

    touch_basmaOlayi(S1__MONO2_CUT_WATT_BUTTON);

#endif /* (0 != MONO2_CUT_EN_POLYPECTOMY) */
}

/**
 * @brief Monopolar mod ve watt butonları ilgili sayfaları açmalı
 */
void test_touch_basma_monopolarButtons_openOwnPages(void) {

#if (0 != MONO1_CUT_MASK)
    genx_setPage_ExpectAndReturn(UI_PAGE_MONO1_CUT_MODE, GENX_SUCCESS);
    touch_basmaOlayi(S1__MONO1_CUT_MODE_BUTTON);
#endif /* (0 != MONO1_CUT_MASK) */

#if (0 != MONO1_COAG_MASK)
    genx_setPage_ExpectAndReturn(UI_PAGE_MONO1_COAG_WATT, GENX_SUCCESS);
    touch_basmaOlayi(S1__MONO1_COAG_WATT_BUTTON);

    genx_setPage_ExpectAndReturn(UI_PAGE_MONO1_COAG_MODE, GENX_SUCCESS);
    touch_basmaOlayi(S1__MONO1_COAG_MODE_BUTTON);
#endif /* (0 != MONO1_COAG_MASK) */

#if (0 != MONO2_CUT_MASK)
    genx_setPage_ExpectAndReturn(UI_PAGE_MONO2_CUT_MODE, GENX_SUCCESS);
    touch_basmaOlayi(S1__MONO2_CUT_MODE_BUTTON);
#endif /* (0 != MONO2_CUT_MASK) */

#if (0 != MONO2_COAG_MASK)
    genx_setPage_ExpectAndReturn(UI_PAGE_MONO2_COAG_WATT, GENX_SUCCESS);
    touch_basmaOlayi(S1__MONO2_COAG_WATT_BUTTON);

    genx_setPage_ExpectAndReturn(UI_PAGE_MONO2_COAG_MODE, GENX_SUCCESS);
    touch_basmaOlayi(S1__MONO2_COAG_MODE_BUTTON);
#endif /* (0 != MONO2_COAG_MASK) */

}

/**
 * @brief Bipolar watt ve mod butonları ilgili sayfaları açmalı
 */
void test_touch_basma_bipolarButtons_openOwnPages(void) {

#if (0 != BIPOLAR1_CUT_MASK)
    genx_setPage_ExpectAndReturn(UI_PAGE_BIPOLAR1_CUT_WATT, GENX_SUCCESS);
    touch_basmaOlayi(S1__BIPOLAR1_CUT_WATT_BUTTON);

    genx_setPage_ExpectAndReturn(UI_PAGE_BIPOLAR1_CUT_MODE, GENX_SUCCESS);
    touch_basmaOlayi(S1__BIPOLAR1_CUT_MODE_BUTTON);
#endif /* #if (0 != BIPOLAR1_CUT_MASK) */

#if (0 != BIPOLAR1_COAG_MASK)
    genx_setPage_ExpectAndReturn(UI_PAGE_BIPOLAR1_COAG_WATT, GENX_SUCCESS);
    touch_basmaOlayi(S1__BIPOLAR1_COAG_WATT_BUTTON);

    genx_setPage_ExpectAndReturn(UI_PAGE_BIPOLAR1_COAG_MODE, GENX_SUCCESS);
    touch_basmaOlayi(S1__BIPOLAR1_COAG_MODE_BUTTON);
#endif /* (0 != BIPOLAR1_COAG_MASK) */

#if (0 != BIPOLAR2_CUT_MASK)
    genx_setPage_ExpectAndReturn(UI_PAGE_BIPOLAR2_CUT_WATT, GENX_SUCCESS);
    touch_basmaOlayi(S1__BIPOLAR2_CUT_WATT_BUTTON);

    genx_setPage_ExpectAndReturn(UI_PAGE_BIPOLAR2_CUT_MODE, GENX_SUCCESS);
    touch_basmaOlayi(S1__BIPOLAR2_CUT_MODE_BUTTON);
#endif /* (0 != BIPOLAR2_CUT_MASK) */

#if (0 != BIPOLAR2_COAG_MASK)
    genx_setPage_ExpectAndReturn(UI_PAGE_BIPOLAR2_COAG_WATT, GENX_SUCCESS);
    touch_basmaOlayi(S1__BIPOLAR2_COAG_WATT_BUTTON);

    genx_setPage_ExpectAndReturn(UI_PAGE_BIPOLAR2_COAG_MODE, GENX_SUCCESS);
    touch_basmaOlayi(S1__BIPOLAR2_COAG_MODE_BUTTON);
#endif /* (0 != BIPOLAR2_COAG_MASK) */

}

/**
 * @brief Plate, program, log ve menü butonları ilgili sayfaları açmalı
 */
void test_touch_basma_utilityButtons_openOwnPages(void) {

    genx_setPage_ExpectAndReturn(UI_PAGE_PLATE, GENX_SUCCESS);
    touch_basmaOlayi(S1__PLATE_BUTTON);

    genx_setPage_ExpectAndReturn(UI_PAGE_PROGRAM, GENX_SUCCESS);
    touch_basmaOlayi(S1__PROGRAM_FAV_BUTTON);

    genx_setPage_ExpectAndReturn(UI_PAGE_PROGRAM, GENX_SUCCESS);
    touch_basmaOlayi(S1__SELECTED_PROG_FIELD);

    genx_setPage_ExpectAndReturn(UI_PAGE_LOG, GENX_SUCCESS);
    touch_basmaOlayi(S1__LOG_BUTTON);

    genx_setPage_ExpectAndReturn(UI_PAGE_MENU_SETTINGS, GENX_SUCCESS);
    touch_basmaOlayi(S1__MENU_BUTTON_BUTTON);
}

/**
 * @brief Geri butonları ana sayfaya dönmeli
 */
void test_touch_basma_backButtons_returnToMainPage(void) {
// -- Test için hazırlık adımları ------------------------------
    static const uint16_t button[] = {
        S2__BACK_BUTTON, S3__BACK_BUTTON, S4__BACK_BUTTON, 
        S5__BACK_BUTTON, S6__BACK_BUTTON, S7__BACK_BUTTON, 
        S8__BACK_BUTTON, S9__BACK_BUTTON, S10__BACK_BUTTON, 
        S11__BACK_BUTTON, S12__BACK_BUTTON, S13__BACK_BUTTON, 
        S14__BACK_BUTTON, S15__BACK_BUTTON, S16__BACK_BUTTON, 
        S17__BACK_BUTTON, S18__BACK_BUTTON, S18__OK_BUTTON, 
        S20__BACK_BUTTON, S21__BACK_BUTTON
    };
// -------------------------------------------------------------

    for (uint32_t i = 0U; i < (sizeof(button) / sizeof(button[0])); i++) {

        genx_setPage_ExpectAndReturn(UI_PAGE_MAIN, GENX_SUCCESS);
        touch_basmaOlayi(button[i]);
    }
}

/**
 * @brief Seçili Mono1 pedal ikonuna tekrar basılınca seçim kalkmalı
 */
void test_touch_basma_mono1Pedal_alreadySelected_deselects(void) {
// -- Test için hazırlık adımları ------------------------------
    gSeciliPedal = PEDAL_MONO1;
    genx_sendCmd_ExpectAndReturn("S1_anasayfa.p4.pic=6", GENX_SUCCESS);
// -------------------------------------------------------------

    touch_basmaOlayi(S1__MONO1_PEDAL_BUTTON);

    TEST_ASSERT_EQUAL_INT(PEDAL_NONE, gSeciliPedal);
}

/**
 * @brief Mono1 pedalı seçili değilken basılınca seçilmeli
 */
void test_touch_basma_mono1Pedal_notSelected_selects(void) {
// -- Test için hazırlık adımları ------------------------------
    gSeciliPedal = PEDAL_NONE;
// -------------------------------------------------------------
    genx_sendCmd_ExpectAndReturn("S1_anasayfa.p4.pic=0", GENX_SUCCESS);

    touch_basmaOlayi(S1__MONO1_PEDAL_BUTTON);

    TEST_ASSERT_EQUAL_INT(PEDAL_MONO1, gSeciliPedal);
}

/**
 * @brief Başka pedal seçiliyken Mono1 seçilince önceki pedalın görseli kapatılmalı
 */
void test_touch_basma_mono1Pedal_otherSelected_resetsPreviousImage(void) {
// -- Test için hazırlık adımları ------------------------------
    gSeciliPedal = PEDAL_MONO2;
    genx_sendCmd_ExpectAndReturn("S1_anasayfa.p4.pic=0", GENX_SUCCESS);
    genx_sendCmd_ExpectAndReturn("S1_anasayfa.p5.pic=6", GENX_SUCCESS);
// -------------------------------------------------------------

    touch_basmaOlayi(S1__MONO1_PEDAL_BUTTON);

    TEST_ASSERT_EQUAL_INT(PEDAL_MONO1, gSeciliPedal);
}

/**
 * @brief Seçili Mono2 pedalına tekrar basılınca seçim kalkmalı
 */
void test_touch_basma_mono2Pedal_alreadySelected_deselects(void) {
// -- Test için hazırlık adımları ------------------------------
    gSeciliPedal = PEDAL_MONO2;
    genx_sendCmd_ExpectAndReturn("S1_anasayfa.p5.pic=6", GENX_SUCCESS);
// -------------------------------------------------------------

    touch_basmaOlayi(S1__MONO2_PEDAL_BUTTON);

    TEST_ASSERT_EQUAL_INT(PEDAL_NONE, gSeciliPedal);
}

/**
 * @brief Mono2 pedalı seçili değilken basılınca seçilmeli
 */
void test_touch_basma_mono2Pedal_notSelected_selects(void) {

    genx_sendCmd_ExpectAndReturn("S1_anasayfa.p5.pic=0", GENX_SUCCESS);

    touch_basmaOlayi(S1__MONO2_PEDAL_BUTTON);

    TEST_ASSERT_EQUAL_INT(PEDAL_MONO2, gSeciliPedal);
}

/**
 * @brief Seçili Bipolar1 pedalına tekrar basılınca seçim kalkmalı ve röleler güncellenmeli
 */
void test_touch_basma_bipolarPedal_alreadySelected_deselects(void) {
// -- Test için hazırlık adımları ------------------------------
    gSeciliPedal = PEDAL_BIPOLAR1;
    HAND_RELAY_GPIO_Port->ODR |= HAND_RELAY_Pin;
    genx_sendCmd_ExpectAndReturn("S1_anasayfa.p6.pic=5", GENX_SUCCESS);
// -------------------------------------------------------------

    touch_basmaOlayi(S1__BIPOLAR_PEDAL_BUTTON);

    TEST_ASSERT_EQUAL_INT(PEDAL_NONE, gSeciliPedal);
    TEST_ASSERT_BITS_LOW(HAND_RELAY_Pin, HAND_RELAY_GPIO_Port->ODR);
}

/**
 * @brief Bipolar1 pedalı seçilince START gibi hand modu STANDARD'a dönmeli
 */
void test_touch_basma_bipolarPedal_handMode_fallsBackToStandard(void) {
// -- Test için hazırlık adımları ------------------------------
    gBipolar1Coag.runtime.user_mode = BIPOLAR_STD_COAGMODE_START;
    bipolar_modBul_IgnoreAndReturn(&gModeHand);
    monopolar_polHesap_Ignore();
    bipolar_polHesap_Ignore();
    genx_sendCmd_ExpectAndReturn("S1_anasayfa.p6.pic=4", GENX_SUCCESS);
    genx_sendNum_ExpectAndReturn(gNumBuff, sizeof(gNumBuff), "S13_b1_cog_mod.USER_MODE.val=", (int16_t)BIPOLAR_STD_COAGMODE_STANDARD, GENX_SUCCESS);
    genx_sendCmd_ExpectAndReturn("S1_anasayfa.p20.pic=52", GENX_SUCCESS);
// -------------------------------------------------------------

    touch_basmaOlayi(S1__BIPOLAR_PEDAL_BUTTON);

    TEST_ASSERT_EQUAL_INT(PEDAL_BIPOLAR1, gSeciliPedal);
    TEST_ASSERT_EQUAL_UINT32(BIPOLAR_STD_COAGMODE_STANDARD, gBipolar1Coag.runtime.user_mode);
}

/**
 * @brief Bipolar1 pedalı seçilince pedalla çalışan mod değiştirilmemeli
 */
void test_touch_basma_bipolarPedal_pedalMode_keepsMode(void) {
// -- Test için hazırlık adımları ------------------------------
    gBipolar1Coag.runtime.user_mode = BIPOLAR_STD_COAGMODE_FORCED;
    bipolar_modBul_IgnoreAndReturn(&gModeStd);
    genx_sendCmd_ExpectAndReturn("S1_anasayfa.p6.pic=4", GENX_SUCCESS);
// -------------------------------------------------------------

    touch_basmaOlayi(S1__BIPOLAR_PEDAL_BUTTON);

    TEST_ASSERT_EQUAL_UINT32(BIPOLAR_STD_COAGMODE_FORCED, gBipolar1Coag.runtime.user_mode);
}

/**
 * @brief Mod bilgisi bulunamazsa Bipolar1 pedalı seçilince mod değiştirilmemeli
 */
void test_touch_basma_bipolarPedal_unknownMode_keepsMode(void) {
// -- Test için hazırlık adımları ------------------------------
    gBipolar1Coag.runtime.user_mode = 42U;
    bipolar_modBul_IgnoreAndReturn(NULL);
    genx_sendCmd_ExpectAndReturn("S1_anasayfa.p6.pic=4", GENX_SUCCESS);
// -------------------------------------------------------------

    touch_basmaOlayi(S1__BIPOLAR_PEDAL_BUTTON);

    TEST_ASSERT_EQUAL_UINT32(42U, gBipolar1Coag.runtime.user_mode);
}

/**
 * @brief Ligature özellikli hand modu pedal seçilince değiştirilmemeli
 */
void test_touch_basma_bipolarPedal_ligatureHandMode_keepsMode(void) {
// -- Test için hazırlık adımları ------------------------------
    gBipolar1Coag.runtime.user_mode = BIPOLAR_SEAL_COAGMODE_LIGATION;
    bipolar_modBul_IgnoreAndReturn(&gModeLigature);
    genx_sendCmd_ExpectAndReturn("S1_anasayfa.p6.pic=4", GENX_SUCCESS);
// -------------------------------------------------------------

    touch_basmaOlayi(S1__BIPOLAR_PEDAL_BUTTON);

    TEST_ASSERT_EQUAL_UINT32(BIPOLAR_SEAL_COAGMODE_LIGATION, gBipolar1Coag.runtime.user_mode);
}

/**
 * @brief Seçili Bipolar2 pedalına tekrar basılınca seçim kalkmalı
 */
void test_touch_basma_sealPedal_alreadySelected_deselects(void) {
// -- Test için hazırlık adımları ------------------------------
    gSeciliPedal = PEDAL_BIPOLAR2;
    bipolar_modBul_IgnoreAndReturn(NULL);
    genx_sendCmd_ExpectAndReturn("S1_anasayfa.p7.pic=5", GENX_SUCCESS);
// -------------------------------------------------------------

    touch_basmaOlayi(S1__SEAL_PEDAL_BUTTON);

    TEST_ASSERT_EQUAL_INT(PEDAL_NONE, gSeciliPedal);
}

/**
 * @brief Bipolar2 pedalı seçili değilken basılınca seçilmeli
 */
void test_touch_basma_sealPedal_notSelected_selects(void) {
// -- Test için hazırlık adımları ------------------------------
    gSeciliPedal = PEDAL_NONE;
    bipolar_modBul_IgnoreAndReturn(NULL);
    genx_sendCmd_ExpectAndReturn("S1_anasayfa.p7.pic=4", GENX_SUCCESS);
// -------------------------------------------------------------

    touch_basmaOlayi(S1__SEAL_PEDAL_BUTTON);

    TEST_ASSERT_EQUAL_INT(PEDAL_BIPOLAR2, gSeciliPedal);
}

/* =========================================================================
 * touch_tumPedalKapat() testleri
 * ========================================================================= */

/**
 * @brief Önceki pedalın görseli kapatılmalı ve yeni seçim PEDAL_NONE olmalı
 */
void test_touch_tumPedalKapat_previousPedal_sendsResetImage(void) {

    gSeciliPedal = PEDAL_MONO1;
    genx_sendCmd_ExpectAndReturn("S1_anasayfa.p4.pic=6", GENX_SUCCESS);
    touch_tumPedalKapat(PEDAL_NONE);
    TEST_ASSERT_EQUAL_INT(PEDAL_NONE, gSeciliPedal);

    gSeciliPedal = PEDAL_MONO2;
    genx_sendCmd_ExpectAndReturn("S1_anasayfa.p5.pic=6", GENX_SUCCESS);
    touch_tumPedalKapat(PEDAL_NONE);
    TEST_ASSERT_EQUAL_INT(PEDAL_NONE, gSeciliPedal);

    gSeciliPedal = PEDAL_BIPOLAR1;
    genx_sendCmd_ExpectAndReturn("S1_anasayfa.p6.pic=5", GENX_SUCCESS);
    touch_tumPedalKapat(PEDAL_NONE);
    TEST_ASSERT_EQUAL_INT(PEDAL_NONE, gSeciliPedal);

    gSeciliPedal = PEDAL_BIPOLAR2;
    genx_sendCmd_ExpectAndReturn("S1_anasayfa.p7.pic=5", GENX_SUCCESS);
    touch_tumPedalKapat(PEDAL_NONE);
    TEST_ASSERT_EQUAL_INT(PEDAL_NONE, gSeciliPedal);
}

/**
 * @brief Aynı pedal yeniden seçilince görsel komutu gönderilmemeli, hand sahibi temizlenmeli
 */
void test_touch_tumPedalKapat_samePedal_sendsNothingAndClearsHandOwner(void) {
// -- Test için hazırlık adımları ------------------------------
    gSeciliPedal = PEDAL_MONO1;
    gBipolarHandSahibi = &gBipolar1Coag;
// -------------------------------------------------------------

    touch_tumPedalKapat(PEDAL_MONO1);

    TEST_ASSERT_EQUAL_INT(PEDAL_MONO1, gSeciliPedal);
    TEST_ASSERT_NULL(gBipolarHandSahibi);
}

/**
 * @brief Hepsini kapatma hand sahibini silmemeli
 */
void test_touch_tumPedalKapat_none_keepsHandOwner(void) {
// -- Test için hazırlık adımları ------------------------------
    gBipolarHandSahibi = &gBipolar1Coag;
    bipolar_modBul_IgnoreAndReturn(&gModeHand);
// -------------------------------------------------------------

    touch_tumPedalKapat(PEDAL_NONE);

    TEST_ASSERT_EQUAL_PTR(&gBipolar1Coag, gBipolarHandSahibi);
    TEST_ASSERT_EQUAL(1U, gBipolarHand);
}

/* =========================================================================
 * Monopolar watt ve mod sayfaları testleri
 * ========================================================================= */

/**
 * @brief Watt değer okunmalı, hesaplanmalı, ana sayfaya yazılıp sayfaya dönülmeli
 */
void test_touch_monoWattOk_mono1Cut_readsAndReturnsToMain(void) {

    expectWattOkCalls(&gMono1Cut.runtime.user_watt, gTestMonoCutCfg.pWattGetCmd, gTestMonoCutCfg.pMainSetCmd);

    touch_monoWattOk(&gMono1Cut);
}

/**
 * @brief Watt OK butonları kendi kanallarının değerini okumalı
 */
void test_touch_basma_monoWattOkButtons_readOwnChannel(void) {

    expectWattOkCalls(&gMono1Cut.runtime.user_watt, gTestMonoCutCfg.pWattGetCmd, gTestMonoCutCfg.pMainSetCmd);
    touch_basmaOlayi(S2__OK_BUTTON);

    expectWattOkCalls(&gMono1Coag.runtime.user_watt, gTestMonoCoagCfg.pWattGetCmd, gTestMonoCoagCfg.pMainSetCmd);
    touch_basmaOlayi(S4__OK_BUTTON);

    expectWattOkCalls(&gMono2Cut.runtime.user_watt, gTestMonoCutCfg.pWattGetCmd, gTestMonoCutCfg.pMainSetCmd);
    touch_basmaOlayi(S6__OK_BUTTON);

    expectWattOkCalls(&gMono2Coag.runtime.user_watt, gTestMonoCoagCfg.pWattGetCmd, gTestMonoCoagCfg.pMainSetCmd);
    touch_basmaOlayi(S8__OK_BUTTON);
}

/**
 * @brief Geçerli mod ve geçerli watt ile ana sayfaya dönülmeli
 */
void test_touch_monoModOk_validModeAndWatt_returnsToMain(void) {
// -- Test için hazırlık adımları ------------------------------
    gMono1Cut.runtime.user_watt = 100U;
    genx_getVarRetry_ExpectAndReturn(&gMono1Cut.runtime.user_mode, gTestMonoCutCfg.pModeGetCmd, sizeof(gMono1Cut.runtime.user_mode), GENX_SUCCESS);
    monopolar_modKontrol_ExpectAndReturn(&gMono1Cut, false);
    monopolar_polHesap_Ignore();
    bipolar_polHesap_Ignore();
    genx_setPage_ExpectAndReturn(UI_PAGE_MAIN, GENX_SUCCESS);
// -------------------------------------------------------------

    touch_monoModOk(&gMono1Cut);
}

/**
 * @brief Kapalı mod seçilmişse varsayılan mod ekrana yazılmalı, sayfa değişmemeli
 */
void test_touch_monoModOk_invalidMode_sendsDefaultModeAndStays(void) {
// -- Test için hazırlık adımları ------------------------------
    genx_getVarRetry_ExpectAndReturn(&gMono1Cut.runtime.user_mode, gTestMonoCutCfg.pModeGetCmd, sizeof(gMono1Cut.runtime.user_mode), GENX_SUCCESS);
    monopolar_modKontrol_ExpectAndReturn(&gMono1Cut, true);
    genx_sendNum_ExpectAndReturn(gNumBuff, sizeof(gNumBuff), "S3_m1_cut_mod.USER_MODE.val=", (int16_t)MONOPOLAR_CUTMODE_CUT, GENX_SUCCESS);
// -------------------------------------------------------------

    touch_monoModOk(&gMono1Cut);
}

/**
 * @brief Watt 0 veya kanalın sınırından büyükse sayfa değişmemeli
 */
void test_touch_monoModOk_wattOutOfRange_staysOnPage(void) {
// -- Test için hazırlık adımları ------------------------------
    genx_getVarRetry_ExpectAndReturn(&gMono1Cut.runtime.user_mode, gTestMonoCutCfg.pModeGetCmd, sizeof(gMono1Cut.runtime.user_mode), GENX_SUCCESS);
    monopolar_modKontrol_ExpectAndReturn(&gMono1Cut, false);
    genx_getVarRetry_ExpectAndReturn(&gMono1Cut.runtime.user_mode, gTestMonoCutCfg.pModeGetCmd, sizeof(gMono1Cut.runtime.user_mode), GENX_SUCCESS);
    monopolar_modKontrol_ExpectAndReturn(&gMono1Cut, false);
    monopolar_polHesap_Ignore();
    bipolar_polHesap_Ignore();
// -------------------------------------------------------------

    gMono1Cut.runtime.user_watt = 0U;
    touch_monoModOk(&gMono1Cut);

    gMono1Cut.runtime.user_watt = gTestMonoCutCfg.max_watt + 1U;
    touch_monoModOk(&gMono1Cut);
}

/**
 * @brief Watt tam sınırdaysa sayfa değişmeli
 */
void test_touch_monoModOk_wattAtLimit_returnsToMain(void) {
// -- Test için hazırlık adımları ------------------------------
    gMono1Cut.runtime.user_watt = gTestMonoCutCfg.max_watt;
    genx_getVarRetry_ExpectAndReturn(&gMono1Cut.runtime.user_mode, gTestMonoCutCfg.pModeGetCmd, sizeof(gMono1Cut.runtime.user_mode), GENX_SUCCESS);
    monopolar_modKontrol_ExpectAndReturn(&gMono1Cut, false);
    monopolar_polHesap_Ignore();
    bipolar_polHesap_Ignore();
    genx_setPage_ExpectAndReturn(UI_PAGE_MAIN, GENX_SUCCESS);
// -------------------------------------------------------------

    touch_monoModOk(&gMono1Cut);
}

/**
 * @brief Varsayılan mod komutu buffer'a sığmazsa ekrana yazılmamalı
 */
void test_touch_monoModOk_defaultModeCmdTooLong_sendsNothing(void) {
// -- Test için hazırlık adımları ------------------------------
    Monopolar_Config_t testCfg = gTestMonoCutCfg;
    testCfg.pModeGetCmd = gLongModeCmd;
    gMono1Cut.pCfg = &testCfg;
    genx_getVarRetry_ExpectAndReturn(&gMono1Cut.runtime.user_mode, gLongModeCmd, sizeof(gMono1Cut.runtime.user_mode), GENX_SUCCESS);
    monopolar_modKontrol_ExpectAndReturn(&gMono1Cut, true);
// -------------------------------------------------------------

    touch_monoModOk(&gMono1Cut);
}

/**
 * @brief Mod OK butonları kendi kanallarının modunu okumalı
 */
void test_touch_basma_monoModOkButtons_readOwnChannel(void) {
// -- Test için hazırlık adımları ------------------------------
    monopolar_polHesap_Ignore();
    bipolar_polHesap_Ignore();
    gMono1Cut.runtime.user_watt = 100U;
    gMono1Coag.runtime.user_watt = 110U;
    gMono2Cut.runtime.user_watt = 90U;
    gMono2Coag.runtime.user_watt = 112U;
// -------------------------------------------------------------

    genx_getVarRetry_ExpectAndReturn(&gMono1Cut.runtime.user_mode, gTestMonoCutCfg.pModeGetCmd, sizeof(gMono1Cut.runtime.user_mode), GENX_SUCCESS);
    monopolar_modKontrol_ExpectAndReturn(&gMono1Cut, false);
    genx_setPage_ExpectAndReturn(UI_PAGE_MAIN, GENX_SUCCESS);
    touch_basmaOlayi(S3__OK_BUTTON);

    genx_getVarRetry_ExpectAndReturn(&gMono1Coag.runtime.user_mode, gTestMonoCoagCfg.pModeGetCmd, sizeof(gMono1Coag.runtime.user_mode), GENX_SUCCESS);
    monopolar_modKontrol_ExpectAndReturn(&gMono1Coag, false);
    genx_setPage_ExpectAndReturn(UI_PAGE_MAIN, GENX_SUCCESS);
    touch_basmaOlayi(S5__OK_BUTTON);

    genx_getVarRetry_ExpectAndReturn(&gMono2Cut.runtime.user_mode, gTestMonoCutCfg.pModeGetCmd, sizeof(gMono2Cut.runtime.user_mode), GENX_SUCCESS);
    monopolar_modKontrol_ExpectAndReturn(&gMono2Cut, false);
    genx_setPage_ExpectAndReturn(UI_PAGE_MAIN, GENX_SUCCESS);
    touch_basmaOlayi(S7__OK_BUTTON);

    genx_getVarRetry_ExpectAndReturn(&gMono2Coag.runtime.user_mode, gTestMonoCoagCfg.pModeGetCmd, sizeof(gMono2Coag.runtime.user_mode), GENX_SUCCESS);
    monopolar_modKontrol_ExpectAndReturn(&gMono2Coag, false);
    genx_setPage_ExpectAndReturn(UI_PAGE_MAIN, GENX_SUCCESS);
    touch_basmaOlayi(S9__OK_BUTTON);
}

/**
 * @brief POLYPECTOMY butonu mod açıksa modu seçip endo sayfasını açmalı
 */
void test_touch_basma_polypectomyButton_enabled_setsModeAndOpensEndoPage(void) {
// -- Test için hazırlık adımları ------------------------------
    monopolar_modEtkinMi_ExpectAndReturn(&gMono1Cut, MONOPOLAR_CUTMODE_POLYPECTOMY, true);
    genx_setPage_ExpectAndReturn(UI_PAGE_MONO1_ENDO, GENX_SUCCESS);
// -------------------------------------------------------------

    touch_basmaOlayi(S3__POLYPECTOMY_BUTTON);

    TEST_ASSERT_EQUAL_UINT32(MONOPOLAR_CUTMODE_POLYPECTOMY, gMono1Cut.runtime.user_mode);
}

/**
 * @brief POLYPECTOMY butonu mod kapalıysa hiçbir şey yapmamalı
 */
void test_touch_basma_polypectomyButton_disabled_doesNothing(void) {
// -- Test için hazırlık adımları ------------------------------
    gMono1Cut.runtime.user_mode = MONOPOLAR_CUTMODE_CUT;
    monopolar_modEtkinMi_ExpectAndReturn(&gMono1Cut, MONOPOLAR_CUTMODE_POLYPECTOMY, false);
// -------------------------------------------------------------

    touch_basmaOlayi(S3__POLYPECTOMY_BUTTON);

    TEST_ASSERT_EQUAL_UINT32(MONOPOLAR_CUTMODE_CUT, gMono1Cut.runtime.user_mode);
}

/**
 * @brief PAPILLOTOMES butonu mod açıksa modu seçip endo sayfasını açmalı
 */
void test_touch_basma_papillotomesButton_enabled_setsModeAndOpensEndoPage(void) {
// -- Test için hazırlık adımları ------------------------------
    monopolar_modEtkinMi_ExpectAndReturn(&gMono1Cut, MONOPOLAR_CUTMODE_PAPILLOTOMES, true);
    genx_setPage_ExpectAndReturn(UI_PAGE_MONO1_ENDO, GENX_SUCCESS);
// -------------------------------------------------------------

    touch_basmaOlayi(S3__PAPILLOTOMES_BUTTON);

    TEST_ASSERT_EQUAL_UINT32(MONOPOLAR_CUTMODE_PAPILLOTOMES, gMono1Cut.runtime.user_mode);
}

/**
 * @brief PAPILLOTOMES butonu mod kapalıysa hiçbir şey yapmamalı
 */
void test_touch_basma_papillotomesButton_disabled_doesNothing(void) {
// -- Test için hazırlık adımları ------------------------------
    gMono1Cut.runtime.user_mode = MONOPOLAR_CUTMODE_CUT;
    monopolar_modEtkinMi_ExpectAndReturn(&gMono1Cut, MONOPOLAR_CUTMODE_PAPILLOTOMES, false);
// -------------------------------------------------------------

    touch_basmaOlayi(S3__PAPILLOTOMES_BUTTON);

    TEST_ASSERT_EQUAL_UINT32(MONOPOLAR_CUTMODE_CUT, gMono1Cut.runtime.user_mode);
}

/**
 * @brief Dört değer okunmalı, endo hesabı yapılmalı, ana sayfaya dönülmeli
 */
void test_touch_basma_endoOk_endoMode_readsValuesAndReturnsToMain(void) {
#if (0 != MONO1_CUT_EN_POLYPECTOMY) || (0 != MONO1_CUT_EN_PAPILLOTOMES)
// -- Test için hazırlık adımları ------------------------------
    gMono1Cut.runtime.user_mode = MONOPOLAR_CUTMODE_POLYPECTOMY;
    monopolar_modEtkinMi_ExpectAndReturn(&gMono1Cut, MONOPOLAR_CUTMODE_POLYPECTOMY, true);
    genx_getVarRetry_ExpectAndReturn(&gEndoCutKademe, "get S31_endo_ayar.CUT_KADEME.val", sizeof(gEndoCutKademe), GENX_SUCCESS);
    genx_getVarRetry_ExpectAndReturn(&gEndoCoagKademe, "get S31_endo_ayar.COAG_KADEME.val", sizeof(gEndoCoagKademe), GENX_SUCCESS);
    genx_getVarRetry_ExpectAndReturn(&gEndoCutSure, "get S31_endo_ayar.CUT_SURE.val", sizeof(gEndoCutSure), GENX_SUCCESS);
    genx_getVarRetry_ExpectAndReturn(&gEndoCoagSure, "get S31_endo_ayar.COAG_SURE.val", sizeof(gEndoCoagSure), GENX_SUCCESS);
    monopolar_endoHesap_Expect(&gMono1Cut);
    genx_setPage_ExpectAndReturn(UI_PAGE_MAIN, GENX_SUCCESS);
// -------------------------------------------------------------

    touch_basmaOlayi(S31__OK_BUTTON);

#endif /* (0 != MONO1_CUT_EN_POLYPECTOMY) || (0 != MONO1_CUT_EN_PAPILLOTOMES) */
}

/**
 * @brief PAPILLOTOMES modunda da değerler okunmalı
 */
void test_touch_basma_endoOk_papillotomesMode_returnsToMain(void) {
#if (0 != MONO1_CUT_EN_POLYPECTOMY) || (0 != MONO1_CUT_EN_PAPILLOTOMES)
// -- Test için hazırlık adımları ------------------------------
    gMono1Cut.runtime.user_mode = MONOPOLAR_CUTMODE_PAPILLOTOMES;
    monopolar_modEtkinMi_ExpectAndReturn(&gMono1Cut, MONOPOLAR_CUTMODE_PAPILLOTOMES, true);
    genx_getVarRetry_ExpectAndReturn(&gEndoCutKademe, "get S31_endo_ayar.CUT_KADEME.val", sizeof(gEndoCutKademe), GENX_SUCCESS);
    genx_getVarRetry_ExpectAndReturn(&gEndoCoagKademe, "get S31_endo_ayar.COAG_KADEME.val", sizeof(gEndoCoagKademe), GENX_SUCCESS);
    genx_getVarRetry_ExpectAndReturn(&gEndoCutSure, "get S31_endo_ayar.CUT_SURE.val", sizeof(gEndoCutSure), GENX_SUCCESS);
    genx_getVarRetry_ExpectAndReturn(&gEndoCoagSure, "get S31_endo_ayar.COAG_SURE.val", sizeof(gEndoCoagSure), GENX_SUCCESS);
    monopolar_endoHesap_Expect(&gMono1Cut);
    genx_setPage_ExpectAndReturn(UI_PAGE_MAIN, GENX_SUCCESS);
// -------------------------------------------------------------

    touch_basmaOlayi(S31__OK_BUTTON);

#endif /* (0 != MONO1_CUT_EN_POLYPECTOMY) || (0 != MONO1_CUT_EN_PAPILLOTOMES) */
}

/**
 * @brief Mod endo değilse hiçbir işlem yapılmamalı
 */
void test_touch_basma_endoOk_nonEndoMode_doesNothing(void) {

    gMono1Cut.runtime.user_mode = MONOPOLAR_CUTMODE_CUT;

    touch_basmaOlayi(S31__OK_BUTTON);
}

/**
 * @brief Endo modu kanalda kapalıysa hiçbir işlem yapılmamalı
 */
void test_touch_basma_endoOk_endoModeDisabled_doesNothing(void) {
// -- Test için hazırlık adımları ------------------------------
    gMono1Cut.runtime.user_mode = MONOPOLAR_CUTMODE_POLYPECTOMY;
    monopolar_modEtkinMi_ExpectAndReturn(&gMono1Cut, MONOPOLAR_CUTMODE_POLYPECTOMY, false);
// -------------------------------------------------------------

    touch_basmaOlayi(S31__OK_BUTTON);
}

/**
 * @brief Bipolar mod OK butonları: varsayılan mod komutu buffer'a sığmazsa ekrana yazılmamalı
 */
void test_touch_basma_bipolarModOkButtons_defaultModeCmdTooLong_sendNothing(void) {
// -- Test için hazırlık adımları ------------------------------
    Bipolar_Config_t cutCfg = gTestBipolarCutCfg;
    Bipolar_Config_t coagCfg = gTestBipolarCoagCfg;
    cutCfg.pModeGetCmd = gLongModeCmd;
    coagCfg.pModeGetCmd = gLongModeCmd;
    gBipolar1Cut.pCfg = &cutCfg;
    gBipolar1Coag.pCfg = &coagCfg;
// -------------------------------------------------------------

    genx_getVarRetry_ExpectAndReturn(&gBipolar1Cut.runtime.user_mode, gLongModeCmd, sizeof(gBipolar1Cut.runtime.user_mode), GENX_SUCCESS);
    bipolar_modKontrol_ExpectAndReturn(&gBipolar1Cut, true);
    touch_basmaOlayi(S12__OK_BUTTON);

    genx_getVarRetry_ExpectAndReturn(&gBipolar1Coag.runtime.user_mode, gLongModeCmd, sizeof(gBipolar1Coag.runtime.user_mode), GENX_SUCCESS);
    bipolar_modKontrol_ExpectAndReturn(&gBipolar1Coag, true);
    touch_basmaOlayi(S13__OK_BUTTON);

#if (0 != BIPOLAR2_CUT_MASK)
    gBipolar2Cut.pCfg = &cutCfg;
    genx_getVarRetry_ExpectAndReturn(&gBipolar2Cut.runtime.user_mode, gLongModeCmd, sizeof(gBipolar2Cut.runtime.user_mode), GENX_SUCCESS);
    bipolar_modKontrol_ExpectAndReturn(&gBipolar2Cut, true);
    touch_basmaOlayi(S16__OK_BUTTON);
#endif

#if (0 != BIPOLAR2_COAG_MASK)
    gBipolar2Coag.pCfg = &coagCfg;
    genx_getVarRetry_ExpectAndReturn(&gBipolar2Coag.runtime.user_mode, gLongModeCmd, sizeof(gBipolar2Coag.runtime.user_mode), GENX_SUCCESS);
    bipolar_modKontrol_ExpectAndReturn(&gBipolar2Coag, true);
    touch_basmaOlayi(S17__OK_BUTTON);
#endif
}

/* =========================================================================
 * touch_polGuncelle() testleri
 * ========================================================================= */

/**
 * @brief Tüm kanalların işlenmiş watt değerleri sırayla hesaplanmalı
 */
void test_touch_polGuncelle_allChannels_recalculatedInOrder(void) {
// -- Test için hazırlık adımları ------------------------------
    monopolar_polHesap_Expect(&gMono1Cut);
    monopolar_polHesap_Expect(&gMono1Coag);
    monopolar_polHesap_Expect(&gMono2Cut);
    monopolar_polHesap_Expect(&gMono2Coag);
    bipolar_polHesap_Expect(&gBipolar1Cut);
    bipolar_polHesap_Expect(&gBipolar1Coag);
#if (0 != BIPOLAR2_CUT_MASK)
    bipolar_polHesap_Expect(&gBipolar2Cut);
#endif
#if (0 != BIPOLAR2_COAG_MASK)
    bipolar_polHesap_Expect(&gBipolar2Coag);
#endif
// -------------------------------------------------------------

    touch_polGuncelle();
}

/* =========================================================================
 * touch_veriKayitOku() testleri
 * ========================================================================= */

/**
 * @brief Tüm kayıtlı değişkenler sırayla okunmalı, ilerleme yüzdesi yazılmalı, sonda açılış komutları gönderilmeli
 */
void test_touch_veriKayitOku_allSteps_readsInOrderAndReportsProgress(void) {
// -- Test için hazırlık adımları ------------------------------
    ignoreHelperCalls(NULL);

    for (uint8_t i = 0U; i < VAR_COUNT; i++) {

        nextion_getVarBlocking_ExpectAndReturn(gSaveSteps[i].pDst, gSaveSteps[i].pGetCmd, gSaveSteps[i].size, NEXTION_STATUS_OK);
        genx_sendNum_ExpectAndReturn(gNumBuff, sizeof(gNumBuff), "j0.val=", (int16_t)(((uint16_t)(i + 1U) * 100U) / VAR_COUNT), GENX_SUCCESS);
    }

    genx_sendCmd_ExpectAndReturn("S0_acilma.t1.txt=\"OK\"", GENX_SUCCESS);
    genx_delay_Expect(50U);
    genx_sendCmd_ExpectAndReturn("tsw 255,1", GENX_SUCCESS);
    genx_setPage_ExpectAndReturn(UI_PAGE_MAIN, GENX_SUCCESS);
    gVeriKayit = 1U;
// -------------------------------------------------------------

    touch_veriKayitOku();

    TEST_ASSERT_EQUAL(0U, gVeriKayit);
}

/**
 * @brief Okuma zaman aşımına uğrarsa başarılı olana kadar tekrar denenmeli
 */
void test_touch_veriKayitOku_readTimeouts_retriesUntilSuccess(void) {
// -- Test için hazırlık adımları ------------------------------
    gGetVarFailCount = 5U;
    nextion_getVarBlocking_StubWithCallback(cbNextionGetVarBlocking);
    ignoreHelperCalls(NULL);
    ignoreDisplayCalls();
    gVeriKayit = 1U;
// -------------------------------------------------------------

    touch_veriKayitOku();

    TEST_ASSERT_EQUAL_UINT32(0U, gGetVarFailCount);
    TEST_ASSERT_EQUAL(0U, gVeriKayit);
}

/**
 * @brief Geçersiz plate değeri SINGLE'a düzeltilmeli
 */
void test_touch_veriKayitOku_invalidPlate_fallsBackToSingle(void) {
// -- Test için hazırlık adımları ------------------------------
    gPlate = 7U;
    nextion_getVarBlocking_IgnoreAndReturn(NEXTION_STATUS_OK);
    ignoreHelperCalls(NULL);
    ignoreDisplayCalls();
// -------------------------------------------------------------

    touch_veriKayitOku();

    TEST_ASSERT_EQUAL_UINT32(PLATE_SINGLE, gPlate);
}

/**
 * @brief Geçerli DUAL plate değeri korunmalı
 */
void test_touch_veriKayitOku_validPlate_isKept(void) {
// -- Test için hazırlık adımları ------------------------------
    gPlate = PLATE_DUAL;
    nextion_getVarBlocking_IgnoreAndReturn(NEXTION_STATUS_OK);
    ignoreHelperCalls(NULL);
    ignoreDisplayCalls();
// -------------------------------------------------------------

    touch_veriKayitOku();

    TEST_ASSERT_EQUAL_UINT32(PLATE_DUAL, gPlate);
}

/**
 * @brief Kayıtlı ses seviyesi 4 veya altındaysa uygulanmalı
 */
void test_touch_veriKayitOku_validVolume_appliesLevel(void) {
// -- Test için hazırlık adımları ------------------------------
    gSesVeri = 2U;
    VOLUME_1_GPIO_Port->ODR |= VOLUME_1_Pin;
    VOLUME_2_GPIO_Port->ODR |= VOLUME_2_Pin;
    VOLUME_3_GPIO_Port->ODR |= VOLUME_3_Pin;
    VOLUME_4_GPIO_Port->ODR |= VOLUME_4_Pin;
    nextion_getVarBlocking_IgnoreAndReturn(NEXTION_STATUS_OK);
    ignoreHelperCalls(NULL);
    ignoreDisplayCalls();
// -------------------------------------------------------------

    touch_veriKayitOku();

    TEST_ASSERT_EQUAL(2U, gVolumeData);
    TEST_ASSERT_BITS_LOW(VOLUME_1_Pin, VOLUME_1_GPIO_Port->ODR);
    TEST_ASSERT_BITS_LOW(VOLUME_2_Pin, VOLUME_2_GPIO_Port->ODR);
    TEST_ASSERT_BITS_HIGH(VOLUME_3_Pin, VOLUME_3_GPIO_Port->ODR);
    TEST_ASSERT_BITS_HIGH(VOLUME_4_Pin, VOLUME_4_GPIO_Port->ODR);
}

/**
 * @brief Kayıtlı ses seviyesi 4'ten büyükse (bozuk veri) normalleştirilmeli
 */
void test_touch_veriKayitOku_invalidVolume_isIgnored(void) {
// -- Test için hazırlık adımları ------------------------------
    gSesVeri = 5U;
    VOLUME_1_GPIO_Port->ODR |= VOLUME_1_Pin;
    VOLUME_2_GPIO_Port->ODR |= VOLUME_2_Pin;
    VOLUME_3_GPIO_Port->ODR |= VOLUME_3_Pin;
    VOLUME_4_GPIO_Port->ODR |= VOLUME_4_Pin;
    nextion_getVarBlocking_IgnoreAndReturn(NEXTION_STATUS_OK);
    ignoreHelperCalls(NULL);
    ignoreDisplayCalls();
// -------------------------------------------------------------

    touch_veriKayitOku();

    TEST_ASSERT_EQUAL(4U, gVolumeData);
    TEST_ASSERT_BITS_HIGH(VOLUME_1_Pin, VOLUME_1_GPIO_Port->ODR);
    TEST_ASSERT_BITS_HIGH(VOLUME_2_Pin, VOLUME_2_GPIO_Port->ODR);
    TEST_ASSERT_BITS_HIGH(VOLUME_3_Pin, VOLUME_3_GPIO_Port->ODR);
    TEST_ASSERT_BITS_HIGH(VOLUME_4_Pin, VOLUME_4_GPIO_Port->ODR);
}

/**
 * @brief Kayıtlı bipolar COAG modu geçerliyse hand sahipliği uygulanmalı
 */
void test_touch_veriKayitOku_validHandMode_lastAppliedBecomesOwner(void) {
// -- Test için hazırlık adımları ------------------------------
    nextion_getVarBlocking_IgnoreAndReturn(NEXTION_STATUS_OK);
    ignoreHelperCalls(&gModeHand);
    ignoreDisplayCalls();
// -------------------------------------------------------------

    touch_veriKayitOku();

#if (0 != BIPOLAR2_COAG_MASK)
    TEST_ASSERT_EQUAL_PTR(&gBipolar2Coag, gBipolarHandSahibi);
#else
    TEST_ASSERT_EQUAL_PTR(&gBipolar1Coag, gBipolarHandSahibi);
#endif
}

/**
 * @brief Kayıtlı bipolar COAG watt değeri geçersizse hand sahipliği uygulanmamalı
 */
void test_touch_veriKayitOku_invalidWatt_noHandOwner(void) {
// -- Test için hazırlık adımları ------------------------------
    nextion_getVarBlocking_IgnoreAndReturn(NEXTION_STATUS_OK);
    ignoreHelperCalls(&gModeHand);
    ignoreDisplayCalls();
    gBipolar1Coag.runtime.user_watt = 0U;
#if (0 != BIPOLAR2_COAG_MASK)
    gBipolar2Coag.runtime.user_watt = 0U;
#endif
// -------------------------------------------------------------

    touch_veriKayitOku();

    TEST_ASSERT_NULL(gBipolarHandSahibi);
}

/**
 * @brief Mono1 CUT watt butonu: PAPILLOTOMES kayıtlı ama kanalda kapalıysa normal watt sayfası açılmalı
 */
void test_touch_basma_mono1CutWatt_papillotomesDisabled_opensWattPage(void) {
// -- Test için hazırlık adımları ------------------------------
    gMono1Cut.runtime.user_mode = MONOPOLAR_CUTMODE_PAPILLOTOMES;
    monopolar_modEtkinMi_ExpectAndReturn(&gMono1Cut, MONOPOLAR_CUTMODE_PAPILLOTOMES, false);
    genx_setPage_ExpectAndReturn(UI_PAGE_MONO1_CUT_WATT, GENX_SUCCESS);
// -------------------------------------------------------------

    touch_basmaOlayi(S1__MONO1_CUT_WATT_BUTTON);
}

/**
 * @brief Mono2 POLYPECTOMY kayıtlı ama kapalıysa normal watt sayfası açılmalı
 */
void test_touch_basma_mono2CutWatt_polypectomyDisabled_opensWattPage(void) {
// -- Test için hazırlık adımları ------------------------------
    gMono2Cut.runtime.user_mode = MONOPOLAR_CUTMODE_POLYPECTOMY;
    monopolar_modEtkinMi_ExpectAndReturn(&gMono2Cut, MONOPOLAR_CUTMODE_POLYPECTOMY, false);
    genx_setPage_ExpectAndReturn(UI_PAGE_MONO2_CUT_WATT, GENX_SUCCESS);
// -------------------------------------------------------------

    touch_basmaOlayi(S1__MONO2_CUT_WATT_BUTTON);
}

/**
 * @brief Mono2'nin endo sayfası yok, PAPILLOTOMES açıkken sayfa değiştirilmemeli
 */
void test_touch_basma_mono2CutWatt_papillotomesEnabled_doesNotChangePage(void) {
// -- Test için hazırlık adımları ------------------------------
    gMono2Cut.runtime.user_mode = MONOPOLAR_CUTMODE_PAPILLOTOMES;
    monopolar_modEtkinMi_ExpectAndReturn(&gMono2Cut, MONOPOLAR_CUTMODE_PAPILLOTOMES, true);
// -------------------------------------------------------------

    touch_basmaOlayi(S1__MONO2_CUT_WATT_BUTTON);
}

/**
 * @brief Mono2 CUT watt PAPILLOTOMES kayıtlı ama kapalıysa normal watt sayfası açılmalı
 */
void test_touch_basma_mono2CutWatt_papillotomesDisabled_opensWattPage(void) {
// -- Test için hazırlık adımları ------------------------------
    gMono2Cut.runtime.user_mode = MONOPOLAR_CUTMODE_PAPILLOTOMES;
    monopolar_modEtkinMi_ExpectAndReturn(&gMono2Cut, MONOPOLAR_CUTMODE_PAPILLOTOMES, false);
    genx_setPage_ExpectAndReturn(UI_PAGE_MONO2_CUT_WATT, GENX_SUCCESS);
// -------------------------------------------------------------

    touch_basmaOlayi(S1__MONO2_CUT_WATT_BUTTON);
}

/**
 * @brief Endo sayfası PAPILLOTOMES kayıtlı ama kanalda kapalıysa hiçbir işlem yapılmamalı
 */
void test_touch_basma_endoOk_papillotomesDisabled_doesNothing(void) {
// -- Test için hazırlık adımları ------------------------------
    gMono1Cut.runtime.user_mode = MONOPOLAR_CUTMODE_PAPILLOTOMES;
    monopolar_modEtkinMi_ExpectAndReturn(&gMono1Cut, MONOPOLAR_CUTMODE_PAPILLOTOMES, false);
// -------------------------------------------------------------

    touch_basmaOlayi(S31__OK_BUTTON);
}

/* =========================================================================
 * Bipolar watt ve mod sayfaları testleri
 * ========================================================================= */

/**
 * @brief Bipolar watt OK butonları kendi kanallarının değerini okumalı
 */
void test_touch_basma_bipolarWattOkButtons_readOwnChannel(void) {

    expectWattOkCalls(&gBipolar1Cut.runtime.user_watt, gTestBipolarCutCfg.pWattGetCmd, gTestBipolarCutCfg.pMainSetCmd);
    touch_basmaOlayi(S10__OK_BUTTON);

    expectWattOkCalls(&gBipolar1Coag.runtime.user_watt, gTestBipolarCoagCfg.pWattGetCmd, gTestBipolarCoagCfg.pMainSetCmd);
    touch_basmaOlayi(S11__OK_BUTTON);

#if (0 != BIPOLAR2_CUT_MASK)
    expectWattOkCalls(&gBipolar2Cut.runtime.user_watt, gTestBipolarCutCfg.pWattGetCmd, gTestBipolarCutCfg.pMainSetCmd);
    touch_basmaOlayi(S14__OK_BUTTON);
#endif

#if (0 != BIPOLAR2_COAG_MASK)
    expectWattOkCalls(&gBipolar2Coag.runtime.user_watt, gTestBipolarCoagCfg.pWattGetCmd, gTestBipolarCoagCfg.pMainSetCmd);
    touch_basmaOlayi(S15__OK_BUTTON);
#endif
}

/**
 * @brief Bipolar1 CUT geçerli mod ve watt ile ana sayfaya dönülmeli
 */
void test_touch_basma_bipolar1CutModOk_validMode_returnsToMain(void) {
// -- Test için hazırlık adımları ------------------------------
    gBipolar1Cut.runtime.user_mode = BIPOLAR_CUTMODE_CUTTING;
    gBipolar1Cut.runtime.user_watt = 100U;
    genx_getVarRetry_ExpectAndReturn(&gBipolar1Cut.runtime.user_mode, gTestBipolarCutCfg.pModeGetCmd, sizeof(gBipolar1Cut.runtime.user_mode), GENX_SUCCESS);
    bipolar_modKontrol_ExpectAndReturn(&gBipolar1Cut, false);
    bipolar_modBul_ExpectAndReturn(BIPOLAR_ISLEV_CUT, BIPOLAR_CUTMODE_CUTTING, &gModeStd);
    genx_setPage_ExpectAndReturn(UI_PAGE_MAIN, GENX_SUCCESS);
// -------------------------------------------------------------

    touch_basmaOlayi(S12__OK_BUTTON);
}

/**
 * @brief Bipolar1 CUT kapalı mod seçilmişse varsayılan mod yazılmalı, sayfa değişmemeli
 */
void test_touch_basma_bipolar1CutModOk_invalidMode_sendsDefaultMode(void) {
// -- Test için hazırlık adımları ------------------------------
    genx_getVarRetry_ExpectAndReturn(&gBipolar1Cut.runtime.user_mode, gTestBipolarCutCfg.pModeGetCmd, sizeof(gBipolar1Cut.runtime.user_mode), GENX_SUCCESS);
    bipolar_modKontrol_ExpectAndReturn(&gBipolar1Cut, true); // varsayılan atandı
    genx_sendNum_ExpectAndReturn(gNumBuff, sizeof(gNumBuff), "S12_b1_cut_mod.USER_MODE.val=", gBipolar1Cut.pCfg->varsayilan_mod, GENX_SUCCESS);
// -------------------------------------------------------------

    touch_basmaOlayi(S12__OK_BUTTON);
}

/**
 * @brief Bipolar1 COAG geçerli mod uygulanmalı ve ana sayfaya dönülmeli
 */
void test_touch_basma_bipolar1CoagModOk_validMode_appliesModeAndReturnsToMain(void) {
// -- Test için hazırlık adımları ------------------------------
    gBipolar1Coag.runtime.user_watt = 100U;
    bipolar_modBul_IgnoreAndReturn(&gModeStd);
    genx_getVarRetry_ExpectAndReturn(&gBipolar1Coag.runtime.user_mode, gTestBipolarCoagCfg.pModeGetCmd, sizeof(gBipolar1Coag.runtime.user_mode), GENX_SUCCESS);
    bipolar_modKontrol_ExpectAndReturn(&gBipolar1Coag, false);
    genx_setPage_ExpectAndReturn(UI_PAGE_MAIN, GENX_SUCCESS);
// -------------------------------------------------------------

    touch_basmaOlayi(S13__OK_BUTTON);

    TEST_ASSERT_NULL(gBipolarHandSahibi);
}

/**
 * @brief Bipolar1 COAG hand modu seçilirse kanal hand sahibi olmalı
 */
void test_touch_basma_bipolar1CoagModOk_handMode_becomesOwner(void) {
// -- Test için hazırlık adımları ------------------------------
    gBipolar1Coag.runtime.user_watt = 80U;
    bipolar_modBul_IgnoreAndReturn(&gModeHand);
    genx_getVarRetry_ExpectAndReturn(&gBipolar1Coag.runtime.user_mode, gTestBipolarCoagCfg.pModeGetCmd, sizeof(gBipolar1Coag.runtime.user_mode), GENX_SUCCESS);
    bipolar_modKontrol_ExpectAndReturn(&gBipolar1Coag, false);
    genx_setPage_ExpectAndReturn(UI_PAGE_MAIN, GENX_SUCCESS);
// -------------------------------------------------------------

    touch_basmaOlayi(S13__OK_BUTTON);

    TEST_ASSERT_EQUAL_PTR(&gBipolar1Coag, gBipolarHandSahibi);
}

/**
 * @brief Bipolar1 COAG kapalı mod seçilmişse varsayılan mod yazılmalı, sayfa değişmemeli
 */
void test_touch_basma_bipolar1CoagModOk_invalidMode_sendsDefaultMode(void) {
// -- Test için hazırlık adımları ------------------------------
    genx_getVarRetry_ExpectAndReturn(&gBipolar1Coag.runtime.user_mode, gTestBipolarCoagCfg.pModeGetCmd, sizeof(gBipolar1Coag.runtime.user_mode), GENX_SUCCESS);
    bipolar_modKontrol_ExpectAndReturn(&gBipolar1Coag, true); // varsayılan atandı
    genx_sendNum_ExpectAndReturn(gNumBuff, sizeof(gNumBuff), "S13_b1_cog_mod.USER_MODE.val=", (int16_t)BIPOLAR_STD_COAGMODE_STANDARD, GENX_SUCCESS);
// -------------------------------------------------------------

    touch_basmaOlayi(S13__OK_BUTTON);
}

/**
 * @brief Bipolar2 CUT geçerli mod ve watt ile ana sayfaya dönülmeli
 */
void test_touch_basma_bipolar2CutModOk_validMode_returnsToMain(void) {
#if (0 != BIPOLAR2_CUT_MASK)
// -- Test için hazırlık adımları ------------------------------
    gBipolar2Cut.runtime.user_mode = BIPOLAR_CUTMODE_SCISSORS;
    gBipolar2Cut.runtime.user_watt = 100U;
    genx_getVarRetry_ExpectAndReturn(&gBipolar2Cut.runtime.user_mode, gTestBipolarCutCfg.pModeGetCmd, sizeof(gBipolar2Cut.runtime.user_mode), GENX_SUCCESS);
    bipolar_modKontrol_ExpectAndReturn(&gBipolar2Cut, false); // ayarlanan zaten geçerli, varsayılan atanmadı
    bipolar_modBul_ExpectAndReturn(BIPOLAR_ISLEV_CUT, BIPOLAR_CUTMODE_SCISSORS, &gModeStd);
    genx_setPage_ExpectAndReturn(UI_PAGE_MAIN, GENX_SUCCESS);
// -------------------------------------------------------------

    touch_basmaOlayi(S16__OK_BUTTON);

#endif /* (0 != BIPOLAR2_CUT_MASK) */
}

/**
 * @brief Bipolar2 CUT kapalı mod seçilmişse varsayılan mod yazılmalı
 */
void test_touch_basma_bipolar2CutModOk_invalidMode_sendsDefaultMode(void) {
#if (0 != BIPOLAR2_CUT_MASK)
// -- Test için hazırlık adımları ------------------------------
    genx_getVarRetry_ExpectAndReturn(&gBipolar2Cut.runtime.user_mode, gTestBipolarCutCfg.pModeGetCmd, sizeof(gBipolar2Cut.runtime.user_mode), GENX_SUCCESS);
    bipolar_modKontrol_ExpectAndReturn(&gBipolar2Cut, true);
    genx_sendNum_ExpectAndReturn(gNumBuff, sizeof(gNumBuff), "S12_b1_cut_mod.USER_MODE.val=", (int16_t)BIPOLAR_CUTMODE_CUTTING, GENX_SUCCESS);
// -------------------------------------------------------------

    touch_basmaOlayi(S16__OK_BUTTON);

#endif /* (0 != BIPOLAR2_CUT_MASK) */
}

/**
 * @brief Bipolar2 COAG geçerli mod uygulanmalı ve ana sayfaya dönülmeli
 */
void test_touch_basma_bipolar2CoagModOk_validMode_returnsToMain(void) {
#if (0 != BIPOLAR2_COAG_MASK)
// -- Test için hazırlık adımları ------------------------------
    gBipolar2Coag.runtime.user_watt = 100U;
    bipolar_modBul_IgnoreAndReturn(&gModeStd);
    genx_getVarRetry_ExpectAndReturn(&gBipolar2Coag.runtime.user_mode, gTestBipolarCoagCfg.pModeGetCmd, sizeof(gBipolar2Coag.runtime.user_mode), GENX_SUCCESS);
    bipolar_modKontrol_ExpectAndReturn(&gBipolar2Coag, false);
    genx_setPage_ExpectAndReturn(UI_PAGE_MAIN, GENX_SUCCESS);
// -------------------------------------------------------------

    touch_basmaOlayi(S17__OK_BUTTON);

#endif /* (0 != BIPOLAR2_COAG_MASK) */
}

/**
 * @brief Bipolar2 COAG kapalı mod seçilmişse varsayılan mod yazılmalı
 */
void test_touch_basma_bipolar2CoagModOk_invalidMode_sendsDefaultMode(void) {
#if (0 != BIPOLAR2_COAG_MASK)
// -- Test için hazırlık adımları ------------------------------
    genx_getVarRetry_ExpectAndReturn(&gBipolar2Coag.runtime.user_mode, gTestBipolarCoagCfg.pModeGetCmd, sizeof(gBipolar2Coag.runtime.user_mode), GENX_SUCCESS);
    bipolar_modKontrol_ExpectAndReturn(&gBipolar2Coag, true);
    genx_sendNum_ExpectAndReturn(gNumBuff, sizeof(gNumBuff), "S13_b1_cog_mod.USER_MODE.val=", (int16_t)BIPOLAR_STD_COAGMODE_STANDARD, GENX_SUCCESS);
// -------------------------------------------------------------

    touch_basmaOlayi(S17__OK_BUTTON);

#endif /* (0 != BIPOLAR2_COAG_MASK) */
}

/* =========================================================================
 * Plate, program ve ses butonları testleri
 * ========================================================================= */

/**
 * @brief DUAL plate butonu plate'i DUAL yapmalı ve görselleri güncellemeli
 */
void test_touch_basma_dualPlateButton_setsDualAndUpdatesImages(void) {
// -- Test için hazırlık adımları ------------------------------
    genx_sendCmd_ExpectAndReturn("S18_plate_sec.p3.pic=111", GENX_SUCCESS);
    genx_sendCmd_ExpectAndReturn("S18_plate_sec.p5.pic=110", GENX_SUCCESS);
    genx_sendCmd_ExpectAndReturn("S18_plate_sec.p2.pic=103", GENX_SUCCESS);
    genx_sendCmd_ExpectAndReturn("S18_plate_sec.j2.val=0", GENX_SUCCESS);
// -------------------------------------------------------------

    touch_basmaOlayi(S18__DUALPLATE_BUTTON);

    TEST_ASSERT_EQUAL_UINT32(PLATE_DUAL, gPlate);
}

/**
 * @brief SINGLE plate butonu plate'i SINGLE yapmalı ve görselleri güncellemeli
 */
void test_touch_basma_singlePlateButton_setsSingleAndUpdatesImages(void) {
// -- Test için hazırlık adımları ------------------------------
    gPlate = PLATE_DUAL;
    genx_sendCmd_ExpectAndReturn("S18_plate_sec.p3.pic=110", GENX_SUCCESS);
    genx_sendCmd_ExpectAndReturn("S18_plate_sec.p5.pic=111", GENX_SUCCESS);
    genx_sendCmd_ExpectAndReturn("S18_plate_sec.p0.pic=102", GENX_SUCCESS);
    genx_sendCmd_ExpectAndReturn("S18_plate_sec.j0.val=0", GENX_SUCCESS);
// -------------------------------------------------------------

    touch_basmaOlayi(S18__SINGLEPLATE_BUTTON);

    TEST_ASSERT_EQUAL_UINT32(PLATE_SINGLE, gPlate);
}

/**
 * @brief Program OK butonu dokunmatiği kapatıp programın yeniden yüklenmesini istemeli
 */
void test_touch_basma_programOk_requestsProgramReload(void) {
// -- Test için hazırlık adımları ------------------------------
    genx_sendCmd_ExpectAndReturn("tsw 255,0", GENX_SUCCESS);
// -------------------------------------------------------------

    touch_basmaOlayi(S21__OK_BUTTON);

    TEST_ASSERT_EQUAL(1U, gVeriKayit);
}

/**
 * @brief Ses artırmada seviye 4'ün altındaysa seviye artmalı, röleler ve ekran güncellenmeli
 */
void test_touch_basma_volumeIncrease_belowMax_updatesLevel(void) {
// -- Test için hazırlık adımları ------------------------------
    gVolumeData = 2U;
    VOLUME_1_GPIO_Port->ODR |= VOLUME_1_Pin;
    VOLUME_2_GPIO_Port->ODR |= VOLUME_2_Pin;
    VOLUME_3_GPIO_Port->ODR |= VOLUME_3_Pin;
    VOLUME_4_GPIO_Port->ODR |= VOLUME_4_Pin;
    genx_sendNum_ExpectAndReturn(gNumBuff, sizeof(gNumBuff), "S25_ses_ayar.j0.val=", 75, GENX_SUCCESS);
// -------------------------------------------------------------

    touch_basmaOlayi(S25__INCREASE_BUTTON);

    TEST_ASSERT_EQUAL(3U, gVolumeData);
    TEST_ASSERT_EQUAL(1U, gMonopolarCutSes);
    TEST_ASSERT_BITS_LOW(VOLUME_1_Pin, VOLUME_1_GPIO_Port->ODR);
    TEST_ASSERT_BITS_LOW(VOLUME_2_Pin, VOLUME_2_GPIO_Port->ODR);
    TEST_ASSERT_BITS_LOW(VOLUME_3_Pin, VOLUME_3_GPIO_Port->ODR);
    TEST_ASSERT_BITS_HIGH(VOLUME_4_Pin, VOLUME_4_GPIO_Port->ODR);
}

/**
 * @brief Ses artırmada seviye 4'teyse hiçbir şey değişmemeli
 */
void test_touch_basma_volumeIncrease_atMax_doesNothing(void) {

    gVolumeData = 4U;

    touch_basmaOlayi(S25__INCREASE_BUTTON);

    TEST_ASSERT_EQUAL(4U, gVolumeData);
    TEST_ASSERT_EQUAL(0U, gMonopolarCutSes);
}

/**
 * @brief Ses azaltmada seviye 0'ın üstündeyse seviye azalmalı, röleler ve ekran güncellenmeli
 */
void test_touch_basma_volumeDecrease_aboveMin_updatesLevel(void) {
// -- Test için hazırlık adımları ------------------------------
    gVolumeData = 2U;
    VOLUME_1_GPIO_Port->ODR |= VOLUME_1_Pin;
    VOLUME_2_GPIO_Port->ODR |= VOLUME_2_Pin;
    VOLUME_3_GPIO_Port->ODR |= VOLUME_3_Pin;
    VOLUME_4_GPIO_Port->ODR |= VOLUME_4_Pin;
    genx_sendNum_ExpectAndReturn(gNumBuff, sizeof(gNumBuff), "S25_ses_ayar.j0.val=", 25, GENX_SUCCESS);
// -------------------------------------------------------------

    touch_basmaOlayi(S25__DECREASE_BUTTON);

    TEST_ASSERT_EQUAL(1U, gVolumeData);
    TEST_ASSERT_EQUAL(1U, gMonopolarCutSes);
    TEST_ASSERT_BITS_LOW(VOLUME_1_Pin, VOLUME_1_GPIO_Port->ODR);
    TEST_ASSERT_BITS_HIGH(VOLUME_2_Pin, VOLUME_2_GPIO_Port->ODR);
    TEST_ASSERT_BITS_HIGH(VOLUME_3_Pin, VOLUME_3_GPIO_Port->ODR);
    TEST_ASSERT_BITS_HIGH(VOLUME_4_Pin, VOLUME_4_GPIO_Port->ODR);
}

/**
 * @brief Ses azaltmada seviye 0'daysa hiçbir şey değişmemeli
 */
void test_touch_basma_volumeDecrease_atMin_doesNothing(void) {

    gVolumeData = 0U;

    touch_basmaOlayi(S25__DECREASE_BUTTON);

    TEST_ASSERT_EQUAL(0U, gVolumeData);
    TEST_ASSERT_EQUAL(0U, gMonopolarCutSes);
}

/**
 * @brief Ses seviyesine göre dört ses rölesi doğru ayarlanmalı
 */
void test_touch_sesUygula_levels_setRelaysCorrectly(void) {
// -- Test için hazırlık adımları ------------------------------
    VOLUME_1_GPIO_Port->ODR |= VOLUME_1_Pin;
    VOLUME_2_GPIO_Port->ODR |= VOLUME_2_Pin;
    VOLUME_3_GPIO_Port->ODR |= VOLUME_3_Pin;
    VOLUME_4_GPIO_Port->ODR |= VOLUME_4_Pin;
// -------------------------------------------------------------

    touch_sesUygula(0U);
    TEST_ASSERT_BITS_HIGH(VOLUME_1_Pin, VOLUME_1_GPIO_Port->ODR);
    TEST_ASSERT_BITS_HIGH(VOLUME_2_Pin, VOLUME_2_GPIO_Port->ODR);
    TEST_ASSERT_BITS_HIGH(VOLUME_3_Pin, VOLUME_3_GPIO_Port->ODR);
    TEST_ASSERT_BITS_HIGH(VOLUME_4_Pin, VOLUME_4_GPIO_Port->ODR);

    touch_sesUygula(2U);
    TEST_ASSERT_BITS_LOW(VOLUME_1_Pin, VOLUME_1_GPIO_Port->ODR);
    TEST_ASSERT_BITS_LOW(VOLUME_2_Pin, VOLUME_2_GPIO_Port->ODR);
    TEST_ASSERT_BITS_HIGH(VOLUME_3_Pin, VOLUME_3_GPIO_Port->ODR);
    TEST_ASSERT_BITS_HIGH(VOLUME_4_Pin, VOLUME_4_GPIO_Port->ODR);

    touch_sesUygula(4U);
    TEST_ASSERT_BITS_LOW(VOLUME_1_Pin, VOLUME_1_GPIO_Port->ODR);
    TEST_ASSERT_BITS_LOW(VOLUME_2_Pin, VOLUME_2_GPIO_Port->ODR);
    TEST_ASSERT_BITS_LOW(VOLUME_3_Pin, VOLUME_3_GPIO_Port->ODR);
    TEST_ASSERT_BITS_LOW(VOLUME_4_Pin, VOLUME_4_GPIO_Port->ODR);
}

/* =========================================================================
 * Hata sayfası testleri
 * ========================================================================= */

/**
 * @brief Alarm kapatılmalı, tüm hata bayrakları temizlenmeli, ana sayfaya dönülmeli
 */
void test_touch_basma_errorOk_clearsErrorsAndReturnsToMain(void) {
// -- Test için hazırlık adımları ------------------------------
    gAlarmPlate = ALARM_PLATE_ENABLE;
    gPedalError3 = 1U;
    gPlateError = 1U;
    gMono1Koruma = 1U;
    gMono2Koruma = 1U;
    gBipolarKoruma = 1U;
    gBiPwrKoruma = 1U;
    gMonoPwrKoruma = 1U;
    gPwrKoruma = 1U;
    genx_delay_Expect(50U);
    genx_setPage_ExpectAndReturn(UI_PAGE_MAIN, GENX_SUCCESS);
    genx_delay_Expect(100U);
    genx_sendCmd_ExpectAndReturn("tsw 255,1", GENX_SUCCESS);
// -------------------------------------------------------------

    touch_basmaOlayi(S29__OK_BUTTON);

    TEST_ASSERT_EQUAL(ALARM_PLATE_DISABLE, gAlarmPlateSeen);    // alarm_yonet() DISABLE ile çağrıldı
    TEST_ASSERT_EQUAL(ALARM_PLATE_DISABLE, gAlarmPlate);
    TEST_ASSERT_EQUAL(0U, gPedalError3);
    TEST_ASSERT_EQUAL(0U, gPlateError);
    TEST_ASSERT_EQUAL(0U, gMono1Koruma);
    TEST_ASSERT_EQUAL(0U, gMono2Koruma);
    TEST_ASSERT_EQUAL(0U, gBipolarKoruma);
    TEST_ASSERT_EQUAL(0U, gBiPwrKoruma);
    TEST_ASSERT_EQUAL(0U, gMonoPwrKoruma);
    TEST_ASSERT_EQUAL(0U, gPwrKoruma);
}



/* =========================================================================
 * touch_modDogrula() testleri
 * ========================================================================= */

/**
 * @brief Tüm kayıtlı modlar geçerliyse bu fonksiyon tarafından ekrana hiçbir şey yazılmamalı
 */
void test_touch_modDogrula_allModesValid_sendsNothing(void) {
// -- Test için hazırlık adımları ------------------------------
    monopolar_modKontrol_ExpectAndReturn(&gMono1Cut, false);
    monopolar_modKontrol_ExpectAndReturn(&gMono1Coag, false);
    monopolar_modKontrol_ExpectAndReturn(&gMono2Cut, false);
    monopolar_modKontrol_ExpectAndReturn(&gMono2Coag, false);
    bipolar_modKontrol_ExpectAndReturn(&gBipolar1Cut, false);
    bipolar_modKontrol_ExpectAndReturn(&gBipolar1Coag, false);
#if (0 != BIPOLAR2_CUT_MASK)
    bipolar_modKontrol_ExpectAndReturn(&gBipolar2Cut, false);
#endif
#if (0 != BIPOLAR2_COAG_MASK)
    bipolar_modKontrol_ExpectAndReturn(&gBipolar2Coag, false);
#endif
// -------------------------------------------------------------

    touch_modDogrula();
}

/**
 * @brief Geçersiz moda sahip her kanal için varsayılan mod ekrana yazılmalı
 */
void test_touch_modDogrula_allModesInvalid_sendsDefaultForEachChannel(void) {
// -- Test için hazırlık adımları ------------------------------
    monopolar_modKontrol_ExpectAndReturn(&gMono1Cut, true);
    genx_sendNum_ExpectAndReturn(gNumBuff, sizeof(gNumBuff), "S3_m1_cut_mod.USER_MODE.val=", gMono1Cut.pCfg->varsayilan_mod, GENX_SUCCESS);
    monopolar_modKontrol_ExpectAndReturn(&gMono1Coag, true);
    genx_sendNum_ExpectAndReturn(gNumBuff, sizeof(gNumBuff), "S5_m1_cog_mod.USER_MODE.val=", gMono1Coag.pCfg->varsayilan_mod, GENX_SUCCESS);
    monopolar_modKontrol_ExpectAndReturn(&gMono2Cut, true);
    genx_sendNum_ExpectAndReturn(gNumBuff, sizeof(gNumBuff), "S7_m2_cut_mod.USER_MODE.val=", gMono2Cut.pCfg->varsayilan_mod, GENX_SUCCESS);
    monopolar_modKontrol_ExpectAndReturn(&gMono2Coag, true);
    genx_sendNum_ExpectAndReturn(gNumBuff, sizeof(gNumBuff), "S9_m2_cog_mod.USER_MODE.val=", gMono2Coag.pCfg->varsayilan_mod, GENX_SUCCESS);
    bipolar_modKontrol_ExpectAndReturn(&gBipolar1Cut, true);
    genx_sendNum_ExpectAndReturn(gNumBuff, sizeof(gNumBuff), "S12_b1_cut_mod.USER_MODE.val=", gBipolar1Cut.pCfg->varsayilan_mod, GENX_SUCCESS);
    bipolar_modKontrol_ExpectAndReturn(&gBipolar1Coag, true);
    genx_sendNum_ExpectAndReturn(gNumBuff, sizeof(gNumBuff), "S13_b1_cog_mod.USER_MODE.val=", gBipolar1Coag.pCfg->varsayilan_mod, GENX_SUCCESS);
#if (0 != BIPOLAR2_CUT_MASK)
    bipolar_modKontrol_ExpectAndReturn(&gBipolar2Cut, true);
    genx_sendNum_ExpectAndReturn(gNumBuff, sizeof(gNumBuff), "S16_b2_cut_mod.USER_MODE.val=", gBipolar2Cut.pCfg->varsayilan_mod, GENX_SUCCESS);
#endif
#if (0 != BIPOLAR2_COAG_MASK)
    bipolar_modKontrol_ExpectAndReturn(&gBipolar2Coag, true);
    genx_sendNum_ExpectAndReturn(gNumBuff, sizeof(gNumBuff), "S17_b2_cog_mod.USER_MODE.val=", gBipolar2Coag.pCfg->varsayilan_mod, GENX_SUCCESS);
#endif
// -------------------------------------------------------------

    touch_modDogrula();
}

/* =========================================================================
 * touch_bipolarRoleUygula() testleri
 * ========================================================================= */

/**
 * @brief Aktif kanal yokken bayraklar ve röleler kapanmalı
 */
void test_touch_bipolarRoleUygula_noActiveChannel_clearsFlagsAndRelays(void) {
// -- Test için hazırlık adımları ------------------------------
    gBipolarHand = 1U;
    gLigasureStart = 1U;
    gBipolarAutoStop = 1U;
    HAND_RELAY_GPIO_Port->ODR |= HAND_RELAY_Pin;
    LIGASURE_R1_GPIO_Port->ODR |= LIGASURE_R1_Pin | LIGASURE_R2_Pin | LIGASURE_R3_Pin;
    // -------------------------------------------------------------

    touch_bipolarRoleUygula();

    TEST_ASSERT_EQUAL(0U, gBipolarHand);
    TEST_ASSERT_EQUAL(0U, gLigasureStart);
    TEST_ASSERT_EQUAL(0U, gBipolarAutoStop);
    TEST_ASSERT_BITS_LOW(HAND_RELAY_Pin, HAND_RELAY_GPIO_Port->ODR);
    TEST_ASSERT_BITS_LOW(LIGASURE_R1_Pin | LIGASURE_R2_Pin | LIGASURE_R3_Pin, LIGASURE_R1_GPIO_Port->ODR);
}

/**
 * @brief Ligature ve autostoplu hand sahibi varsa bayraklar ve röleler açılmalı
 */
void test_touch_bipolarRoleUygula_handOwnerLigature_setsFlagsAndRelays(void) {
// -- Test için hazırlık adımları ------------------------------
    gBipolarHandSahibi = &gBipolar1Coag;
    gBipolar1Coag.runtime.user_mode = BIPOLAR_SEAL_COAGMODE_LIGATION;
    bipolar_modBul_ExpectAndReturn(BIPOLAR_ISLEV_COAG, BIPOLAR_SEAL_COAGMODE_LIGATION, &gModeLigature);
// -------------------------------------------------------------

    touch_bipolarRoleUygula();

    TEST_ASSERT_EQUAL(1U, gBipolarHand);
    TEST_ASSERT_EQUAL(1U, gLigasureStart);
    TEST_ASSERT_EQUAL(1U, gBipolarAutoStop);
    TEST_ASSERT_BITS_HIGH(HAND_RELAY_Pin, HAND_RELAY_GPIO_Port->ODR);
    TEST_ASSERT_BITS_HIGH(LIGASURE_R1_Pin | LIGASURE_R2_Pin | LIGASURE_R3_Pin, LIGASURE_R1_GPIO_Port->ODR);
}

/**
 * @brief Hand sahibi varken mod bilgisi bulunamazsa yalnızca hand bayrağı ve rölesi açılmalı
 */
void test_touch_bipolarRoleUygula_handOwnerUnknownMode_setsOnlyHand(void) {
// -- Test için hazırlık adımları ------------------------------
    gBipolarHandSahibi = &gBipolar1Coag;
    gBipolar1Coag.runtime.user_mode = 42U;
    bipolar_modBul_ExpectAndReturn(BIPOLAR_ISLEV_COAG, 42U, NULL);
// -------------------------------------------------------------

    touch_bipolarRoleUygula();

    TEST_ASSERT_EQUAL(1U, gBipolarHand);
    TEST_ASSERT_EQUAL(0U, gLigasureStart);
    TEST_ASSERT_EQUAL(0U, gBipolarAutoStop);
    TEST_ASSERT_BITS_HIGH(HAND_RELAY_Pin, HAND_RELAY_GPIO_Port->ODR);
    TEST_ASSERT_BITS_LOW(LIGASURE_R1_Pin | LIGASURE_R2_Pin | LIGASURE_R3_Pin, LIGASURE_R1_GPIO_Port->ODR);
}

/**
 * @brief Seçili Bipolar1 pedalının modu okunmalı, hand röleleri kapalı kalmalı
 */
void test_touch_bipolarRoleUygula_bipolar1Pedal_usesBipolar1Coag(void) {
// -- Test için hazırlık adımları ------------------------------
    gSeciliPedal = PEDAL_BIPOLAR1;
    gBipolar1Coag.runtime.user_mode = BIPOLAR_STD_COAGMODE_STOP;
    bipolar_modBul_ExpectAndReturn(BIPOLAR_ISLEV_COAG, BIPOLAR_STD_COAGMODE_STOP, &gModeLigature);
// -------------------------------------------------------------

    touch_bipolarRoleUygula();

    TEST_ASSERT_EQUAL(0U, gBipolarHand);
    TEST_ASSERT_EQUAL(1U, gLigasureStart);
    TEST_ASSERT_EQUAL(1U, gBipolarAutoStop);
    TEST_ASSERT_BITS_LOW(HAND_RELAY_Pin, HAND_RELAY_GPIO_Port->ODR);
}

/**
 * @brief Hand sahibi, seçili pedala göre öncelikli olmalı
 */
void test_touch_bipolarRoleUygula_handOwnerAndPedal_ownerWins(void) {
// -- Test için hazırlık adımları ------------------------------
    gBipolarHandSahibi = &gBipolar1Coag;
    gSeciliPedal = PEDAL_BIPOLAR1;
    gBipolar1Coag.runtime.user_mode = BIPOLAR_STD_COAGMODE_START;
    bipolar_modBul_ExpectAndReturn(BIPOLAR_ISLEV_COAG, BIPOLAR_STD_COAGMODE_START, &gModeHand);
// -------------------------------------------------------------

    touch_bipolarRoleUygula();

    TEST_ASSERT_EQUAL(1U, gBipolarHand);
}

/**
 * @brief Seçili Bipolar2 pedalının modu Bipolar2 COAG kanalından okunmalı
 */
void test_touch_bipolarRoleUygula_bipolar2Pedal_usesBipolar2Coag(void) {
#if (0 != BIPOLAR2_COAG_MASK)
// -- Test için hazırlık adımları ------------------------------
    gSeciliPedal = PEDAL_BIPOLAR2;
    gBipolar2Coag.runtime.user_mode = BIPOLAR_SEAL_COAGMODE_SEALSURE;
    bipolar_modBul_ExpectAndReturn(BIPOLAR_ISLEV_COAG, BIPOLAR_SEAL_COAGMODE_SEALSURE, &gModeStd);
// -------------------------------------------------------------

    touch_bipolarRoleUygula();

    TEST_ASSERT_EQUAL(0U, gBipolarHand);
    TEST_ASSERT_EQUAL(0U, gLigasureStart);

#endif /* (0 != BIPOLAR2_COAG_MASK) */
}

/* =========================================================================
 * touch_bipolarCoagModUygula() testleri
 * ========================================================================= */

/**
 * @brief NULL kanal hiçbir işlem yapmamalı
 */
void test_touch_bipolarCoagModUygula_nullHandle_doesNothing(void) {

    touch_bipolarCoagModUygula(NULL);
}

/**
 * @brief Mod bilgisi bulunamazsa durum değişmemeli
 */
void test_touch_bipolarCoagModUygula_unknownMode_keepsState(void) {
// -- Test için hazırlık adımları ------------------------------
    gAutoStop2 = 1U;
    gBipolar1Coag.runtime.user_mode = 42U;
    bipolar_modBul_ExpectAndReturn(BIPOLAR_ISLEV_COAG, 42U, NULL);
// -------------------------------------------------------------

    touch_bipolarCoagModUygula(&gBipolar1Coag);

    TEST_ASSERT_EQUAL(1U, gAutoStop2);
    TEST_ASSERT_NULL(gBipolarHandSahibi);
}

/**
 * @brief Hand modu kanalı hand sahibi yapmalı, pedal seçimi kapanmalı
 */
void test_touch_bipolarCoagModUygula_handMode_becomesOwnerAndClosesPedals(void) {
// -- Test için hazırlık adımları ------------------------------
    gAutoStop2 = 1U;
    gSeciliPedal = PEDAL_MONO1;
    bipolar_modBul_IgnoreAndReturn(&gModeHand);
    genx_sendCmd_ExpectAndReturn("S1_anasayfa.p4.pic=6", GENX_SUCCESS);
// -------------------------------------------------------------

    touch_bipolarCoagModUygula(&gBipolar1Coag);

    TEST_ASSERT_EQUAL_PTR(&gBipolar1Coag, gBipolarHandSahibi);
    TEST_ASSERT_EQUAL_INT(PEDAL_NONE, gSeciliPedal);
    TEST_ASSERT_EQUAL(0U, gAutoStop2);
    TEST_ASSERT_EQUAL(1U, gBipolarHand);
}

/**
 * @brief Pedal modu, hand sahibi olan kanalın sahipliğini bırakmasını sağlamalı
 */
void test_touch_bipolarCoagModUygula_pedalMode_ownerReleasesHand(void) {
// -- Test için hazırlık adımları ------------------------------
    gBipolarHandSahibi = &gBipolar1Coag;
    gSeciliPedal = PEDAL_BIPOLAR1;
    HAND_RELAY_GPIO_Port->ODR |= HAND_RELAY_Pin;
    bipolar_modBul_IgnoreAndReturn(&gModeStd);
// -------------------------------------------------------------

    touch_bipolarCoagModUygula(&gBipolar1Coag);

    TEST_ASSERT_NULL(gBipolarHandSahibi);
    TEST_ASSERT_EQUAL(0U, gBipolarHand);
    TEST_ASSERT_BITS_LOW(HAND_RELAY_Pin, HAND_RELAY_GPIO_Port->ODR);
}

/**
 * @brief Pedal modundaki kanal, hand sahibi olmayan kanalın sahipliğine dokunmamalı
 */
void test_touch_bipolarCoagModUygula_pedalMode_nonOwnerKeepsOwner(void) {
// -- Test için hazırlık adımları ------------------------------
    gBipolarHandSahibi = &gBipolar1Coag;
    bipolar_modBul_IgnoreAndReturn(&gModeStd);
// -------------------------------------------------------------

    touch_bipolarCoagModUygula(&gBipolar1Cut);

    TEST_ASSERT_EQUAL_PTR(&gBipolar1Coag, gBipolarHandSahibi);
}

/* =========================================================================
 * touch_bipolarSayfaDonus() testleri
 * ========================================================================= */

/**
 * @brief NULL kanal hiçbir işlem yapmamalı
 */
void test_touch_bipolarSayfaDonus_nullHandle_doesNothing(void) {

    touch_bipolarSayfaDonus(NULL);
}

/**
 * @brief Mod bilgisi bulunamazsa sayfa değişmemeli
 */
void test_touch_bipolarSayfaDonus_unknownMode_staysOnPage(void) {

    gBipolar1Coag.runtime.user_mode = 42U;
    bipolar_modBul_ExpectAndReturn(BIPOLAR_ISLEV_COAG, 42U, NULL);

    touch_bipolarSayfaDonus(&gBipolar1Coag);
}

/**
 * @brief Watt 0 ve modun sınırından büyükse sayfa değişmemeli, 1 ve sınırda değişmeli
 */
void test_touch_bipolarSayfaDonus_wattBoundaries(void) {
// -- Test için hazırlık adımları ------------------------------
    gBipolar1Coag.runtime.user_mode = BIPOLAR_STD_COAGMODE_STANDARD;
// -------------------------------------------------------------

    gBipolar1Coag.runtime.user_watt = 0U;
    bipolar_modBul_ExpectAndReturn(BIPOLAR_ISLEV_COAG, BIPOLAR_STD_COAGMODE_STANDARD, &gModeStd);
    touch_bipolarSayfaDonus(&gBipolar1Coag);

    gBipolar1Coag.runtime.user_watt = gModeStd.max_watt + 1U;
    bipolar_modBul_ExpectAndReturn(BIPOLAR_ISLEV_COAG, BIPOLAR_STD_COAGMODE_STANDARD, &gModeStd);
    touch_bipolarSayfaDonus(&gBipolar1Coag);

    gBipolar1Coag.runtime.user_watt = 1U;
    bipolar_modBul_ExpectAndReturn(BIPOLAR_ISLEV_COAG, BIPOLAR_STD_COAGMODE_STANDARD, &gModeStd);
    genx_setPage_ExpectAndReturn(UI_PAGE_MAIN, GENX_SUCCESS);
    touch_bipolarSayfaDonus(&gBipolar1Coag);

    gBipolar1Coag.runtime.user_watt = gModeStd.max_watt;
    bipolar_modBul_ExpectAndReturn(BIPOLAR_ISLEV_COAG, BIPOLAR_STD_COAGMODE_STANDARD, &gModeStd);
    genx_setPage_ExpectAndReturn(UI_PAGE_MAIN, GENX_SUCCESS);
    touch_bipolarSayfaDonus(&gBipolar1Coag);
}

/* =========================================================================
 * touch_bipolarWattKontrol() testleri
 * ========================================================================= */

/**
 * @brief NULL kanal geçersiz sayılmalı
 */
void test_touch_bipolarWattKontrol_nullHandle_returnsFalse(void) {

    TEST_ASSERT_FALSE(touch_bipolarWattKontrol(NULL));
}

/**
 * @brief Mod bilgisi bulunamazsa geçersiz sayılmalı
 */
void test_touch_bipolarWattKontrol_unknownMode_returnsFalse(void) {

    gBipolar1Coag.runtime.user_mode = 42U;
    bipolar_modBul_ExpectAndReturn(BIPOLAR_ISLEV_COAG, 42U, NULL);

    TEST_ASSERT_FALSE(touch_bipolarWattKontrol(&gBipolar1Coag));
}

/**
 * @brief Watt yalnızca 1 ile modun sınırı arasında geçerli olmalı
 */
void test_touch_bipolarWattKontrol_wattBoundaries(void) {
// -- Test için hazırlık adımları ------------------------------
    gBipolar1Coag.runtime.user_mode = BIPOLAR_STD_COAGMODE_STANDARD;
// -------------------------------------------------------------

    gBipolar1Coag.runtime.user_watt = 0U;
    bipolar_modBul_ExpectAndReturn(BIPOLAR_ISLEV_COAG, BIPOLAR_STD_COAGMODE_STANDARD, &gModeStd);
    TEST_ASSERT_FALSE(touch_bipolarWattKontrol(&gBipolar1Coag));

    gBipolar1Coag.runtime.user_watt = 1U;
    bipolar_modBul_ExpectAndReturn(BIPOLAR_ISLEV_COAG, BIPOLAR_STD_COAGMODE_STANDARD, &gModeStd);
    TEST_ASSERT_TRUE(touch_bipolarWattKontrol(&gBipolar1Coag));

    gBipolar1Coag.runtime.user_watt = gModeStd.max_watt;
    bipolar_modBul_ExpectAndReturn(BIPOLAR_ISLEV_COAG, BIPOLAR_STD_COAGMODE_STANDARD, &gModeStd);
    TEST_ASSERT_TRUE(touch_bipolarWattKontrol(&gBipolar1Coag));

    gBipolar1Coag.runtime.user_watt = gModeStd.max_watt + 1U;
    bipolar_modBul_ExpectAndReturn(BIPOLAR_ISLEV_COAG, BIPOLAR_STD_COAGMODE_STANDARD, &gModeStd);
    TEST_ASSERT_FALSE(touch_bipolarWattKontrol(&gBipolar1Coag));
}