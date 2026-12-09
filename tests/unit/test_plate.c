/**
 * @file   test_plate.c
 * @brief  Core/Src/plate.c için host tarafında çalışan birim testleri.
 *
 * @details plate.c doğrudan include edilir (beyaz kutu): plate_yonet() içindeki statik değişkenleri 
 *          testler tarafından okunup değiştirilebilir.
 */

#include "unity.h"

#include <string.h>
#include <stdint.h>
#include <stddef.h>
#include "stdbool.h"

#include "plate.c"
#include "memory_setup.h"
#include "mock_stm32f4xx_hal.h"
#include "mock_stm32f4xx_hal_gpio.h"
#include "mock_core.h"


/* =========================================================================
 * plate.c'nin beklediği değişkenler
 * ========================================================================= */
volatile uint16_t gAdc1DmaBuff[ADC_CH_COUNT];
UI_Page_e gAcikSayfa;
uint32_t gPlate;
uint8_t gPlate100Overresistance;
uint8_t gAlarmPlate;
uint8_t gPlateError;
char gNumBuff[NEXTION_CMD_MAX_LEN + 1U];

/* =========================================================================
 * Özel değişkenler ve sabitler
 * ========================================================================= */
static uint32_t gFakeTickMs = 0U;

// ADC ham değeri -> formül sonrası ohm
#define ADC_OHM_0               0U
#define ADC_OHM_4               288U
#define ADC_OHM_10_RAW          376U
#define ADC_OHM_7_ADJ           392U // ham 11 -> 7
#define ADC_OHM_10_ADJ          441U // ham 14 -> 10
#define ADC_OHM_11_ADJ          460U // ham 15 -> 11
#define ADC_OHM_34              987U // ham 38 -> 34
#define ADC_OHM_41_ADJ          1170U // ham 45 -> 41
#define ADC_OHM_46              1192U
#define ADC_OHM_50              1290U
#define ADC_OHM_51              1305U
#define ADC_OHM_61              1493U
#define ADC_OHM_99              1945U
#define ADC_OHM_100             1950U
#define ADC_OHM_151             2298U
#define ADC_OHM_200_FORMULA     3000U // formül sonucu 200'ü aşar -> 200
#define ADC_OHM_200_ADC_MAX     4095U

/* =========================================================================
 * Yardımcı fonksiyonlar
 * ========================================================================= */

/**
 * @brief Plate modülünün durumunu başlangıç değerlerine getirir
 * @retval None
 */
void plate_init(void) {

    gPlateState.son_tick = 0U;
    gPlateState.dual_to_single = 0U;
    gPlateState.son_plate = 0U;
    gPlateState.son_asiri_direnc = UINT8_MAX;
    gPlateState.son_sayfa = UI_PAGE_BOOT;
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
}

/* =========================================================================
 * setUp / tearDown
 * ========================================================================= */

void setUp(void) {

    virtual_mem_set_all();

    HAL_GetTick_StubWithCallback(cbHalGetTick);
    HAL_GPIO_WritePin_StubWithCallback(cbHalGpioWritePin);

    // plate.c durumu
    gPlateState.son_tick = 0U;
    gPlateState.dual_to_single = 0U;
    gPlateState.son_plate = 0U;
    gPlateState.son_asiri_direnc = UINT8_MAX;
    gPlateState.son_sayfa = UI_PAGE_BOOT;

    // ana durumlar
    gAcikSayfa = UI_PAGE_MAIN;
    gPlate = PLATE_SINGLE;
    gPlate100Overresistance = 0U;
    gAlarmPlate = ALARM_PLATE_OFF;
    gPlateError = 0U;
    (void)memset(gNumBuff, 0x00U, sizeof(gNumBuff));

    for (uint32_t i = 0U; i < ADC_CH_COUNT; i++) {
        gAdc1DmaBuff[i] = 0U;
    }

    // Sahte ortam durumu
    gFakeTickMs = 0U;
}

void tearDown(void) {

    gFakeTickMs = 0U;
}

/* =========================================================================
 * Zamanlama testleri
 * ========================================================================= */

/**
 * @brief 900 ms dolmadan ölçüm yapılmamalı, hiçbir çağrı olmamalı
 */
void test_plate_yonet_periodNotElapsed_doesNothing(void) {
// -- Test için hazırlık adımları ------------------------------
    gPlate = PLATE_DUAL;
    gAdc1DmaBuff[ADC_CH_PLATE_RES] = 2010U;
    gFakeTickMs = 899U;
// -------------------------------------------------------------

    plate_yonet();

    TEST_ASSERT_EQUAL_UINT32(0U, gPlateState.son_tick);
    TEST_ASSERT_EQUAL_UINT8(0U, gPlate100Overresistance);
    TEST_ASSERT_BITS_LOW(PLATE_LED_YESIL_Pin, PLATE_LED_YESIL_GPIO_Port->ODR);
    TEST_ASSERT_BITS_LOW(PLATE_LED_KIRMIZI_Pin, PLATE_LED_KIRMIZI_GPIO_Port->ODR);
}

/**
 * @brief Ölçüm 899 ms'de yapılmamalı, 900 ms'de yapılmalı ve sonraki periyot bu andan sayılmalı
 */
void test_plate_yonet_periodBoundary_updatesLastTick(void) {
// -- Test için hazırlık adımları ------------------------------
    gPlate = 7U;    // ölçüm çalışır ama ekran ve led çağrısı olmaz
// -------------------------------------------------------------

    gFakeTickMs = 899U;
    plate_yonet();
    TEST_ASSERT_EQUAL_UINT32(0U, gPlateState.son_tick);

    gFakeTickMs = 900U;
    plate_yonet();
    TEST_ASSERT_EQUAL_UINT32(900U, gPlateState.son_tick);

    gFakeTickMs = (2U * 900U) - 1U;
    plate_yonet();
    TEST_ASSERT_EQUAL_UINT32(900U, gPlateState.son_tick);

    gFakeTickMs = 2U * 900U;
    plate_yonet();
    TEST_ASSERT_EQUAL_UINT32(2U * 900U, gPlateState.son_tick);
}

