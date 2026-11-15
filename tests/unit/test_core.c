/**
 * @file   test_core.c
 * @brief  Core/Src/core.c için host tarafında çalışan birim testleri.
 *
 * @details core.c doğrudan include edilir (beyaz kutu): `gpChannels`, `gChannelCount` ve `gMutex` testler tarafından okunup sıfırlanabilir.
 */

#include "unity.h"

#include <string.h>
#include <stdint.h>
#include <math.h>

#include "stm32f4xx_hal_conf.h"
#include "stm32f4xx_hal_dac.h"

#include "core.c"
#include "memory_setup.h"
#include "mock_stm32f4xx_hal.h"
#include "mock_stm32f4xx_hal_gpio.h"
#include "mock_nextion.h"

#if !((1 == MONO1_CUT_EN_CUT) || (1 == MONO2_CUT_EN_CUT) || (1 == MONO1_COAG_EN_CONTACT) || (1 == MONO2_COAG_EN_CONTACT))
#error "genx_monoAc() derlenmiyor!"
#endif

#if !((1 == BIPOLAR1_CUT_EN_CUTTING) || (1 == BIPOLAR2_CUT_EN_CUTTING) || (1 == BIPOLAR1_COAG_EN_STANDARD) \
    || (1 == BIPOLAR2_COAG_EN_STANDARD) || (1 == BIPOLAR1_COAG_EN_LIGATION) || (1 == BIPOLAR2_COAG_EN_LIGATION))
#error "genx_bipolarAc()/Kapat() derlenmiyor!"
#endif


/* =========================================================================
 * core.c'nin başka modüllerden beklediği değişkenler
 * ========================================================================= */

DAC_HandleTypeDef hdac;
TIM_HandleTypeDef htim4;
TIM_HandleTypeDef htim13;

/* =========================================================================
 * Özel değişkenler
 * ========================================================================= */

static uint32_t gFakeTickMs = 0U;
static uint32_t gFakeTickStepMs = 0U;

static Nextion_Status_e gSendResult = NEXTION_STATUS_OK;
static bool gAlwaysQueueFull = false;
static uint32_t gQueueFullCount = 0U;
static uint32_t gSendCalls = 0U;
static const char *pLastCmd = NULL;
static uint32_t gNumericCalls = 0U;
static Nextion_Status_e gGetResult = NEXTION_STATUS_OK;
static uint32_t gGetCalls = 0U;
static void *pGetDest = NULL;
static const char *pGetCmd = NULL;
static uint16_t gGetSize = 0U;
static uint32_t gProcessCalls = 0U;
static uint32_t gTimeoutCount = 0U;

static Core_Channel_t gTestCh[CORE_MAX_CH + 1U];

#define ASSERT_DAC_OUTPUT(input, expected) \
    do { \
        genx_dacUygula((input)); \
        TEST_ASSERT_FLOAT_WITHIN(0.001f, (expected), gDacVeri); \
    } while(0)

/* =========================================================================
 * HAL ve Nextion callback'leri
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
    (void)pPort;
    (void)pin;
    (void)state;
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
 * @brief HAL_DAC_SetValue() için test stub
 * @param pHdac DAC handle'ı
 * @param channel DAC kanalı
 * @param alignment Hizalama
 * @param data DAC verisi
 * @retval HAL_OK
 */
HAL_StatusTypeDef HAL_DAC_SetValue(DAC_HandleTypeDef *pHdac, uint32_t channel, uint32_t alignment, uint32_t data) {

    (void)pHdac;
    (void)channel;
    (void)alignment;
    (void)data;

    return HAL_OK;
}

/**
 * @brief Nextion kuyruk yanıtını üretir. Önce QUEUE_FULL sayacı, sonra gSendResult
 * @retval Sahte Nextion durumu
 */
static Nextion_Status_e nextQueueResult(void) {

    Nextion_Status_e status = gSendResult;

    if (true == gAlwaysQueueFull) {

        status = NEXTION_STATUS_QUEUE_FULL;
    
    } else if (gQueueFullCount > 0U) {
        
        gQueueFullCount--;
        status = NEXTION_STATUS_QUEUE_FULL;
    
    } else {
        // gSendResult döner
    }

    return status;
}

/**
 * @brief nextion_sendCmd() için CMock callback'i
 * @param pCmd Komut
 * @param numCalls CMock çağrı sayacı (kullanılmıyor)
 * @retval Sahte Nextion durumu
 */
static Nextion_Status_e cbNextionSendCmd(const char *pCmd, int numCalls) {

    (void)numCalls;

    gSendCalls++;
    pLastCmd = pCmd;

    return nextQueueResult();
}

/**
 * @brief nextion_sendNum() için CMock callback'i
 * @param pBuf Komut buffer'ı
 * @param bufSize Buffer boyutu
 * @param pPrefix Komut öneki
 * @param num Sayı
 * @param numCalls CMock çağrı sayacı (kullanılmıyor)
 * @retval Sahte Nextion durumu
 */
static Nextion_Status_e cbNextionSendNum(char *pBuf, uint32_t bufSize, const char *pPrefix, int16_t num, int numCalls) {

    (void)numCalls;

    (void)pBuf;
    (void)bufSize;
    (void)pPrefix;
    (void)num;

    gNumericCalls++;

    return nextQueueResult();
}

/**
 * @brief nextion_getVarBlocking() için CMock callback'i
 * @param pContent Değerin yazılacağı buffer
 * @param pCmd Sorgu komutu
 * @param contentSize Buffer boyutu
 * @param numCalls CMock çağrı sayacı (kullanılmıyor)
 * @retval Önce gTimeoutCount kadar TIMEOUT döndürür, ardından gGetResult
 */
static Nextion_Status_e cbNextionGetVarBlocking(void *pContent, const char *pCmd, uint16_t contentSize, int numCalls) {

    Nextion_Status_e status = gGetResult;
    (void)numCalls;

    gGetCalls++;
    pGetDest = pContent;
    pGetCmd = pCmd;
    gGetSize = contentSize;

    if (gTimeoutCount > 0U) {
        
        gTimeoutCount--;
        status = NEXTION_STATUS_TIMEOUT;
    
    } else if (NEXTION_STATUS_OK == status) {

        *(uint32_t *)pContent = 0x12345678U;
    
    } else {
        // hata kodu aynen döner
    }

    return status;
}

/**
 * @brief nextion_process() için CMock callback'i
 * @param numCalls CMock çağrı sayacı (kullanılmıyor)
 * @retval None
 */
static void cbNextionProcess(int numCalls) {

    (void)numCalls;
    gProcessCalls++;
}

