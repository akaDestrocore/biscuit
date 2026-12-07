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

        LOG_ERR("Protection tripped: pedal3=%u pwr=%u biPwr=%u monoPwr=%u bipolar=%u mono1=%u mono2=%u | highVolt=%lu page=%u", 
                                (unsigned)gPedalError3, (unsigned)gPwrKoruma, (unsigned)gBiPwrKoruma, (unsigned)gMonoPwrKoruma,
                                                    (unsigned)gBipolarKoruma, (unsigned)gMono1Koruma, (unsigned)gMono2Koruma,
                                                    (unsigned long)gHighVolt, (unsigned)gAcikSayfa);

        if (1U == gPedalError3) {
            
            error_show("t0.txt=\"ERROR-04\"");
        
        } else if (1U == gPwrKoruma) {
            
            error_show("t0.txt=\"ERROR-10\"");
        
        } else if (1U == gBiPwrKoruma) {
            
            error_show("t0.txt=\"ERROR-08\"");
        
        } else if (1U == gMonoPwrKoruma) {
            
            error_show("t0.txt=\"ERROR-09\"");
        
        } else if (1U == gBipolarKoruma) {
            
            error_show("t0.txt=\"ERROR-05\"");
        
        } else if (1U == gMono1Koruma) {
            
            error_show("t0.txt=\"ERROR-06\"");
        
        } else {
            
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