/* =========================================================================
 * Ana sayfa resim testleri
 * ========================================================================= */

/**
 * @brief Ana sayfaya dönüşte resim sıfırlanmalı, açık sayfa kaydedilmeli
 */
void test_plate_yonet_returnToMain_resetsImageCache(void) {
// -- Test için hazırlık adımları ------------------------------
    gPlateState.son_sayfa = UI_PAGE_PLATE;
    gPlateState.son_asiri_direnc = 0U;
    gAcikSayfa = UI_PAGE_MAIN;
// -------------------------------------------------------------

    plate_yonet();

    TEST_ASSERT_EQUAL_UINT8(UINT8_MAX, gPlateState.son_asiri_direnc);
    TEST_ASSERT_EQUAL_INT(UI_PAGE_MAIN, gPlateState.son_sayfa);
}

/**
 * @brief Ana sayfada kalınırken resim önbelleği korunmalı
 */
void test_plate_yonet_stayOnMain_keepsImageCache(void) {
// -- Test için hazırlık adımları ------------------------------
    gPlateState.son_sayfa = UI_PAGE_MAIN;
    gPlateState.son_asiri_direnc = 0U;
    gAcikSayfa = UI_PAGE_MAIN;
// -------------------------------------------------------------

    plate_yonet();

    TEST_ASSERT_EQUAL_UINT8(0U, gPlateState.son_asiri_direnc);
}

/**
 * @brief Ana sayfa dışındaki sayfaya geçişte resim korunmalı, açık sayfa kaydedilmeli
 */
void test_plate_yonet_leaveMain_keepsImageCacheAndStoresPage(void) {
// -- Test için hazırlık adımları ------------------------------
    gPlateState.son_sayfa = UI_PAGE_MAIN;
    gPlateState.son_asiri_direnc = 0U;
    gAcikSayfa = UI_PAGE_MENU_SETTINGS;
// -------------------------------------------------------------

    plate_yonet();

    TEST_ASSERT_EQUAL_UINT8(0U, gPlateState.son_asiri_direnc);
    TEST_ASSERT_EQUAL_INT(UI_PAGE_MENU_SETTINGS, gPlateState.son_sayfa);
}

/* =========================================================================
 * Direnç hesabı testleri
 * ========================================================================= */

/**
 * @brief ADC değerinden ohm hesabı
 */