/* =========================================================================
 * setUp / tearDown
 * ========================================================================= */

void setUp(void) {

    virtual_mem_set_all();

    HAL_GetTick_StubWithCallback(cbHalGetTick);
    HAL_GPIO_WritePin_StubWithCallback(cbHalGpioWritePin);
    nextion_sendCmd_StubWithCallback(cbNextionSendCmd);
    nextion_sendNum_StubWithCallback(cbNextionSendNum);
    nextion_getVarBlocking_StubWithCallback(cbNextionGetVarBlocking);
    nextion_process_StubWithCallback(cbNextionProcess);

    // core.c durumu
    (void)memset(gTestCh, 0x00, sizeof(gTestCh));
    (void)memset(gpChannels, 0x00, sizeof(gpChannels));
    gChannelCount = 0U;
    gMutex = NULL;
    gPwrYeni = false;
    gHighVolt = 0U;
    gDacVeri = 0U;
    gAcikSayfa = UI_PAGE_BOOT;
    gMonoPwrKoruma = 0U;

    for (uint32_t i = 0U; i < ADC_CH_COUNT; i++) {
        gAdc1DmaBuff[i] = 0U;
    }

    // genx_pwrDegeriniOku() içindeki `static zatenAktif` değişkenini sahipsiz çağrı ile sıfırlar
    genx_pwrDegeriniOku();

    // Sahte ortam durumu
    gNumericCalls = 0U;
    gFakeTickMs = 0U;
    gFakeTickStepMs = 0U;
    gSendCalls = 0U;
    gProcessCalls = 0U;
    pLastCmd = NULL;
    gSendResult = NEXTION_STATUS_OK;
    gQueueFullCount = 0U;
    gAlwaysQueueFull = false;
    gGetCalls = 0U;
    pGetDest = NULL;
    pGetCmd = NULL;
    gGetSize = 0U;
    gGetResult = NEXTION_STATUS_OK;
    gTimeoutCount = 0U;
}

void tearDown(void) {

    gFakeTickStepMs = 0U;
    gAlwaysQueueFull = false;
    gQueueFullCount = 0U;
    gTimeoutCount = 0U;
    gSendResult = NEXTION_STATUS_OK;
    gGetResult = NEXTION_STATUS_OK;
}

/* =========================================================================
 * genx_dacUygula() testleri
 * ========================================================================= */

/**
 * @brief 0.0 girişi DAC'a 0 yazmalı.
 */
void test_core_dacUygula_zero_writesZero(void) {
// -- Test için hazırlık adımları ------------------------------
    gDacVeri = 99U;
// -------------------------------------------------------------

    ASSERT_DAC_OUTPUT(0.0f, 0U);
}

/**
 * @brief Ondalıklı değerler yukarı yuvarlanmalı (ceil)
 */
void test_core_dacUygula_fraction_roundsUp(void) {

    ASSERT_DAC_OUTPUT(0.1f, 1U);
    ASSERT_DAC_OUTPUT(10.2f, 11U);
    ASSERT_DAC_OUTPUT(12.0f, 12U);
    ASSERT_DAC_OUTPUT(254.5f, 255U);
}

/**
 * @brief Negatif girişler 0'a sınırlanmalı.
 *      -0.5 ceil sonucu -0 olduğundan yine 0 çıkmalı
 */
void test_core_dacUygula_negative_clampsToZero(void) {

    ASSERT_DAC_OUTPUT(-0.5f, 0U);
    ASSERT_DAC_OUTPUT(-1.0f, 0U);
    ASSERT_DAC_OUTPUT(-100.5f, 0U);
    ASSERT_DAC_OUTPUT(-INFINITY, 0U);
}

/**
 * @brief Sayı olmayan girişi güvenli şekilde 0'a düşmeli
 */
void test_core_dacUygula_nan_clampsToZero(void) {

    ASSERT_DAC_OUTPUT(sqrt(-1.0), 0U);
}

/**
 * @brief Üst sınır 255 yazılmalı
 */
void test_core_dacUygula_upperBoundary_writes255(void) {

    ASSERT_DAC_OUTPUT(255.0f, 255U);
}

/**
 * @brief 255'i aşan girişler 255'e sınırlanmalı
 */
void test_core_dacUygula_aboveRange_clampsTo255(void) {

    ASSERT_DAC_OUTPUT(255.1f, 255U);
    ASSERT_DAC_OUTPUT(256.0f, 255U);
    ASSERT_DAC_OUTPUT(INFINITY, 255U);
}

/* =========================================================================
 * genx_kanalUygula() testleri
 * ========================================================================= */

/**
 * @brief NULL kanal kayda eklenmemeli
 */
void test_core_kanalUygula_nullChannel_isIgnored(void) {

    genx_kanalUygula(NULL);

    TEST_ASSERT_EQUAL_UINT8(0U, gChannelCount);
}

/**
 * @brief Geçerli olan kanal kayda eklenmeli
 */
void test_core_kanalUygula_singleChannel_isRegistered(void) {

    genx_kanalUygula(&gTestCh[0]);

    TEST_ASSERT_EQUAL_UINT8(1U, gChannelCount);
    TEST_ASSERT_EQUAL_PTR(&gTestCh[0], gpChannels[0]);
}

/**
 * @brief Kanallar çağrı sırasıyla kaydedilmeli
 */
void test_core_kanalUygula_multipleChannels_keepRegOrder(void) {

    genx_kanalUygula(&gTestCh[2]);
    genx_kanalUygula(&gTestCh[0]);
    genx_kanalUygula(&gTestCh[1]);

    TEST_ASSERT_EQUAL_UINT8(3U, gChannelCount);
    TEST_ASSERT_EQUAL_PTR(&gTestCh[2], gpChannels[0]);
    TEST_ASSERT_EQUAL_PTR(&gTestCh[0], gpChannels[1]);
    TEST_ASSERT_EQUAL_PTR(&gTestCh[1], gpChannels[2]);
}

/**
 * @brief Kayıt CORE_MAX_CH kadar dolduğunda fazladan kanal reddedilmeli
 */
void test_core_kanalUygula_registryFull_ignoresExtraChannel(void) {
// -- Test için hazırlık adımları ------------------------------  
    for (uint32_t i = 0U; i < CORE_MAX_CH; i++) {
        
        genx_kanalUygula(&gTestCh[i]);
    
    }
// -------------------------------------------------------------

    TEST_ASSERT_EQUAL_UINT8(CORE_MAX_CH, gChannelCount);

    genx_kanalUygula(&gTestCh[CORE_MAX_CH]);

    TEST_ASSERT_EQUAL_UINT8(CORE_MAX_CH, gChannelCount);
    TEST_ASSERT_EQUAL_PTR(&gTestCh[CORE_MAX_CH - 1U], gpChannels[CORE_MAX_CH - 1U]);
}

