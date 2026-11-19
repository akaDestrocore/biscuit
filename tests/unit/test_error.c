/**
 * @file   test_error.c
 * @brief  Core/Src/error.c için host tarafında çalışan birim testleri.
 *
 * @details error.c doğrudan include edilir (beyaz kutu): statik error_show() ve koruma bayrakları
 *          testler tarafından okunup değiştirilebilir.
 */

#include "unity.h"

#include <string.h>
#include <stdint.h>
#include <stddef.h>

#include "error.c"
#include "mock_core.h"

/* =========================================================================
 * error.c'nin beklediği değişkenler
 * ========================================================================= */

uint8_t gPedalError3;
uint8_t gPwrKoruma;
uint8_t gBiPwrKoruma;
uint8_t gMonoPwrKoruma;
uint8_t gBipolarKoruma;
uint8_t gMono1Koruma;
uint8_t gMono2Koruma;
uint8_t gAlarmPlate;
uint8_t gDusukOncelikAlarm;
UI_Page_e gAcikSayfa;

/* =========================================================================
 * Yardımcı fonksiyonlar
 * ========================================================================= */

/**
 * @brief Hata gösterimi için beklenen çağrıları sırayla hazırlar
 * @param pKomut Hata metnini yazan beklenen Nextion komutu
 * @retval None
 */
static void expectErrorDisplay(const char *pKomut) {

    // Sıra önemli: tüm kanalları durdur -> hata sayfası -> hata metni
    genx_hepsiniDurdur_Expect();
    genx_setPage_ExpectAndReturn(UI_PAGE_ERROR, GENX_SUCCESS);
    genx_sendCmd_ExpectAndReturn(pKomut, GENX_SUCCESS);
}

/* =========================================================================
 * setUp / tearDown
 * ========================================================================= */

void setUp(void) {

    gPedalError3 = 0U;
    gPwrKoruma = 0U;
    gBiPwrKoruma = 0U;
    gMonoPwrKoruma = 0U;
    gBipolarKoruma = 0U;
    gMono1Koruma = 0U;
    gMono2Koruma = 0U;
    gAlarmPlate = ALARM_PLATE_OFF;
    gDusukOncelikAlarm = 0U;
    gAcikSayfa = UI_PAGE_MAIN;

    // Hata yokken çağrı statik yazildiMi bayrağını false yapar, mock çağrısı olmaz
    error_yonet();
}

void tearDown(void) {

}

/* =========================================================================
 * error_yonet() testleri
 * ========================================================================= */

/**
 * @brief Hiçbir koruma bayrağı yokken hiçbir işlem yapılmamalı
 */
void test_error_yonet_noFlags_doesNothing(void) {

    error_yonet();

    TEST_ASSERT_EQUAL(0U, gDusukOncelikAlarm);
}

/**
 * @brief Pedal hatası (ERROR-04) tüm diğer hatalardan öncelikli olmalı
 */
void test_error_yonet_pedalError3_showsError04WithHighestPriority(void) {
// -- Test için hazırlık adımları ------------------------------
    gPedalError3 = 1U;
    gPwrKoruma = 1U;
    gBiPwrKoruma = 1U;
    gMonoPwrKoruma = 1U;
    gBipolarKoruma = 1U;
    gMono1Koruma = 1U;
    gMono2Koruma = 1U;
    expectErrorDisplay("t0.txt=\"ERROR-04\"");
// -------------------------------------------------------------

    error_yonet();

    TEST_ASSERT_EQUAL(1U, gDusukOncelikAlarm);
}

/**
 * @brief Besleme koruması (ERROR-10), pedal hatası dışındaki tüm hatalardan öncelikli olmalı
 */
void test_error_yonet_pwrKoruma_showsError10(void) {
// -- Test için hazırlık adımları ------------------------------
    gPwrKoruma = 1U;
    gBiPwrKoruma = 1U;
    gMonoPwrKoruma = 1U;
    gBipolarKoruma = 1U;
    gMono1Koruma = 1U;
    gMono2Koruma = 1U;
    expectErrorDisplay("t0.txt=\"ERROR-10\"");
// -------------------------------------------------------------

    error_yonet();

    TEST_ASSERT_EQUAL(1U, gDusukOncelikAlarm);
}