void test_plate_yonet_ohmCalculation_matchesExpectedTable(void) {
// -- Test için hazırlık adımları ------------------------------
    gAcikSayfa = UI_PAGE_PLATE;
    gPlate = PLATE_SINGLE;

    genx_delay_Ignore();
    genx_sendCmd_IgnoreAndReturn(GENX_SUCCESS);
// -------------------------------------------------------------

    genx_sendNum_ExpectAndReturn(gNumBuff, sizeof(gNumBuff), "S18_plate_sec.n0.val=", 4U, GENX_SUCCESS);
    genx_sendNum_ExpectAndReturn(gNumBuff, sizeof(gNumBuff), "S18_plate_sec.j2.val=", 2U, GENX_SUCCESS);
    gAdc1DmaBuff[ADC_CH_PLATE_RES] = ADC_OHM_4;
    gFakeTickMs = 900U;
    plate_yonet();

    genx_sendNum_ExpectAndReturn(gNumBuff, sizeof(gNumBuff), "S18_plate_sec.n0.val=", 10U, GENX_SUCCESS);
    genx_sendNum_ExpectAndReturn(gNumBuff, sizeof(gNumBuff), "S18_plate_sec.j2.val=", 5U, GENX_SUCCESS);
    gAdc1DmaBuff[ADC_CH_PLATE_RES] = ADC_OHM_10_RAW;
    gFakeTickMs += 900U;
    plate_yonet();

    genx_sendNum_ExpectAndReturn(gNumBuff, sizeof(gNumBuff), "S18_plate_sec.n0.val=", 7U, GENX_SUCCESS);
    genx_sendNum_ExpectAndReturn(gNumBuff, sizeof(gNumBuff), "S18_plate_sec.j2.val=", 3U, GENX_SUCCESS);
    gAdc1DmaBuff[ADC_CH_PLATE_RES] = ADC_OHM_7_ADJ;
    gFakeTickMs += 900U;
    plate_yonet();

    genx_sendNum_ExpectAndReturn(gNumBuff, sizeof(gNumBuff), "S18_plate_sec.n0.val=", 10U, GENX_SUCCESS);
    genx_sendNum_ExpectAndReturn(gNumBuff, sizeof(gNumBuff), "S18_plate_sec.j2.val=", 5U, GENX_SUCCESS);
    gAdc1DmaBuff[ADC_CH_PLATE_RES] = ADC_OHM_10_ADJ;
    gFakeTickMs += 900U;
    plate_yonet();

    genx_sendNum_ExpectAndReturn(gNumBuff, sizeof(gNumBuff), "S18_plate_sec.n0.val=", 11U, GENX_SUCCESS);
    genx_sendNum_ExpectAndReturn(gNumBuff, sizeof(gNumBuff), "S18_plate_sec.j2.val=", 5U, GENX_SUCCESS);
    gAdc1DmaBuff[ADC_CH_PLATE_RES] = ADC_OHM_11_ADJ;
    gFakeTickMs += 900U;
    plate_yonet();

    genx_sendNum_ExpectAndReturn(gNumBuff, sizeof(gNumBuff), "S18_plate_sec.n0.val=", 34U, GENX_SUCCESS);
    genx_sendNum_ExpectAndReturn(gNumBuff, sizeof(gNumBuff), "S18_plate_sec.j2.val=", 17U, GENX_SUCCESS);
    gAdc1DmaBuff[ADC_CH_PLATE_RES] = ADC_OHM_34;
    gFakeTickMs += 900U;
    plate_yonet();

    genx_sendNum_ExpectAndReturn(gNumBuff, sizeof(gNumBuff), "S18_plate_sec.n0.val=", 41U, GENX_SUCCESS);
    genx_sendNum_ExpectAndReturn(gNumBuff, sizeof(gNumBuff), "S18_plate_sec.j2.val=", 20U, GENX_SUCCESS);
    gAdc1DmaBuff[ADC_CH_PLATE_RES] = ADC_OHM_41_ADJ;
    gFakeTickMs += 900U;
    plate_yonet();

    genx_sendNum_ExpectAndReturn(gNumBuff, sizeof(gNumBuff), "S18_plate_sec.n0.val=", 46U, GENX_SUCCESS);
    genx_sendNum_ExpectAndReturn(gNumBuff, sizeof(gNumBuff), "S18_plate_sec.j2.val=", 23U, GENX_SUCCESS);
    gAdc1DmaBuff[ADC_CH_PLATE_RES] = ADC_OHM_46;
    gFakeTickMs += 900U;
    plate_yonet();

    genx_sendNum_ExpectAndReturn(gNumBuff, sizeof(gNumBuff), "S18_plate_sec.n0.val=", 50U, GENX_SUCCESS);
    genx_sendNum_ExpectAndReturn(gNumBuff, sizeof(gNumBuff), "S18_plate_sec.j2.val=", 25U, GENX_SUCCESS);
    gAdc1DmaBuff[ADC_CH_PLATE_RES] = ADC_OHM_50;
    gFakeTickMs += 900U;
    plate_yonet();

    genx_sendNum_ExpectAndReturn(gNumBuff, sizeof(gNumBuff), "S18_plate_sec.n0.val=", 51U, GENX_SUCCESS);
    genx_sendNum_ExpectAndReturn(gNumBuff, sizeof(gNumBuff), "S18_plate_sec.j2.val=", 25U, GENX_SUCCESS);
    gAdc1DmaBuff[ADC_CH_PLATE_RES] = ADC_OHM_51;
    gFakeTickMs += 900U;
    plate_yonet();

    genx_sendNum_ExpectAndReturn(gNumBuff, sizeof(gNumBuff), "S18_plate_sec.n0.val=", 61U, GENX_SUCCESS);
    genx_sendNum_ExpectAndReturn(gNumBuff, sizeof(gNumBuff), "S18_plate_sec.j2.val=", 30U, GENX_SUCCESS);
    gAdc1DmaBuff[ADC_CH_PLATE_RES] = ADC_OHM_61;
    gFakeTickMs += 900U;
    plate_yonet();

    genx_sendNum_ExpectAndReturn(gNumBuff, sizeof(gNumBuff), "S18_plate_sec.n0.val=", 99U, GENX_SUCCESS);
    genx_sendNum_ExpectAndReturn(gNumBuff, sizeof(gNumBuff), "S18_plate_sec.j2.val=", 49U, GENX_SUCCESS);
    gAdc1DmaBuff[ADC_CH_PLATE_RES] = ADC_OHM_99;
    gFakeTickMs += 900U;
    plate_yonet();

    genx_sendNum_ExpectAndReturn(gNumBuff, sizeof(gNumBuff), "S18_plate_sec.n0.val=", 100U, GENX_SUCCESS);
    genx_sendNum_ExpectAndReturn(gNumBuff, sizeof(gNumBuff), "S18_plate_sec.j2.val=", 50U, GENX_SUCCESS);
    gAdc1DmaBuff[ADC_CH_PLATE_RES] = ADC_OHM_100;
    gFakeTickMs += 900U;
    plate_yonet();

    genx_sendNum_ExpectAndReturn(gNumBuff, sizeof(gNumBuff), "S18_plate_sec.n0.val=", 151U, GENX_SUCCESS);
    genx_sendNum_ExpectAndReturn(gNumBuff, sizeof(gNumBuff), "S18_plate_sec.j2.val=", 75U, GENX_SUCCESS);
    gAdc1DmaBuff[ADC_CH_PLATE_RES] = ADC_OHM_151;
    gFakeTickMs += 900U;
    plate_yonet();

    genx_sendNum_ExpectAndReturn(gNumBuff, sizeof(gNumBuff), "S18_plate_sec.n0.val=", 200U, GENX_SUCCESS);
    genx_sendNum_ExpectAndReturn(gNumBuff, sizeof(gNumBuff), "S18_plate_sec.j2.val=", 100U, GENX_SUCCESS);
    gAdc1DmaBuff[ADC_CH_PLATE_RES] = ADC_OHM_200_FORMULA;
    gFakeTickMs += 900U;
    plate_yonet();

    genx_sendNum_ExpectAndReturn(gNumBuff, sizeof(gNumBuff), "S18_plate_sec.n0.val=", 200U, GENX_SUCCESS);
    genx_sendNum_ExpectAndReturn(gNumBuff, sizeof(gNumBuff), "S18_plate_sec.j2.val=", 100U, GENX_SUCCESS);
    gAdc1DmaBuff[ADC_CH_PLATE_RES] = ADC_OHM_200_ADC_MAX;
    gFakeTickMs += 900U;
    plate_yonet();
}

/* =========================================================================
 * Plate temassızlığı
 * ========================================================================= */

/**
 * @brief DUAL'da 100 ohm ve üzeri aşırı direnç sayılmalı, kırmızı LED yanmalı
 */