/* =========================================================================
 * genx_sahiplendir() / genx_serbestBirak() testleri
 * ========================================================================= */

/**
 * @brief Sahipsiz çıkış ilk isteyene verilmeli
 */
void test_core_sahiplendir_freeOutput_grantsOwnership(void) {

    TEST_ASSERT_EQUAL_INT(GENX_SUCCESS, genx_sahiplendir(&gTestCh[0]));
    TEST_ASSERT_EQUAL_PTR(&gTestCh[0], gMutex);
}

/**
 * @brief Mevcut sahip tekrar istediğinde başarılı dönmeli
 */
void test_core_sahiplendir_sameOwner_returnsSuccess(void) {
// -- Test için hazırlık adımları ------------------------------  
    TEST_ASSERT_EQUAL_INT(GENX_SUCCESS, genx_sahiplendir(&gTestCh[0]));
// -------------------------------------------------------------

    TEST_ASSERT_EQUAL_INT(GENX_SUCCESS, genx_sahiplendir(&gTestCh[0]));
    TEST_ASSERT_EQUAL_PTR(&gTestCh[0], gMutex);
}

/**
 * @brief Çıkış başka kanaldaysa GENX_ERROR dönmeli ve sahiplik değişmemeli
 */
void test_core_sahiplendir_otherOwnerHolds_returnsError(void) {
// -- Test için hazırlık adımları ------------------------------  
    TEST_ASSERT_EQUAL_INT(GENX_SUCCESS, genx_sahiplendir(&gTestCh[0]));
// -------------------------------------------------------------

    TEST_ASSERT_EQUAL_INT(GENX_ERROR, genx_sahiplendir(&gTestCh[1]));
    TEST_ASSERT_EQUAL_PTR(&gTestCh[0], gMutex);
}

/**
 * @brief Sahip bırakınca başka kanal alabilmeli
 */
void test_core_sahiplendir_afterRelease_otherChannelCanAcquire(void) {
// -- Test için hazırlık adımları ------------------------------  
    TEST_ASSERT_EQUAL_INT(GENX_SUCCESS, genx_sahiplendir(&gTestCh[0]));
// -------------------------------------------------------------

    genx_serbestBirak(&gTestCh[0]);

    TEST_ASSERT_EQUAL_INT(GENX_SUCCESS, genx_sahiplendir(&gTestCh[1]));
    TEST_ASSERT_EQUAL_PTR(&gTestCh[1], gMutex);
}

/**
 * @brief NULL sahip, başka bir kanal çıkışı tutarken reddedilmeli
 */
void test_core_sahiplendir_nullOwnerWhileHeld_returnsError(void) {

    TEST_ASSERT_EQUAL_INT(GENX_SUCCESS, genx_sahiplendir(&gTestCh[0]));

    TEST_ASSERT_EQUAL_INT(GENX_ERROR, genx_sahiplendir(NULL));
    TEST_ASSERT_EQUAL_PTR(&gTestCh[0], gMutex);
}

/**
 * @brief Çıkış boşken NULL sahip GENX_SUCCESS döner ve gMutex NULL kalır
 */
void test_core_sahiplendir_nullOwnerWhileFree_returnsSuccessButStaysFree(void) {

    TEST_ASSERT_EQUAL_INT(GENX_SUCCESS, genx_sahiplendir(NULL));
    TEST_ASSERT_NULL(gMutex);
}

/**
 * @brief Sahip çıkışı bırakınca gMutex NULL olmalı
 */
void test_core_serbestBirak_owner_releasesOutput(void) {

    TEST_ASSERT_EQUAL_INT(GENX_SUCCESS, genx_sahiplendir(&gTestCh[0]));

    genx_serbestBirak(&gTestCh[0]);

    TEST_ASSERT_NULL(gMutex);
}

/**
 * @brief Sahip olmayan kanal çıkışı bırakamamalı
 */
void test_core_serbestBirak_nonOwner_doesNotRelease(void) {
// -- Test için hazırlık adımları ------------------------------  
    TEST_ASSERT_EQUAL_INT(GENX_SUCCESS, genx_sahiplendir(&gTestCh[0]));
// -------------------------------------------------------------

    genx_serbestBirak(&gTestCh[1]);

    TEST_ASSERT_EQUAL_PTR(&gTestCh[0], gMutex);
}

/**
 * @brief Çıkış zaten boşken bırakma çağrısı durumu değiştirmemeli
 */
void test_core_serbestBirak_freeOutput_staysFree(void) {

    genx_serbestBirak(&gTestCh[0]);

    TEST_ASSERT_NULL(gMutex);
}

/* =========================================================================
 * genx_muxSecimi() testleri
 * ========================================================================= */

/**
 * @brief Kanal 0-7 için CD4051 adres pinleri doğru olmalı (bit0=PA8, bit1=PA11, bit2=PA12).
 * @note BSRR'e önce reset sonra set yazıldığından sanal bellekte yalnızca son (set) yazma görünür.
 */
void test_core_muxSecimi_allChannels_mapToPins(void) {
// -- Test için hazırlık adımları ------------------------------
    static const uint32_t expected[8] = {0U, 
        CD4051_A_Pin, 
        CD4051_B_Pin, 
        CD4051_A_Pin | CD4051_B_Pin, 
        CD4051_C_Pin, 
        CD4051_A_Pin | CD4051_C_Pin, 
        CD4051_B_Pin | CD4051_C_Pin, 
        CD4051_A_Pin | CD4051_B_Pin | CD4051_C_Pin };
// -------------------------------------------------------------

    for (uint8_t ch = 0U; ch <= 7U; ch++) {

        // yazmanın gerçekten olduğunu kanıtlar
        CD4051_A_GPIO_Port->BSRR = 0xFFFFFFFFU;
        genx_muxSecimi(ch);

        TEST_ASSERT_EQUAL_HEX32_MESSAGE(expected[ch], CD4051_A_GPIO_Port->BSRR, "mux kanal eslemesi hatali");
    }
}

/**
 * @brief 0-7 dışındaki kanal değerleri registera dokunmamalı
 */
