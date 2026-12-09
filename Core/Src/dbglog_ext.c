/**
 * @file    dbglog_ext.c
 * @brief   Opsiyonel debug ekstraları
 *
 * @author  destrocore
 * @date    2026
 */

#include "dbglog.h"
#include "image.h"
#include <stdbool.h>

#if defined(DEBUG)

#define LOG_TAG "dbg"

#define LOG_LOOP_REPORT_MS  5000U
#define DBG_HEXDUMP_MAX     64U

static uint32_t gLoopLastTick = 0U;
static uint32_t gLoopReportTick = 0U;
static uint32_t gLoopMaxMs = 0U;
static uint32_t gLoopCount = 0U;

/**
 * @brief Cihazın yazılımının iklendirme bilgisini ve son sıfırlamanın nedenini yazdırır, 
 *      ardından bayrakları temizler.
 * @retval None
 */
void dbg_printBanner(void) {

    uint32_t csr = RCC->CSR;
    const char *pCause = "bilinmiyor";
    bool isAbnormal = true;

    LOG_INF("GENX-400HF-L debug log başlatıldı");
    LOG_INF("git %s, built " __DATE__ " " __TIME__, (*(const Image_Hdr_t *)APP_ADDR).git_sha);

    if (0U != (csr & RCC_CSR_IWDGRSTF)) {
        pCause = "bağımsız watchdog";
    } else if (0U != (csr & RCC_CSR_WWDGRSTF)) {
        pCause = "window watchdog";
    } else if (0U != (csr & RCC_CSR_LPWRRSTF)) {
        pCause = "low-power sıfırlaması";
    } else if (0U != (csr & RCC_CSR_SFTRSTF)) {
        pCause = "yazılımsal sıfırlama";
        isAbnormal = false;
    } else if (0U != (csr & RCC_CSR_PORRSTF)) {
        pCause = "açılma";
        isAbnormal = false;
    } else if (0U != (csr & RCC_CSR_BORRSTF)) {
        pCause = "gerilim düşümü";
    } else if (0U != (csr & RCC_CSR_PINRSTF)) {
        pCause = "NRST pini";
        isAbnormal = false;
    } else {
        // bilinmiyor
    }

    if (true == isAbnormal) {

        LOG_WRN("sıfırlanma sebebi: %s (RCC_CSR=0x%08lX)", pCause, (unsigned long)csr);
    } else {

        LOG_INF("sıfırlanma sebebi: %s (RCC_CSR=0x%08lX)", pCause, (unsigned long)csr);
    }

    RCC->CSR |= RCC_CSR_RMVF;
}

/**
 * @brief Her ana döngü cycle'ında bir kez çağırılır. LOG_LOOP_REPORT_MS süresi dolduğunda en uzun süren cycleiı rapor eder.
 * @retval None
 */
void dbg_loopMonitor(void) {

    uint32_t now = HAL_GetTick();
    uint32_t delta;

    if (0U == gLoopReportTick) {
        gLoopReportTick = now;
        gLoopLastTick = now;
    }

    delta = now - gLoopLastTick;
    gLoopLastTick = now;
    gLoopCount = gLoopCount + 1U;

    if (delta > gLoopMaxMs) {
        gLoopMaxMs = delta;
    }

    if ((now - gLoopReportTick) >= LOG_LOOP_REPORT_MS) {

        LOG_DBG("döngü: %lu ms'de %lu iterasyon, en uzun olanı %lu ms",
                (unsigned long)(now - gLoopReportTick), (unsigned long)gLoopCount, (unsigned long)gLoopMaxMs);

        gLoopReportTick = now;
        gLoopMaxMs = 0U;
        gLoopCount = 0U;
    }
}

/**
 * @brief Bir bufferı hex biçimde, her satırda 16 bayt olacak şekilde yazdırır 
 * @param pData Data to dump
 * @param len Data length in bytes
 * @retval None
 */
void dbg_hexdump(const uint8_t *pData, uint32_t len) {

    uint32_t total = (len > DBG_HEXDUMP_MAX) ? DBG_HEXDUMP_MAX : len;
    uint32_t i;

    LOG_DBG("hexdump, %lu bayt", (unsigned long)len);

    for (i = 0U; i < total; i++) {

        if (0U == (i % 16U)) {
            dbg_print("%s%04lX: ", (0U == i) ? "" : "\r\n", (unsigned long)i);
        }

        dbg_print("%02X ", (unsigned)pData[i]);
    }

    dbg_print("\r\n");
}

#endif /* DEBUG */