void test_plate_yonet_dualOhm100OrMore_setsOverresistance(void) {
// -- Test için hazırlık adımları ------------------------------
    gPlate = PLATE_DUAL;
    gAdc1DmaBuff[ADC_CH_PLATE_RES] = ADC_OHM_151;   
    gFakeTickMs = 900U;
    genx_delay_Ignore();
    genx_sendCmd_ExpectAndReturn("S1_anasayfa.p1.pic=129", GENX_SUCCESS);
    genx_delay_Ignore();
// -------------------------------------------------------------

    plate_yonet();

    TEST_ASSERT_EQUAL_UINT8(1U, gPlate100Overresistance);
    TEST_ASSERT_EQUAL_UINT8(0U, gPlateState.dual_to_single);
    TEST_ASSERT_BITS_HIGH(PLATE_LED_KIRMIZI_Pin, PLATE_LED_KIRMIZI_GPIO_Port->ODR);
    TEST_ASSERT_BITS_LOW(PLATE_LED_YESIL_Pin, PLATE_LED_YESIL_GPIO_Port->ODR);
}

/**
 * @brief DUAL'da aşırı direnç varken 10-99 ohm aralığına dönülürse temizlenmeli, yeşil LED yanmalı
 */
void test_plate_yonet_dualOhm10to99_clearsOverresistance(void) {
// -- Test için hazırlık adımları ------------------------------
    gPlate = PLATE_DUAL;
    gPlate100Overresistance = 1U;
    gPlateState.dual_to_single = 1U;
    gAdc1DmaBuff[ADC_CH_PLATE_RES] = ADC_OHM_99;
    gFakeTickMs = 900U;
    genx_delay_Ignore();
    genx_sendCmd_ExpectAndReturn("S1_anasayfa.p1.pic=130", GENX_SUCCESS);
    genx_delay_Ignore();
// -------------------------------------------------------------

    plate_yonet();

    TEST_ASSERT_EQUAL_UINT8(0U, gPlate100Overresistance);
    TEST_ASSERT_EQUAL_UINT8(0U, gPlateState.dual_to_single);
    TEST_ASSERT_BITS_HIGH(PLATE_LED_YESIL_Pin, PLATE_LED_YESIL_GPIO_Port->ODR);
    TEST_ASSERT_BITS_LOW(PLATE_LED_KIRMIZI_Pin, PLATE_LED_KIRMIZI_GPIO_Port->ODR);
}

/**
 * @brief DUAL'da 10 ohm altı kısa devre sayılmalı ve dual_to_single işaretlenmeli
 */
void test_plate_yonet_dualOhmBelow10_setsOverresistanceAndDualToSingle(void) {
// -- Test için hazırlık adımları ------------------------------
    gPlate = PLATE_DUAL;
    gAdc1DmaBuff[ADC_CH_PLATE_RES] = ADC_OHM_7_ADJ;
    gFakeTickMs = 900U;
    genx_delay_Ignore();
    genx_sendCmd_ExpectAndReturn("S1_anasayfa.p1.pic=129", GENX_SUCCESS);
    genx_delay_Ignore();
// -------------------------------------------------------------

    plate_yonet();

    TEST_ASSERT_EQUAL_UINT8(1U, gPlate100Overresistance);
    TEST_ASSERT_EQUAL_UINT8(1U, gPlateState.dual_to_single);
    TEST_ASSERT_BITS_HIGH(PLATE_LED_KIRMIZI_Pin, PLATE_LED_KIRMIZI_GPIO_Port->ODR);
    TEST_ASSERT_BITS_LOW(PLATE_LED_YESIL_Pin, PLATE_LED_YESIL_GPIO_Port->ODR);
}


void test_plate_yonet_dualOhmBelow10_withExistingOverresistance_keepsDualToSingleClear(void) {
// -- Test için hazırlık adımları ------------------------------
    gPlate = PLATE_DUAL;
    gPlate100Overresistance = 1U;
    gPlateState.dual_to_single = 0U;
    gAdc1DmaBuff[ADC_CH_PLATE_RES] = ADC_OHM_7_ADJ;
    gFakeTickMs = 900U;
    genx_delay_Ignore();
    genx_sendCmd_ExpectAndReturn("S1_anasayfa.p1.pic=129", GENX_SUCCESS);
    genx_delay_Ignore();
// -------------------------------------------------------------

    plate_yonet();

    TEST_ASSERT_EQUAL_UINT8(1U, gPlate100Overresistance);
    TEST_ASSERT_EQUAL_UINT8(0U, gPlateState.dual_to_single);

    TEST_ASSERT_BITS_HIGH(PLATE_LED_KIRMIZI_Pin, PLATE_LED_KIRMIZI_GPIO_Port->ODR);
    TEST_ASSERT_BITS_LOW(PLATE_LED_YESIL_Pin, PLATE_LED_YESIL_GPIO_Port->ODR);
}


/**
 * @brief Mevcut davranış: tam 10 ohm'da temizleme ve kısa devre koşulları çakışır, sonuç aşırı direnç + dual_to_single olur
 */
void test_plate_yonet_dualOhmExactly10_overlappingBranches_endsWithDualToSingle(void) {
// -- Test için hazırlık adımları ------------------------------
    gPlate = PLATE_DUAL;
    gPlate100Overresistance = 1U;
    gPlateState.dual_to_single = 0U;
    gAdc1DmaBuff[ADC_CH_PLATE_RES] = ADC_OHM_10_RAW;
    gFakeTickMs = 900U;
    genx_delay_Ignore();
    genx_sendCmd_ExpectAndReturn("S1_anasayfa.p1.pic=129", GENX_SUCCESS);
    genx_delay_Ignore();
// -------------------------------------------------------------

    plate_yonet();

    TEST_ASSERT_EQUAL_UINT8(1U, gPlate100Overresistance);
    TEST_ASSERT_EQUAL_UINT8(1U, gPlateState.dual_to_single);
}

/**
 * @brief DUAL'da 10-99 ohm aralığında ve aşırı direnç yokken durum değişmemeli
 */