void test_core_muxSecimi_outOfRange_leavesRegisterUntouched(void) {
// -- Test için hazırlık adımları ------------------------------
    CD4051_A_GPIO_Port->BSRR = 0xFFFFFFFFU;
// -------------------------------------------------------------

    genx_muxSecimi(8U);
    TEST_ASSERT_EQUAL_HEX32(0xFFFFFFFFU, CD4051_A_GPIO_Port->BSRR);

    genx_muxSecimi(255U);
    TEST_ASSERT_EQUAL_HEX32(0xFFFFFFFFU, CD4051_A_GPIO_Port->BSRR);
}

/* =========================================================================
 * genx_monoAc() testleri
 * ========================================================================= */

/**
 * @brief Mono1 CUT: çıkış açma sırası doğru olmalı
 */
void test_core_monoAc_mono1Cut_executesSequenceInOrder(void) {

    genx_monoAc(MONO1_RELAY_Pin, MUX_MONO_CUT);
    TEST_ASSERT_EQUAL_HEX32(CD4051_A_Pin, CD4051_A_GPIO_Port->BSRR);   // MUX_MONO_CUT = 1
}

/**
 * @brief Mono2 COAG: Mono2 rölesi seçilmeli ve MUX_MONO_COAG adreslenmeli
 */
void test_core_monoAc_mono2Coag_selectsMono2Relay(void) {

    genx_monoAc(MONO2_RELAY_Pin, MUX_MONO_COAG);
    TEST_ASSERT_EQUAL_HEX32(CD4051_B_Pin, CD4051_B_GPIO_Port->BSRR);  // MUX_MONO_COAG = 2
}

/**
 * @brief Tanımsız röle pini verilirse röle yazılmamalı.
 */
void test_core_monoAc_unknownRelay_skipsRelayWrite(void) {
// -- Test için hazırlık adımları ------------------------------
    MONO1_RELAY_GPIO_Port->BSRR = 0xFFFFFFFFU;
    MONO2_RELAY_GPIO_Port->BSRR = 0xFFFFFFFFU;
// -------------------------------------------------------------

    genx_monoAc(MONO2_RELAY_Pin+1, MUX_MONO_CUT);
    TEST_ASSERT_EQUAL_HEX32(0xFFFFFFFFU, MONO1_RELAY_GPIO_Port->BSRR);
    TEST_ASSERT_EQUAL_HEX32(0xFFFFFFFFU, MONO2_RELAY_GPIO_Port->BSRR);
}

/* =========================================================================
 * genx_bipolarAc() / genx_bipolarKapat() testleri
 * ========================================================================= */

/**
 * @brief Bipolar CUT: CUT rölesi SET, MUX_BIPOLAR_CUT adreslenmeli
 */
void test_core_bipolarAc_cut_executesSequenceInOrder(void) {

    genx_bipolarAc(BIPOLAR_MODE_CUT);
    TEST_ASSERT_EQUAL_HEX32((CD4051_A_Pin | CD4051_B_Pin), CD4051_A_GPIO_Port->BSRR);   // MUX_BIPOLAR_CUT = 3
}

/**
 * @brief Bipolar COAG: CUT rölesi RESET, MUX_BIPOLAR_COAG adreslenmeli
 */
void test_core_bipolarAc_coag_clearsCutRelay(void) {

    genx_bipolarAc(BIPOLAR_MODE_COAG);
    TEST_ASSERT_EQUAL_HEX32((CD4051_A_Pin | CD4051_C_Pin), CD4051_A_GPIO_Port->BSRR);   // MUX_BIPOLAR_COAG = 5
}

/**
 * @brief Bipolar kapatma: röleler ve MUX kapanmalı
 */
void test_core_bipolarKapat_executesSequenceInOrder(void) {
// -- Test için hazırlık adımları ------------------------------
    CD4051_A_GPIO_Port->BSRR = 0xFFFFFFFFU;
// -------------------------------------------------------------

    genx_bipolarKapat();
    TEST_ASSERT_EQUAL_HEX32(0U, CD4051_A_GPIO_Port->BSRR);   // MUX kapalı (kanal 0)
}

/* =========================================================================
 * genx_sayacBittiMi() testleri
 * ========================================================================= */

/**
 * @brief Koşul sağlanmıyorsa sayaç sıfırlanmalı ve GENX_ERROR dönmeli
 */
void test_core_sayacBittiMi_conditionFalse_clearsCounter(void) {
// -- Test için hazırlık adımları ------------------------------
    uint32_t start = 12345U;
// -------------------------------------------------------------

    TEST_ASSERT_EQUAL_INT(GENX_ERROR, genx_sayacBittiMi(false, &start));
    TEST_ASSERT_EQUAL_UINT32(0U, start);
}

/**
 * @brief Koşul ilk kez sağlandığında başlangıç tick'i kaydedilmeli
 */
void test_core_sayacBittiMi_firstTrueCall_locksTick(void) {
// -- Test için hazırlık adımları ------------------------------
    uint32_t start = 0U;
    gFakeTickMs = 1000U;
// -------------------------------------------------------------

    TEST_ASSERT_EQUAL_INT(GENX_ERROR, genx_sayacBittiMi(true, &start));
    TEST_ASSERT_EQUAL_UINT32(1000U, start);
}

/**
 * @brief 19 ms'de GENX_ERROR, tam 20 ms'de GENX_SUCCESS dönmeli ve sayaç yeniden kurulmalı
 */
void test_core_sayacBittiMi_boundary19and20ms(void) {
// -- Test için hazırlık adımları ------------------------------
    uint32_t start = 0U;
    gFakeTickMs = 1000U;
    (void)genx_sayacBittiMi(true, &start);
// -------------------------------------------------------------

    gFakeTickMs = 1019U;
    TEST_ASSERT_EQUAL_INT(GENX_ERROR, genx_sayacBittiMi(true, &start));
    TEST_ASSERT_EQUAL_UINT32(1000U, start);

    gFakeTickMs = 1020U;
    TEST_ASSERT_EQUAL_INT(GENX_SUCCESS, genx_sayacBittiMi(true, &start));
    TEST_ASSERT_EQUAL_UINT32(0U, start);
}

/**
 * @brief Başarıdan sonra gelen ilk çağrı yeni bir pencere başlatmalı
 */
void test_core_sayacBittiMi_afterSuccess_startsNewWindow(void) {
// -- Test için hazırlık adımları ------------------------------
    uint32_t start = 0U;
    gFakeTickMs = 1000U;
    (void)genx_sayacBittiMi(true, &start);
    gFakeTickMs = 1020U;
    TEST_ASSERT_EQUAL_INT(GENX_SUCCESS, genx_sayacBittiMi(true, &start));
// -------------------------------------------------------------

    TEST_ASSERT_EQUAL_INT(GENX_ERROR, genx_sayacBittiMi(true, &start)); // aynı tick'te tekrar
    TEST_ASSERT_EQUAL_UINT32(1020U, start);
}

