/**
 * ╔═══════════════════════════════════════════════════════════════════════╗
 * ║                              GENX-400HF-L                             ║
 * ╚═══════════════════════════════════════════════════════════════════════╝
 *
 * @file    error.c
 * @brief   Hata sayfası gösterimi
 *
 * @author  destrocore
 * @date    2026
 */

#include "genx.h"
#define LOG_TAG "error"

/* ============================================================
 * Özel fonksiyon prototipleri
 * ============================================================*/
static void error_show(const char *pKomut);

/* ============================================================
 * Genel API
 * ============================================================*/

/**
 * @brief Koruma bayraklarını izler ve öncelik sırasına göre ilk hatayı bir kez gösterir
 * @retval None
 */
void error_yonet(void) {

    static bool yazildiMi = false;
    
    bool hata = (1U == gPedalError3) || (1U == gPwrKoruma) || (1U == gBiPwrKoruma) || (1U == gMonoPwrKoruma) \
                                    || (1U == gBipolarKoruma) || (1U == gMono1Koruma) || (1U == gMono2Koruma);

    if (false == hata) {
        
        yazildiMi = false;
    } else if ((false == yazildiMi) && (ALARM_PLATE_OFF == gAlarmPlate) && (UI_PAGE_ERROR != gAcikSayfa)) {
        
        yazildiMi = true;

        LOG_ERR("\x1b[1;30mKoruma devrede: pedal3=%u pwr=%u biPwr=%u monoPwr=%u bipolar=%u mono1=%u mono2=%u | highVolt=%lu page=%u\x1b[0m", 
                                (unsigned)gPedalError3, (unsigned)gPwrKoruma, (unsigned)gBiPwrKoruma, (unsigned)gMonoPwrKoruma,
                                                    (unsigned)gBipolarKoruma, (unsigned)gMono1Koruma, (unsigned)gMono2Koruma,
                                                    (unsigned long)gHighVolt, (unsigned)gAcikSayfa);

        if (1U == gPedalError3) {
            LOG_ERR("\x1b[35mERROR-04\x1b[0m");
            error_show("t0.txt=\"ERROR-04\"");
        
        } else if (1U == gPwrKoruma) {
            LOG_ERR("\x1b[35mERROR-10\x1b[0m");
            error_show("t0.txt=\"ERROR-10\"");
        
        } else if (1U == gBiPwrKoruma) {
            LOG_ERR("\x1b[35mERROR-08\x1b[0m");
            error_show("t0.txt=\"ERROR-08\"");
        
        } else if (1U == gMonoPwrKoruma) {
            LOG_ERR("\x1b[35mERROR-09\x1b[0m");
            error_show("t0.txt=\"ERROR-09\"");
        
        } else if (1U == gBipolarKoruma) {
            LOG_ERR("\x1b[35mERROR-05\x1b[0m");
            error_show("t0.txt=\"ERROR-05\"");
        
        } else if (1U == gMono1Koruma) {
            LOG_ERR("\x1b[35mERROR-06\x1b[0m");
            error_show("t0.txt=\"ERROR-06\"");
        
        } else {
            LOG_ERR("\x1b[35mERROR-07\x1b[0m");
            error_show("t0.txt=\"ERROR-07\"");
        }
    }
}

/* ================================================================
 * Yardımcı fonskiyonlar
 * ================================================================*/

/**
 * @brief Kayıtlı tüm kanalların Start bayraklarını kapatır, alarmı başlatır ve hata sayfasını gösterir
 * @param pKomut Hata metnini yazan Nextion komutu
 * @retval None
 */
static void error_show(const char *pKomut) {

    gDusukOncelikAlarm = 1U;
    genx_hepsiniDurdur();

    (void)genx_setPage(UI_PAGE_ERROR);
    (void)genx_sendCmd(pKomut);
}