void test_plate_yonet_dualOhmInRange_keepsNormalState(void) {
// -- Test için hazırlık adımları ------------------------------
    gPlate = PLATE_DUAL;
    gAdc1DmaBuff[ADC_CH_PLATE_RES] = ADC_OHM_50;
    gFakeTickMs = 900U;
    genx_delay_Ignore();
    genx_sendCmd_ExpectAndReturn("S1_anasayfa.p1.pic=130", GENX_SUCCESS);
    genx_delay_Ignore();
// -------------------------------------------------------------

    plate_yonet();

    TEST_ASSERT_EQUAL_UINT8(0U, gPlate100Overresistance);
    TEST_ASSERT_BITS_HIGH(PLATE_LED_YESIL_Pin, PLATE_LED_YESIL_GPIO_Port->ODR);
    TEST_ASSERT_BITS_LOW(PLATE_LED_KIRMIZI_Pin, PLATE_LED_KIRMIZI_GPIO_Port->ODR);
}

/**
 * @brief DUAL'da aşırı direnç varken 100 ohm üstünde kalınırsa durum korunmalı
 */
void test_plate_yonet_dualOverresistanceHigh_keepsState(void) {
// -- Test için hazırlık adımları ------------------------------
    gPlate = PLATE_DUAL;
    gPlate100Overresistance = 1U;
    gPlateState.dual_to_single = 1U;
    gAdc1DmaBuff[ADC_CH_PLATE_RES] = ADC_OHM_151;
    gFakeTickMs = 900U;
    genx_delay_Ignore();
    genx_sendCmd_ExpectAndReturn("S1_anasayfa.p1.pic=129", GENX_SUCCESS);
    genx_delay_Ignore();
// -------------------------------------------------------------

    plate_yonet();

    TEST_ASSERT_EQUAL_UINT8(1U, gPlate100Overresistance);
    TEST_ASSERT_EQUAL_UINT8(1U, gPlateState.dual_to_single);
}

/**
 * @brief SINGLE'da 51 ohm ve üzeri aşırı direnç sayılmalı, dual_to_single temizlenmeli
 */
void test_plate_yonet_singleOhm51OrMore_setsOverresistance(void) {
// -- Test için hazırlık adımları ------------------------------
    gPlate = PLATE_SINGLE;
    gPlateState.dual_to_single = 1U;
    gAdc1DmaBuff[ADC_CH_PLATE_RES] = ADC_OHM_51;
    gFakeTickMs = 900U;
    genx_delay_Ignore();
    genx_sendCmd_ExpectAndReturn("S1_anasayfa.p1.pic=131", GENX_SUCCESS);
    genx_delay_Ignore();
// -------------------------------------------------------------

    plate_yonet();

    TEST_ASSERT_EQUAL_UINT8(1U, gPlate100Overresistance);
    TEST_ASSERT_EQUAL_UINT8(0U, gPlateState.dual_to_single);
    TEST_ASSERT_BITS_HIGH(PLATE_LED_KIRMIZI_Pin, PLATE_LED_KIRMIZI_GPIO_Port->ODR);
    TEST_ASSERT_BITS_LOW(PLATE_LED_YESIL_Pin, PLATE_LED_YESIL_GPIO_Port->ODR);
}

/**
 * @brief SINGLE'da aşırı direnç varken 50 ohm ve altına inilirse temizlenmeli
 */
void test_plate_yonet_singleOhm50OrLess_clearsOverresistance(void) {
// -- Test için hazırlık adımları ------------------------------
    gPlate = PLATE_SINGLE;
    gPlate100Overresistance = 1U;
    gAdc1DmaBuff[ADC_CH_PLATE_RES] = ADC_OHM_50;
    gFakeTickMs = 900U;
    genx_delay_Ignore();
    genx_sendCmd_ExpectAndReturn("S1_anasayfa.p1.pic=132", GENX_SUCCESS);
    genx_delay_Ignore();
// -------------------------------------------------------------

    plate_yonet();

    TEST_ASSERT_EQUAL_UINT8(0U, gPlate100Overresistance);
    TEST_ASSERT_BITS_HIGH(PLATE_LED_YESIL_Pin, PLATE_LED_YESIL_GPIO_Port->ODR);
    TEST_ASSERT_BITS_LOW(PLATE_LED_KIRMIZI_Pin, PLATE_LED_KIRMIZI_GPIO_Port->ODR);
}

/**
 * @brief SINGLE'da 50 ohm ve aşırı direnç yokken durum değişmemeli
 */
void test_plate_yonet_singleOhm50_keepsNormalState(void) {
// -- Test için hazırlık adımları ------------------------------
    gPlate = PLATE_SINGLE;
    gAdc1DmaBuff[ADC_CH_PLATE_RES] = ADC_OHM_50;
    gFakeTickMs = 900U;
    genx_delay_Ignore();
    genx_sendCmd_ExpectAndReturn("S1_anasayfa.p1.pic=132", GENX_SUCCESS);
    genx_delay_Ignore();
// -------------------------------------------------------------

    plate_yonet();

    TEST_ASSERT_EQUAL_UINT8(0U, gPlate100Overresistance);
    TEST_ASSERT_BITS_HIGH(PLATE_LED_YESIL_Pin, PLATE_LED_YESIL_GPIO_Port->ODR);
    TEST_ASSERT_BITS_LOW(PLATE_LED_KIRMIZI_Pin, PLATE_LED_KIRMIZI_GPIO_Port->ODR);
}

/**
 * @brief SINGLE'da aşırı direnç varken 50 ohm üstünde kalınırsa durum korunmalı
 */
void test_plate_yonet_singleOverresistanceHigh_keepsState(void) {
// -- Test için hazırlık adımları ------------------------------
    gPlate = PLATE_SINGLE;
    gPlate100Overresistance = 1U;
    gAdc1DmaBuff[ADC_CH_PLATE_RES] = ADC_OHM_99;
    gFakeTickMs = 900U;
    genx_delay_Ignore();
    genx_sendCmd_ExpectAndReturn("S1_anasayfa.p1.pic=131", GENX_SUCCESS);
    genx_delay_Ignore();
// -------------------------------------------------------------

    plate_yonet();

    TEST_ASSERT_EQUAL_UINT8(1U, gPlate100Overresistance);
    TEST_ASSERT_BITS_HIGH(PLATE_LED_KIRMIZI_Pin, PLATE_LED_KIRMIZI_GPIO_Port->ODR);
    TEST_ASSERT_BITS_LOW(PLATE_LED_YESIL_Pin, PLATE_LED_YESIL_GPIO_Port->ODR);
}