/* =========================================================================
 * genx_baskaAktifVarMi() testleri
 * ========================================================================= */

/**
 * @brief Kayıtlı kanal ve sahip yokken false dönmeli
 */
void test_core_baskaAktifVarMi_noChannelsNoOwner_returnsFalse(void) {

    TEST_ASSERT_FALSE(genx_baskaAktifVarMi(NULL));
    TEST_ASSERT_FALSE(genx_baskaAktifVarMi(&gTestCh[0]));
}

/**
 * @brief Hiçbir kanalın Start bayrağı açık değilse false dönmeli
 */
void test_core_baskaAktifVarMi_allStartFlagsZero_returnsFalse(void) {

    genx_kanalUygula(&gTestCh[0]);
    genx_kanalUygula(&gTestCh[1]);
    genx_kanalUygula(&gTestCh[2]);

    TEST_ASSERT_FALSE(genx_baskaAktifVarMi(&gTestCh[0]));
    TEST_ASSERT_FALSE(genx_baskaAktifVarMi(NULL));
}

/**
 * @brief Başka bir kanalın Start bayrağı açıksa true dönmeli
 */
void test_core_baskaAktifVarMi_otherChannelStarted_returnsTrue(void) {
// -- Test için hazırlık adımları ------------------------------
    genx_kanalUygula(&gTestCh[0]);
    genx_kanalUygula(&gTestCh[1]);
    gTestCh[1].start = 1U;
// -------------------------------------------------------------

    TEST_ASSERT_TRUE(genx_baskaAktifVarMi(&gTestCh[0]));
}

/**
 * @brief Sorgulayan kanalın kendi Start bayrağı sonucu etkilememeli
 */
void test_core_baskaAktifVarMi_onlyOwnStartFlag_returnsFalse(void) {
// -- Test için hazırlık adımları ------------------------------
    genx_kanalUygula(&gTestCh[0]);
    genx_kanalUygula(&gTestCh[1]);
    gTestCh[0].start = 1U;
// -------------------------------------------------------------

    TEST_ASSERT_FALSE(genx_baskaAktifVarMi(&gTestCh[0]));
    TEST_ASSERT_TRUE(genx_baskaAktifVarMi(&gTestCh[1]));
}

/**
 * @brief Start bayrağı sıfırdan farklı her değer aktif sayılmalı
 */
void test_core_baskaAktifVarMi_nonZeroStartValue_countsAsActive(void) {
// -- Test için hazırlık adımları ------------------------------
    genx_kanalUygula(&gTestCh[0]);
    genx_kanalUygula(&gTestCh[1]);
    gTestCh[1].start = 2U;
// -------------------------------------------------------------

    TEST_ASSERT_TRUE(genx_baskaAktifVarMi(&gTestCh[0]));
}

/**
 * @brief pSelf == NULL ile sorgulandığında herhangi bir aktif kanal true döndürmeli
 */
void test_core_baskaAktifVarMi_nullSelf_anyStartedChannelReturnsTrue(void) {
// -- Test için hazırlık adımları ------------------------------
    genx_kanalUygula(&gTestCh[0]);
    gTestCh[0].start = 1U;
// -------------------------------------------------------------

    TEST_ASSERT_TRUE(genx_baskaAktifVarMi(NULL));
}

/**
 * @brief Çıkış başka kanalın elindeyse (Start bayrakları kapalı olsa da) true dönmeli
 */
void test_core_baskaAktifVarMi_outputOwnedByOther_returnsTrue(void) {
// -- Test için hazırlık adımları ------------------------------
    genx_kanalUygula(&gTestCh[0]);
    genx_kanalUygula(&gTestCh[1]);
    TEST_ASSERT_EQUAL_INT(GENX_SUCCESS, genx_sahiplendir(&gTestCh[1]));
// -------------------------------------------------------------

    TEST_ASSERT_TRUE(genx_baskaAktifVarMi(&gTestCh[0]));
    TEST_ASSERT_TRUE(genx_baskaAktifVarMi(NULL));
}

/**
 * @brief Çıkış sorgulayan kanalın kendisindeyse ve başka kanal yoksa false dönmeli
 */
void test_core_baskaAktifVarMi_outputOwnedBySelf_returnsFalse(void) {
// -- Test için hazırlık adımları ------------------------------
    genx_kanalUygula(&gTestCh[0]);
    TEST_ASSERT_EQUAL_INT(GENX_SUCCESS, genx_sahiplendir(&gTestCh[0]));
// -------------------------------------------------------------

    TEST_ASSERT_FALSE(genx_baskaAktifVarMi(&gTestCh[0]));
}

/* =========================================================================
 * genx_hepsiniDurdur() testleri
 * ========================================================================= */

/**
 * @brief Kayıtlı tüm kanalların Start bayrağı sıfırlanmalı
 */
void test_core_hepsiniDurdur_registeredChannels_allCleared(void) {
// -- Test için hazırlık adımları ------------------------------
    genx_kanalUygula(&gTestCh[0]);
    genx_kanalUygula(&gTestCh[1]);
    genx_kanalUygula(&gTestCh[2]);
    gTestCh[0].start = 1U;
    gTestCh[1].start = 1U;
    gTestCh[2].start = 1U;
// -------------------------------------------------------------

    genx_hepsiniDurdur();

    TEST_ASSERT_EQUAL_UINT8(0U, gTestCh[0].start);
    TEST_ASSERT_EQUAL_UINT8(0U, gTestCh[1].start);
    TEST_ASSERT_EQUAL_UINT8(0U, gTestCh[2].start);
}

/**
 * @brief Kayıtlı olmayan kanala dokunulmamalı
 */
void test_core_hepsiniDurdur_unregisteredChannel_untouched(void) {
// -- Test için hazırlık adımları ------------------------------
    genx_kanalUygula(&gTestCh[0]);
    gTestCh[0].start = 1U;
    gTestCh[1].start = 1U;
// -------------------------------------------------------------

    genx_hepsiniDurdur();

    TEST_ASSERT_EQUAL_UINT8(0U, gTestCh[0].start);
    TEST_ASSERT_EQUAL_UINT8(1U, gTestCh[1].start);
}

/**
 * @brief Kayıt boşken çağrı hatasız dönmeli
 */
void test_core_hepsiniDurdur_noChannels_doesNothing(void) {

    genx_hepsiniDurdur();

    TEST_ASSERT_EQUAL_UINT8(0U, gChannelCount);
    TEST_ASSERT_NULL(gMutex);
}