/**
 * @brief Bipolar güç koruması (ERROR-08), alt öncelikli hatalardan önce gösterilmeli
 */
void test_error_yonet_biPwrKoruma_showsError08(void) {
// -- Test için hazırlık adımları ------------------------------
    gBiPwrKoruma = 1U;
    gMonoPwrKoruma = 1U;
    gBipolarKoruma = 1U;
    gMono1Koruma = 1U;
    gMono2Koruma = 1U;
    expectErrorDisplay("t0.txt=\"ERROR-08\"");
// -------------------------------------------------------------

    error_yonet();

    TEST_ASSERT_EQUAL(1U, gDusukOncelikAlarm);
}

/**
 * @brief Mono güç koruması (ERROR-09), alt öncelikli hatalardan önce gösterilmeli
 */
void test_error_yonet_monoPwrKoruma_showsError09(void) {
// -- Test için hazırlık adımları ------------------------------
    gMonoPwrKoruma = 1U;
    gBipolarKoruma = 1U;
    gMono1Koruma = 1U;
    gMono2Koruma = 1U;
    expectErrorDisplay("t0.txt=\"ERROR-09\"");
// -------------------------------------------------------------

    error_yonet();

    TEST_ASSERT_EQUAL(1U, gDusukOncelikAlarm);
}

/**
 * @brief Bipolar koruması (ERROR-05), Mono1 ve Mono2 hatalarından önce gösterilmeli
 */
void test_error_yonet_bipolarKoruma_showsError05(void) {
// -- Test için hazırlık adımları ------------------------------
    gBipolarKoruma = 1U;
    gMono1Koruma = 1U;
    gMono2Koruma = 1U;
    expectErrorDisplay("t0.txt=\"ERROR-05\"");
// -------------------------------------------------------------

    error_yonet();

    TEST_ASSERT_EQUAL(1U, gDusukOncelikAlarm);
}

/**
 * @brief Mono1 koruması (ERROR-06), Mono2 hatasından önce gösterilmeli
 */
void test_error_yonet_mono1Koruma_showsError06(void) {
// -- Test için hazırlık adımları ------------------------------
    gMono1Koruma = 1U;
    gMono2Koruma = 1U;
    expectErrorDisplay("t0.txt=\"ERROR-06\"");
// -------------------------------------------------------------

    error_yonet();

    TEST_ASSERT_EQUAL(1U, gDusukOncelikAlarm);
}

/**
 * @brief Yalnızca Mono2 koruması varsa ERROR-07 gösterilmeli
 */
void test_error_yonet_mono2Koruma_showsError07(void) {
// -- Test için hazırlık adımları ------------------------------
    gMono2Koruma = 1U;
    expectErrorDisplay("t0.txt=\"ERROR-07\"");
// -------------------------------------------------------------

    error_yonet();

    TEST_ASSERT_EQUAL(1U, gDusukOncelikAlarm);
}

/**
 * @brief Bayrak değeri 1 dışındaysa (bozuk veri) hata sayılmamalı
 */
void test_error_yonet_flagValueNotOne_isIgnored(void) {
// -- Test için hazırlık adımları ------------------------------
    gPedalError3 = 2U;
    gPwrKoruma = 2U;
    gBiPwrKoruma = 2U;
    gMonoPwrKoruma = 2U;
    gBipolarKoruma = 2U;
    gMono1Koruma = 2U;
    gMono2Koruma = 2U;
// -------------------------------------------------------------

    error_yonet();

    TEST_ASSERT_EQUAL(0U, gDusukOncelikAlarm);
}

/**
 * @brief Hata devam ederken hata sayfası tekrar gösterilmemeli
 */
void test_error_yonet_errorStillActive_isShownOnlyOnce(void) {
// -- Test için hazırlık adımları ------------------------------
    gPwrKoruma = 1U;
    expectErrorDisplay("t0.txt=\"ERROR-10\"");
// -------------------------------------------------------------

    error_yonet();
    error_yonet();
    error_yonet();
}