/**
 * @brief Geçersiz plate değerinde durum, ekran ve LED'ler değişmemeli
 */
void test_plate_yonet_invalidPlate_doesNothing(void) {
// -- Test için hazırlık adımları ------------------------------
    gPlate = 7U;
    gAdc1DmaBuff[ADC_CH_PLATE_RES] = ADC_OHM_151;
    gFakeTickMs = 900U;
// -------------------------------------------------------------

    plate_yonet();

    TEST_ASSERT_EQUAL_UINT8(0U, gPlate100Overresistance);
    TEST_ASSERT_BITS_LOW(PLATE_LED_YESIL_Pin, PLATE_LED_YESIL_GPIO_Port->ODR);
    TEST_ASSERT_BITS_LOW(PLATE_LED_KIRMIZI_Pin, PLATE_LED_KIRMIZI_GPIO_Port->ODR);
}

/**
 * @brief Durum değişmediyse ikinci ölçümde resim komutu tekrar gönderilmemeli
 */
void test_plate_yonet_mainPage_unchangedState_sendsImageOnce(void) {
// -- Test için hazırlık adımları ------------------------------
    gPlate = PLATE_SINGLE;
    gAdc1DmaBuff[ADC_CH_PLATE_RES] = ADC_OHM_50;
    gFakeTickMs = 900U;
    genx_delay_Ignore();
    genx_sendCmd_ExpectAndReturn("S1_anasayfa.p1.pic=132", GENX_SUCCESS);
    genx_delay_Ignore();
// -------------------------------------------------------------

    plate_yonet();
    gFakeTickMs *= 2U;

    plate_yonet();

    TEST_ASSERT_EQUAL_UINT32(PLATE_SINGLE, gPlateState.son_plate);
    TEST_ASSERT_EQUAL_UINT8(0U, gPlateState.son_asiri_direnc);
}

/**
 * @brief Aşırı direnç durumu değişince resim komutu yeniden gönderilmeli
 */
void test_plate_yonet_mainPage_overresistanceChanged_sendsImageAgain(void) {
// -- Test için hazırlık adımları ------------------------------
    gPlate = PLATE_SINGLE;
    gAdc1DmaBuff[ADC_CH_PLATE_RES] = ADC_OHM_50;
    gFakeTickMs = 900U;
    genx_delay_Ignore();
    genx_sendCmd_ExpectAndReturn("S1_anasayfa.p1.pic=132", GENX_SUCCESS);
    genx_delay_Ignore();
// -------------------------------------------------------------

    plate_yonet();

    gAdc1DmaBuff[ADC_CH_PLATE_RES] = ADC_OHM_51;
    gFakeTickMs *= 2U;
    genx_delay_Ignore();
    genx_sendCmd_ExpectAndReturn("S1_anasayfa.p1.pic=131", GENX_SUCCESS);
    genx_delay_Ignore();

    plate_yonet();

    TEST_ASSERT_EQUAL_UINT8(1U, gPlateState.son_asiri_direnc);
}

/**
 * @brief Ana sayfada değilken resim gönderilmemeli, LED güncellenmeli
 */
void test_plate_yonet_notMainPage_updatesLedsButSendsNoImage(void) {
// -- Test için hazırlık adımları ------------------------------
    gAcikSayfa = UI_PAGE_MENU_SETTINGS;
    gPlate = PLATE_SINGLE;
    gAdc1DmaBuff[ADC_CH_PLATE_RES] = ADC_OHM_51;
    gFakeTickMs = 900U;
    genx_delay_Ignore();
// -------------------------------------------------------------

    plate_yonet();

    TEST_ASSERT_BITS_HIGH(PLATE_LED_KIRMIZI_Pin, PLATE_LED_KIRMIZI_GPIO_Port->ODR);
    TEST_ASSERT_BITS_LOW(PLATE_LED_YESIL_Pin, PLATE_LED_YESIL_GPIO_Port->ODR);
    TEST_ASSERT_EQUAL_UINT32(0U, gPlateState.son_plate);
    TEST_ASSERT_EQUAL_UINT8(UINT8_MAX, gPlateState.son_asiri_direnc);
}

/**
 * @brief Başka sayfadan ana sayfaya dönüşte aynı durum için resim yeniden gönderilmeli
 */
void test_plate_yonet_returnToMain_sendsImageAgain(void) {
// -- Test için hazırlık adımları ------------------------------
    gPlate = PLATE_SINGLE;
    gAdc1DmaBuff[ADC_CH_PLATE_RES] = ADC_OHM_50;
    gFakeTickMs = 900U;
    genx_delay_Ignore();
    genx_sendCmd_ExpectAndReturn("S1_anasayfa.p1.pic=132", GENX_SUCCESS);
    genx_delay_Ignore();
// -------------------------------------------------------------

    plate_yonet();

    gAcikSayfa = UI_PAGE_MENU_SETTINGS;
    gFakeTickMs *= 2U;
    genx_delay_Ignore();
    genx_delay_Ignore();

    plate_yonet();

    gAcikSayfa = UI_PAGE_MAIN;
    gFakeTickMs = 3U * 900U;
    genx_delay_Ignore();
    genx_sendCmd_ExpectAndReturn("S1_anasayfa.p1.pic=132", GENX_SUCCESS);
    genx_delay_Ignore();

    plate_yonet();
}

/* =========================================================================
 * Plate hata sayfası testleri
 * ========================================================================= */

/**
 * @brief DUAL'da alarm açıkken hata sayfası açılmalı ve ERROR-01 yazılmalı
 */