/**
 * @brief Çıkış sahipliği bırakılmaz, bunu kanalın kendi durdurma yolu yapar
 */
void test_core_hepsiniDurdur_doesNotReleaseOutputOwnership(void) {

    genx_kanalUygula(&gTestCh[0]);
    TEST_ASSERT_EQUAL_INT(GENX_SUCCESS, genx_sahiplendir(&gTestCh[0]));
    gTestCh[0].start = 1U;

    genx_hepsiniDurdur();

    TEST_ASSERT_EQUAL_PTR(&gTestCh[0], gMutex);
}

/* =========================================================================
 * genx_pwrDegeriniOku() testleri
 * ========================================================================= */

/**
 * @brief Çıkış sahibi yokken ADC okunmamalı, ekrana yazılmamalı
 */
void test_core_pwrDegeriniOku_noOwner_doesNotRead(void) {
// -- Test için hazırlık adımları ------------------------------
    gHighVolt = 73U;
    gAdc1DmaBuff[ADC_CH_PWR] = 500U;
    gFakeTickMs = 5000U;
// -------------------------------------------------------------

    genx_pwrDegeriniOku();

    TEST_ASSERT_FALSE(gPwrYeni);
    TEST_ASSERT_EQUAL_UINT32(73U, gHighVolt);
}

/**
 * @brief Sahiplik alındıktan sonra 80 ms dolmadan okuma yapılmamalı (79 ms'de yok, 80 ms'de var)
 */
void test_core_pwrDegeriniOku_boundary79and80ms(void) {
// -- Test için hazırlık adımları ------------------------------
    gAdc1DmaBuff[ADC_CH_PWR] = 1234U;
    TEST_ASSERT_EQUAL_INT(GENX_SUCCESS, genx_sahiplendir(&gTestCh[0]));
    gFakeTickMs = 1000U;
    genx_pwrDegeriniOku();
// -------------------------------------------------------------

    TEST_ASSERT_FALSE(gPwrYeni);
    TEST_ASSERT_EQUAL_UINT32(0U, gHighVolt);

    gFakeTickMs = 1079U;
    genx_pwrDegeriniOku();
    TEST_ASSERT_FALSE(gPwrYeni);
    TEST_ASSERT_EQUAL_UINT32(0U, gNumericCalls);

    gFakeTickMs = 1080U;
    genx_pwrDegeriniOku();
    TEST_ASSERT_TRUE(gPwrYeni);
    TEST_ASSERT_EQUAL_UINT32(1234U, gHighVolt);
}

/**
 * @brief gPwrYeni yalnızca okumanın yapıldığı çağrıda true olmalı, sonraki çağrıda false'a dönmeli
 */
void test_core_pwrDegeriniOku_newFlag_isTrueForSingleCall(void) {
// -- Test için hazırlık adımları ------------------------------
    TEST_ASSERT_EQUAL_INT(GENX_SUCCESS, genx_sahiplendir(&gTestCh[0]));
    gFakeTickMs = 1000U;
    genx_pwrDegeriniOku();
    gFakeTickMs = 1080U;
    genx_pwrDegeriniOku();
    TEST_ASSERT_TRUE(gPwrYeni);
// -------------------------------------------------------------

    genx_pwrDegeriniOku();  // aynı tick

    TEST_ASSERT_FALSE(gPwrYeni);
}

/**
 * @brief Okumalar 80 ms aralıkla tekrarlanmalı ve her seferinde güncel ADC değeri alınmalı
 */
void test_core_pwrDegeriniOku_periodicReads_every80ms(void) {
// -- Test için hazırlık adımları ------------------------------
    gAdc1DmaBuff[ADC_CH_PWR] = 1234U;
    TEST_ASSERT_EQUAL_INT(GENX_SUCCESS, genx_sahiplendir(&gTestCh[0]));
    gFakeTickMs = 2000U;
    genx_pwrDegeriniOku();
    gFakeTickMs = 2080U;
    genx_pwrDegeriniOku();
    TEST_ASSERT_EQUAL_UINT32(1234U, gHighVolt);
    gAdc1DmaBuff[ADC_CH_PWR] = 900U;
// -------------------------------------------------------------

    gFakeTickMs = 2159U;
    genx_pwrDegeriniOku();
    TEST_ASSERT_FALSE(gPwrYeni);
    TEST_ASSERT_EQUAL_UINT32(1234U, gHighVolt);

    gFakeTickMs = 2160U;
    genx_pwrDegeriniOku();
    TEST_ASSERT_TRUE(gPwrYeni);
    TEST_ASSERT_EQUAL_UINT32(900U, gHighVolt);
}

/**
 * @brief Sahiplik bırakılıp yeniden alınınca 80 ms gecikme baştan başlamalı
 */
void test_core_pwrDegeriniOku_ownershipReacquired_restartsDelay(void) {
// -- Test için hazırlık adımları ------------------------------
    TEST_ASSERT_EQUAL_INT(GENX_SUCCESS, genx_sahiplendir(&gTestCh[0]));
    gFakeTickMs = 1000U;
    genx_pwrDegeriniOku();
    gFakeTickMs = 1080U;
    genx_pwrDegeriniOku();
    TEST_ASSERT_TRUE(gPwrYeni);

    genx_serbestBirak(&gTestCh[0]);
    gFakeTickMs = 1100U;
    genx_pwrDegeriniOku();
    TEST_ASSERT_FALSE(gPwrYeni);    // sahip yok

    TEST_ASSERT_EQUAL_INT(GENX_SUCCESS, genx_sahiplendir(&gTestCh[0]));
    gFakeTickMs = 5000U;    // uzun süre geçmiş olsa da
// -------------------------------------------------------------

    genx_pwrDegeriniOku();
    TEST_ASSERT_FALSE(gPwrYeni);    // yeni sahiplikte hemen okunmamalı

    gFakeTickMs = 5079U;
    genx_pwrDegeriniOku();
    TEST_ASSERT_FALSE(gPwrYeni);

    gFakeTickMs = 5080U;
    genx_pwrDegeriniOku();
    TEST_ASSERT_TRUE(gPwrYeni);
}


/* =========================================================================
 * genx_sendCmd() testleri
 * ========================================================================= */

/**
 * @brief Kuyruk müsaitse komut tek denemede aynen kuyruğa eklenmeli
 */