/**
 * @brief Hata gösterilirken yeni bir hata gelirse ikinci kez gösterilmemeli
 */
void test_error_yonet_secondErrorWhileShown_isNotShownAgain(void) {
// -- Test için hazırlık adımları ------------------------------
    gPwrKoruma = 1U;
    expectErrorDisplay("t0.txt=\"ERROR-10\"");
// -------------------------------------------------------------

    error_yonet();

    gMono1Koruma = 1U;
    error_yonet();
}

/**
 * @brief Bayraklar temizlenip hata yeniden oluşursa tekrar gösterilmeli
 */
void test_error_yonet_errorClearedThenRaisedAgain_isShownAgain(void) {
// -- Test için hazırlık adımları ------------------------------
    gPwrKoruma = 1U;
    expectErrorDisplay("t0.txt=\"ERROR-10\"");
// -------------------------------------------------------------

    error_yonet();

    gPwrKoruma = 0U;
    error_yonet();

    gMono1Koruma = 1U;
    expectErrorDisplay("t0.txt=\"ERROR-06\"");

    error_yonet();
}

/**
 * @brief Plate alarmı OFF değilken gösterim ertelenmeli, OFF olunca gösterilmeli
 */
void test_error_yonet_plateAlarmActive_defersDisplay(void) {
// -- Test için hazırlık adımları ------------------------------
    gMono1Koruma = 1U;
    gAlarmPlate = ALARM_PLATE_ENABLE;
// -------------------------------------------------------------

    error_yonet();
    TEST_ASSERT_EQUAL(0U, gDusukOncelikAlarm);

    gAlarmPlate = ALARM_PLATE_DISABLE;
    error_yonet();
    TEST_ASSERT_EQUAL(0U, gDusukOncelikAlarm);

    gAlarmPlate = ALARM_PLATE_OFF;
    expectErrorDisplay("t0.txt=\"ERROR-06\"");

    error_yonet();
    TEST_ASSERT_EQUAL(1U, gDusukOncelikAlarm);
}

/**
 * @brief Hata sayfası zaten açıkken tekrar açılmamalı, sayfa kapanınca hata hala varsa gösterilmeli
 */
void test_error_yonet_errorPageOpen_defersDisplay(void) {
// -- Test için hazırlık adımları ------------------------------
    gMono2Koruma = 1U;
    gAcikSayfa = UI_PAGE_ERROR;
// -------------------------------------------------------------

    error_yonet();
    TEST_ASSERT_EQUAL(0U, gDusukOncelikAlarm);

    gAcikSayfa = UI_PAGE_MAIN;
    expectErrorDisplay("t0.txt=\"ERROR-07\"");

    error_yonet();
    TEST_ASSERT_EQUAL(1U, gDusukOncelikAlarm);
}

/**
 * @brief Ertelenen hata, gösterilmeden önce temizlenirse hiç gösterilmemeli
 */
void test_error_yonet_deferredErrorCleared_isNeverShown(void) {
// -- Test için hazırlık adımları ------------------------------
    gMono1Koruma = 1U;
    gAlarmPlate = ALARM_PLATE_ENABLE;
// -------------------------------------------------------------

    error_yonet();

    gMono1Koruma = 0U;
    error_yonet();

    gAlarmPlate = ALARM_PLATE_OFF;
    error_yonet();

    TEST_ASSERT_EQUAL(0U, gDusukOncelikAlarm);
}

/* =========================================================================
 * error_show() testleri
 * ========================================================================= */

/**
 * @brief Alarm bayrağı açılmalı, kanallar durdurulmalı, hata sayfası ve metni sırayla gönderilmeli
 */
void test_error_show_setsAlarmStopsChannelsAndShowsPage(void) {
// -- Test için hazırlık adımları ------------------------------
    gDusukOncelikAlarm = 0U;
    expectErrorDisplay("t0.txt=\"TEST\"");
// -------------------------------------------------------------

    error_show("t0.txt=\"TEST\"");

    TEST_ASSERT_EQUAL(1U, gDusukOncelikAlarm);
}