void test_plate_yonet_alarmEnabled_dual_showsError01(void) {
// -- Test için hazırlık adımları ------------------------------
    gPlate = PLATE_DUAL;
    gAlarmPlate = ALARM_PLATE_ENABLE;
    gAdc1DmaBuff[ADC_CH_PLATE_RES] = ADC_OHM_151;
    gFakeTickMs = 900U;

    // Sıra önemli: resim -> hata sayfası -> hata metni
    genx_delay_Ignore();
    genx_sendCmd_ExpectAndReturn("S1_anasayfa.p1.pic=129", GENX_SUCCESS);
    genx_delay_Ignore();
    genx_setPage_ExpectAndReturn(UI_PAGE_ERROR, GENX_SUCCESS);
    genx_sendCmd_ExpectAndReturn("t0.txt=\"ERROR-01\"", GENX_SUCCESS);
// -------------------------------------------------------------

    plate_yonet();

    TEST_ASSERT_EQUAL_UINT8(1U, gPlateError);
}

/**
 * @brief DUAL'da kısa devre kaynaklı hata için ERROR-03 yazılmalı
 */
void test_plate_yonet_alarmEnabled_dualToSingle_showsError03(void) {
// -- Test için hazırlık adımları ------------------------------
    gAcikSayfa = UI_PAGE_MENU_SETTINGS;
    gPlate = PLATE_DUAL;
    gAlarmPlate = ALARM_PLATE_ENABLE;
    gAdc1DmaBuff[ADC_CH_PLATE_RES] = ADC_OHM_7_ADJ; // dual_to_single = 1
    gFakeTickMs = 900U;
    genx_delay_Ignore();
    genx_setPage_ExpectAndReturn(UI_PAGE_ERROR, GENX_SUCCESS);
    genx_sendCmd_ExpectAndReturn("t0.txt=\"ERROR-03\"", GENX_SUCCESS);
// -------------------------------------------------------------

    plate_yonet();

    TEST_ASSERT_EQUAL_UINT8(1U, gPlateError);
}

/**
 * @brief SINGLE'da alarm açıkken ERROR-02 yazılmalı
 */
void test_plate_yonet_alarmEnabled_single_showsError02(void) {
// -- Test için hazırlık adımları ------------------------------
    gAcikSayfa = UI_PAGE_MENU_SETTINGS;
    gPlate = PLATE_SINGLE;
    gAlarmPlate = ALARM_PLATE_ENABLE;
    gAdc1DmaBuff[ADC_CH_PLATE_RES] = ADC_OHM_51;
    gFakeTickMs = 900U;
    genx_delay_Ignore();
    genx_setPage_ExpectAndReturn(UI_PAGE_ERROR, GENX_SUCCESS);
    genx_sendCmd_ExpectAndReturn("t0.txt=\"ERROR-02\"", GENX_SUCCESS);
// -------------------------------------------------------------

    plate_yonet();

    TEST_ASSERT_EQUAL_UINT8(1U, gPlateError);
}

/**
 * @brief Hata zaten gösterildiyse hata sayfası tekrar açılmamalı
 */
void test_plate_yonet_alarmEnabled_errorAlreadyShown_doesNotRepeat(void) {
// -- Test için hazırlık adımları ------------------------------
    gAcikSayfa = UI_PAGE_MENU_SETTINGS;
    gPlate = PLATE_SINGLE;
    gAlarmPlate = ALARM_PLATE_ENABLE;
    gPlateError = 1U;
    gAdc1DmaBuff[ADC_CH_PLATE_RES] = ADC_OHM_51;
    gFakeTickMs = 900U;
    genx_delay_Ignore();
// -------------------------------------------------------------

    plate_yonet();

    TEST_ASSERT_EQUAL_UINT8(1U, gPlateError);
}

/**
 * @brief Plate sayfasındayken hata aynı ölçümde açılırsa plate sayfası güncellenmemeli
 */
void test_plate_yonet_errorRaisedOnPlatePage_skipsPlatePageUpdate(void) {
// -- Test için hazırlık adımları ------------------------------
    gAcikSayfa = UI_PAGE_PLATE;
    gPlate = PLATE_DUAL;
    gAlarmPlate = ALARM_PLATE_ENABLE;
    gAdc1DmaBuff[ADC_CH_PLATE_RES] = ADC_OHM_151;
    gFakeTickMs = 900U;
    genx_delay_Ignore();
    genx_setPage_ExpectAndReturn(UI_PAGE_ERROR, GENX_SUCCESS);
    genx_sendCmd_ExpectAndReturn("t0.txt=\"ERROR-01\"", GENX_SUCCESS);
// -------------------------------------------------------------

    plate_yonet();

    TEST_ASSERT_EQUAL_UINT8(1U, gPlateError);
}

/* =========================================================================
 * Plate seçim sayfası testleri
 * ========================================================================= */

/**
 * @brief DUAL + aşırı direnç: ohm, progress bar ve kırmızı resim yazılmalı
 */
void test_plate_yonet_platePage_dualOverresistance_updatesScreen(void) {
// -- Test için hazırlık adımları ------------------------------
    gAcikSayfa = UI_PAGE_PLATE;
    gPlate = PLATE_DUAL;
    gAdc1DmaBuff[ADC_CH_PLATE_RES] = ADC_OHM_151;
    gFakeTickMs = 900U;

    // Sıra önemli: ohm -> progress bar -> resim
    genx_delay_Ignore();
    genx_sendNum_ExpectAndReturn(gNumBuff, sizeof(gNumBuff), "S18_plate_sec.n0.val=", 151, GENX_SUCCESS);
    genx_sendNum_ExpectAndReturn(gNumBuff, sizeof(gNumBuff), "S18_plate_sec.j0.val=", 75, GENX_SUCCESS);
    genx_sendCmd_ExpectAndReturn("S18_plate_sec.p0.pic=106", GENX_SUCCESS);
// -------------------------------------------------------------

    plate_yonet();

    TEST_ASSERT_BITS_HIGH(PLATE_LED_KIRMIZI_Pin, PLATE_LED_KIRMIZI_GPIO_Port->ODR);
    TEST_ASSERT_BITS_LOW(PLATE_LED_YESIL_Pin, PLATE_LED_YESIL_GPIO_Port->ODR);
}