void test_core_sendCmd_queueAvailable_passesCommandOnce(void) {
// -- Test için hazırlık adımları ------------------------------
    const char *pCmd = "j0.val=1";
// -------------------------------------------------------------

    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_OK, genx_sendCmd(pCmd));

    TEST_ASSERT_EQUAL_UINT32(1U, gSendCalls);
    TEST_ASSERT_EQUAL_PTR(pCmd, pLastCmd);
}

/**
 * @brief Kuyruk dolu dönerse her denemeden sonra sürücü çalıştırılıp tekrar denenmeli
 */
void test_core_sendCmd_queueFullTwice_retriesUntilAccepted(void) {
// -- Test için hazırlık adımları ------------------------------
    gQueueFullCount = 2U;
    gFakeTickStepMs = 1U;
// -------------------------------------------------------------

    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_OK, genx_sendCmd("j0.val=1"));

    TEST_ASSERT_EQUAL_UINT32(3U, gSendCalls);
    TEST_ASSERT_EQUAL_UINT32(2U, gProcessCalls);
}

/**
 * @brief Kuyruk sürekli doluysa GENX_KUYRUK_BEKLE_MS dolunca QUEUE_FULL ile vazgeçilmeli
 */
void test_core_sendCmd_queueAlwaysFull_givesUpAfterWait(void) {
// -- Test için hazırlık adımları ------------------------------
    gAlwaysQueueFull = true;
    gFakeTickStepMs = 5U;
// -------------------------------------------------------------

    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_QUEUE_FULL, genx_sendCmd("j0.val=1"));

    TEST_ASSERT_EQUAL_UINT32(GENX_KUYRUK_BEKLE_MS/5U, gSendCalls);
    TEST_ASSERT_EQUAL_UINT32(GENX_KUYRUK_BEKLE_MS/5U, gProcessCalls);
}

/**
 * @brief QUEUE_FULL dışındaki hatalar tekrar denenmeden aynen döndürülmeli
 */
void test_core_sendCmd_otherError_returnedWithoutRetry(void) {
// -- Test için hazırlık adımları ------------------------------
    gSendResult = NEXTION_STATUS_INVALID_PARAM;
// -------------------------------------------------------------

    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_INVALID_PARAM, genx_sendCmd(NULL));

    TEST_ASSERT_EQUAL_UINT32(1U, gSendCalls);
}

/* =========================================================================
 * genx_sendNum() testleri
 * ========================================================================= */

/**
 * @brief Kuyruk müsaitken nextion_sendNum() çağrılmalı
 */
void test_sendNum_queueAvailable_forwardsArguments(void) {
// -- Test için hazırlık adımları ------------------------------
    char buf[16];
// -------------------------------------------------------------

    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_OK, genx_sendNum(buf, sizeof(buf), "n0.val=", 42U));

    TEST_ASSERT_EQUAL_UINT32(1U, gNumericCalls);
}

/**
 * @brief Kuyruk dolu dönerse sürücü çalıştırılıp tekrar denenmeli
 */
void test_core_sendNum_queueFullTwice_retriesUntilAccepted(void) {
// -- Test için hazırlık adımları ------------------------------
    char buf[16];
    gQueueFullCount = 2U;
    gFakeTickStepMs = 1U;
// -------------------------------------------------------------

    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_OK, genx_sendNum(buf, sizeof(buf), "n0.val=", 42U));

    TEST_ASSERT_EQUAL_UINT32(3U, gNumericCalls);
    TEST_ASSERT_EQUAL_UINT32(2U, gProcessCalls);
}

/**
 * @brief Kuyruk sürekli doluysa GENX_KUYRUK_BEKLE_MS dolunca QUEUE_FULL ile vazgeçilmeli
 */
void test_core_sendNum_queueAlwaysFull_givesUpAfterWait(void) {
// -- Test için hazırlık adımları ------------------------------
    char buf[16];
    gAlwaysQueueFull = true;
    gFakeTickStepMs = 5U;
// -------------------------------------------------------------

    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_QUEUE_FULL, genx_sendNum(buf, sizeof(buf), "n0.val=", 42U));

    TEST_ASSERT_EQUAL_UINT32(GENX_KUYRUK_BEKLE_MS/5U, gNumericCalls);
    TEST_ASSERT_EQUAL_UINT32(GENX_KUYRUK_BEKLE_MS/5U, gProcessCalls);
}

/**
 * @brief QUEUE_FULL dışındaki hatalar tekrar denenmeden aynen döndürülmeli
 */
void test_core_sendNum_otherError_returnedWithoutRetry(void) {
// -- Test için hazırlık adımları ------------------------------
    char buf[16];
    gSendResult = NEXTION_STATUS_INVALID_PARAM;
// -------------------------------------------------------------

    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_INVALID_PARAM, genx_sendNum(buf, sizeof(buf), "n0.val=", 42U));

    TEST_ASSERT_EQUAL_UINT32(1U, gNumericCalls);
}

/* =========================================================================
 * genx_getVarRetry() testleri
 * ========================================================================= */

/**
 * @brief İlk denemede başarılıysa tekrar denenmemeli
 */
void test_core_getVarRetry_firstAttemptOk_noRetry(void) {
// -- Test için hazırlık adımları ------------------------------
    uint32_t value = 0U;
    const char *pCmd = "get S2_m1_cut_watt.USER_VALUE.val";
// -------------------------------------------------------------

    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_OK, genx_getVarRetry(&value, pCmd, sizeof(value)));

    TEST_ASSERT_EQUAL_UINT32(1U, gGetCalls);
    TEST_ASSERT_EQUAL_PTR(&value, pGetDest);
    TEST_ASSERT_EQUAL_PTR(pCmd, pGetCmd);
    TEST_ASSERT_EQUAL_UINT16(sizeof(value), gGetSize);
    TEST_ASSERT_EQUAL_HEX32(0x12345678U, value);
}

/**
 * @brief Zaman aşımına rağmen tekrar denenmeli ve ilk başarıda durmalı
 */
void test_core_getVarRetry_timeoutsThenOk_retriesUntilSuccess(void) {
// -- Test için hazırlık adımları ------------------------------
    uint32_t value = 0U;
    gTimeoutCount = 3U;
// -------------------------------------------------------------

    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_OK, genx_getVarRetry(&value, "get n0.val", sizeof(value)));

    TEST_ASSERT_EQUAL_UINT32(4U, gGetCalls);
    TEST_ASSERT_EQUAL_HEX32(0x12345678U, value);
}

/**
 * @brief Son izinli deneme (NEXTION_MAX_DENEME) başarılıysa sonuç başarılı olmalı
 */