/**
 * @brief DUAL + normal direnç: normal resim ve yeşil LED
 */
void test_plate_yonet_platePage_dualNormal_updatesScreen(void) {
// -- Test için hazırlık adımları ------------------------------
    gAcikSayfa = UI_PAGE_PLATE;
    gPlate = PLATE_DUAL;
    gAdc1DmaBuff[ADC_CH_PLATE_RES] = ADC_OHM_99;
    gFakeTickMs = 900U;
    genx_delay_Ignore();
    genx_sendNum_ExpectAndReturn(gNumBuff, sizeof(gNumBuff), "S18_plate_sec.n0.val=", 99, GENX_SUCCESS);
    genx_sendNum_ExpectAndReturn(gNumBuff, sizeof(gNumBuff), "S18_plate_sec.j0.val=", 49, GENX_SUCCESS);
    genx_sendCmd_ExpectAndReturn("S18_plate_sec.p0.pic=109", GENX_SUCCESS);
// -------------------------------------------------------------

    plate_yonet();

    TEST_ASSERT_BITS_HIGH(PLATE_LED_YESIL_Pin, PLATE_LED_YESIL_GPIO_Port->ODR);
    TEST_ASSERT_BITS_LOW(PLATE_LED_KIRMIZI_Pin, PLATE_LED_KIRMIZI_GPIO_Port->ODR);
}

/**
 * @brief SINGLE + aşırı direnç: SINGLE progress bar'ı ve kırmızı resim yazılmalı
 */
void test_plate_yonet_platePage_singleOverresistance_updatesScreen(void) {
// -- Test için hazırlık adımları ------------------------------
    gAcikSayfa = UI_PAGE_PLATE;
    gPlate = PLATE_SINGLE;
    gAdc1DmaBuff[ADC_CH_PLATE_RES] = ADC_OHM_51;
    gFakeTickMs = 900U;
    genx_delay_Ignore();
    genx_sendNum_ExpectAndReturn(gNumBuff, sizeof(gNumBuff), "S18_plate_sec.n0.val=", 51, GENX_SUCCESS);
    genx_sendNum_ExpectAndReturn(gNumBuff, sizeof(gNumBuff), "S18_plate_sec.j2.val=", 25, GENX_SUCCESS);
    genx_sendCmd_ExpectAndReturn("S18_plate_sec.p2.pic=104", GENX_SUCCESS);
// -------------------------------------------------------------

    plate_yonet();

    TEST_ASSERT_BITS_HIGH(PLATE_LED_KIRMIZI_Pin, PLATE_LED_KIRMIZI_GPIO_Port->ODR);
    TEST_ASSERT_BITS_LOW(PLATE_LED_YESIL_Pin, PLATE_LED_YESIL_GPIO_Port->ODR);
}

/**
 * @brief SINGLE + normal direnç: normal resim ve yeşil LED
 */
void test_plate_yonet_platePage_singleNormal_updatesScreen(void) {
// -- Test için hazırlık adımları ------------------------------
    gAcikSayfa = UI_PAGE_PLATE;
    gPlate = PLATE_SINGLE;
    gAdc1DmaBuff[ADC_CH_PLATE_RES] = ADC_OHM_50;
    gFakeTickMs = 900U;
    genx_delay_Ignore();
    genx_sendNum_ExpectAndReturn(gNumBuff, sizeof(gNumBuff), "S18_plate_sec.n0.val=", 50, GENX_SUCCESS);
    genx_sendNum_ExpectAndReturn(gNumBuff, sizeof(gNumBuff), "S18_plate_sec.j2.val=", 25, GENX_SUCCESS);
    genx_sendCmd_ExpectAndReturn("S18_plate_sec.p2.pic=107", GENX_SUCCESS);
// -------------------------------------------------------------

    plate_yonet();

    TEST_ASSERT_BITS_HIGH(PLATE_LED_YESIL_Pin, PLATE_LED_YESIL_GPIO_Port->ODR);
    TEST_ASSERT_BITS_LOW(PLATE_LED_KIRMIZI_Pin, PLATE_LED_KIRMIZI_GPIO_Port->ODR);
}

/**
 * @brief Plate hatası varken plate sayfası güncellenmemeli
 */
void test_plate_yonet_platePage_errorActive_skipsPlatePageUpdate(void) {
// -- Test için hazırlık adımları ------------------------------
    gAcikSayfa = UI_PAGE_PLATE;
    gPlate = PLATE_SINGLE;
    gPlateError = 1U;
    gAdc1DmaBuff[ADC_CH_PLATE_RES] = ADC_OHM_51;
    gFakeTickMs = 900U;
    genx_delay_Ignore();
    genx_delay_Ignore();
// -------------------------------------------------------------

    plate_yonet();
}

/**
 * @brief Geçersiz plate değerinde yalnızca ohm değeri yazılmalı, progress bar ve resim gönderilmemeli
 */
void test_plate_yonet_platePage_invalidPlate_sendsOnlyOhm(void) {
// -- Test için hazırlık adımları ------------------------------
    gAcikSayfa = UI_PAGE_PLATE;
    gPlate = 42U;
    gAdc1DmaBuff[ADC_CH_PLATE_RES] = ADC_OHM_34;
    gFakeTickMs = 900U;
    genx_sendNum_ExpectAndReturn(gNumBuff, sizeof(gNumBuff), "S18_plate_sec.n0.val=", 34, GENX_SUCCESS);
    genx_delay_Ignore();
// -------------------------------------------------------------

    plate_yonet();
}