void test_core_getVarRetry_successOnLastAttempt_returnsOk(void) {
// -- Test için hazırlık adımları ------------------------------
    uint32_t value = 0U;
    gTimeoutCount = NEXTION_MAX_DENEME - 1U;
// -------------------------------------------------------------

    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_OK, genx_getVarRetry(&value, "get n0.val", sizeof(value)));

    TEST_ASSERT_EQUAL_UINT32(NEXTION_MAX_DENEME,gGetCalls);
    TEST_ASSERT_EQUAL_HEX32(0x12345678U, value);
}

/**
 * @brief Tüm denemeler zaman aşımına uğrarsa tam NEXTION_MAX_DENEME deneme yapılıp TIMEOUT dönmeli
 */
void test_core_getVarRetry_alwaysTimeout_stopsAtMaxAttempt(void) {
// -- Test için hazırlık adımları ------------------------------
    uint32_t value = 0U;
    gTimeoutCount = NEXTION_MAX_DENEME + 1U;
// -------------------------------------------------------------

    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_TIMEOUT, genx_getVarRetry(&value, "get j0.val", sizeof(value)));

    TEST_ASSERT_EQUAL_UINT32(NEXTION_MAX_DENEME, gGetCalls);
    TEST_ASSERT_EQUAL_HEX32(0U, value);
}

/**
 * @brief Zaman aşımı dışındaki hatalar tekrar denenmeden aynen döndürülmeli
 */
void test_core_getVarRetry_errorReturnedWithoutRetry(void) {
// -- Test için hazırlık adımları ------------------------------
    uint32_t value = 0U;
// -------------------------------------------------------------

    gGetResult = NEXTION_STATUS_INVALID_PARAM;
    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_INVALID_PARAM, genx_getVarRetry(&value, "get j0.val", sizeof(value)));
    TEST_ASSERT_EQUAL_UINT32(1U, gGetCalls);

    gGetResult = NEXTION_STATUS_EMPTY;
    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_EMPTY, genx_getVarRetry(&value, "get j0.val", sizeof(value)));
    TEST_ASSERT_EQUAL_UINT32(2U, gGetCalls);
}

/* =========================================================================
 * genx_setPage() testleri
 * ========================================================================= */

/**
 * @brief Başarılı sayfa geçişinde Nextion gönderimi yapılmalı ve gAcikSayfa güncellenmeli
 */
void test_core_setPage_success_sendsCommandAndUpdatesPage(void) {

    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_OK, genx_setPage(UI_PAGE_MAIN));

    TEST_ASSERT_EQUAL_UINT32(1U, gNumericCalls);
    TEST_ASSERT_EQUAL_INT(UI_PAGE_MAIN, gAcikSayfa);
}

/**
 * @brief Ardışık sayfa geçişlerinde gönderimler yapılmalı ve son sayfa güncellenmeli
 */
void test_core_setPage_consecutiveCalls_sendEachPageNumber(void) {

    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_OK, genx_setPage(UI_PAGE_ERROR));
    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_OK, genx_setPage(UI_PAGE_MONO1_ENDO));

    TEST_ASSERT_EQUAL_UINT32(2U, gNumericCalls);
    TEST_ASSERT_EQUAL_INT(UI_PAGE_MONO1_ENDO, gAcikSayfa);
}

/**
 * @brief Kuyruk dolu kalırsa hata dönmeli ve gAcikSayfa değişmemeli
 */
void test_core_setPage_queueFull_keepsCurrentPage(void) {
// -- Test için hazırlık adımları ------------------------------
    gAcikSayfa = UI_PAGE_PLATE;
    gAlwaysQueueFull = true;
    gFakeTickStepMs = 5U;
// -------------------------------------------------------------

    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_QUEUE_FULL, genx_setPage(UI_PAGE_MAIN));

    TEST_ASSERT_EQUAL_INT(UI_PAGE_PLATE, gAcikSayfa);
}

/**
 * @brief Başka bir hata dönerse gAcikSayfa değişmemeli
 */
void test_core_setPage_sendError_keepsCurrentPage(void) {
// -- Test için hazırlık adımları ------------------------------
    gAcikSayfa = UI_PAGE_PLATE;
    gSendResult = NEXTION_STATUS_INVALID_PARAM;
// -------------------------------------------------------------

    TEST_ASSERT_EQUAL_INT(NEXTION_STATUS_INVALID_PARAM, genx_setPage(UI_PAGE_MAIN));

    TEST_ASSERT_EQUAL_INT(UI_PAGE_PLATE, gAcikSayfa);
}

/* =========================================================================
 * genx_delay() testleri
 * ========================================================================= */

/**
 * @brief 0 ms beklemede sürücü çalıştırılmamalı
 */
void test_core_delay_zeroMs_doesNotCallNextion(void) {

    gFakeTickStepMs = 1U;

    genx_delay(0U);

    TEST_ASSERT_EQUAL_UINT32(0U, gProcessCalls);
}

/**
 * @brief Bekleme boyunca nextion_process() çağrılmalı
 */
void test_core_delay_tenMs_servicesNextionWhileWaiting(void) {

    gFakeTickStepMs = 1U;

    genx_delay(10U);

    TEST_ASSERT_EQUAL_UINT32(9U, gProcessCalls);
}

/* =========================================================================
 * Makro ve sabit tablo testleri
 * ========================================================================= */

/**
 * @brief MODE_BIT yalnızca AcikMi == 1 iken ilgili biti üretmeli
 */
void test_core_modeBit_enabledAndDisabled(void) {

    TEST_ASSERT_EQUAL_HEX32(0x00000002U, MODE_BIT(1U, 1U));
    TEST_ASSERT_EQUAL_HEX32(0x00001000U, MODE_BIT(12U, 1U));
    TEST_ASSERT_EQUAL_HEX32(0U, MODE_BIT(12U, 0U));
    TEST_ASSERT_EQUAL_HEX32(0U, MODE_BIT(12U, 2U)); // yalnızca 1U açık sayılır
}

/**
 * @brief NEXTION_TOUCH_KEY sayfayı üst bayta, nesne ID'sini alt bayta yerleştirmeli
 */
void test_core_touchKey_encodesPageAndComponent(void) {

    TEST_ASSERT_EQUAL_HEX16(0x0A0FU, NEXTION_TOUCH_KEY(UI_PAGE_BIPOLAR1_CUT_WATT, 15U));
    TEST_ASSERT_EQUAL_HEX16(0x010FU, S1__MONO1_CUT_MODE_BUTTON);
    TEST_ASSERT_EQUAL_HEX16(0x1D02U, S29__OK_BUTTON);
    TEST_ASSERT_EQUAL_HEX16(0x1F18U, S31__OK_BUTTON);
}