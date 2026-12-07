/**
 * @file    dbglog_ext.c
 * @brief   Optional debug extras: banner, reset cause, main loop monitor, hexdump
 *
 * @author  destrocore
 * @date    2026
 */

#include "genx.h"

#if defined(DEBUG)

#define LOG_TAG "dbg"

#define DBGLOG_LOOP_REPORT_MS   5000U
#define DBGLOG_HEXDUMP_MAX      64U

static uint32_t gLoopLastTick = 0U;
static uint32_t gLoopReportTick = 0U;
static uint32_t gLoopMaxMs = 0U;
static uint32_t gLoopCount = 0U;

/**
  * @brief Prints the firmware identification and the cause of the last reset, then clears the flags
  * @retval None
  */
void dbgLog_printBanner(void) {

    uint32_t csr = RCC->CSR;
    const char *pCause = "unknown";
    bool isAbnormal = true;

    LOG_INF("GENX-400HF-L debug log online");
#if defined(GIT_COMMIT_HASH)
    LOG_INF("git %s, built " __DATE__ " " __TIME__, GIT_COMMIT_HASH);
#else
    LOG_INF("built " __DATE__ " " __TIME__);
#endif

    if (0U != (csr & RCC_CSR_IWDGRSTF)) {
        pCause = "independent watchdog";
    } else if (0U != (csr & RCC_CSR_WWDGRSTF)) {
        pCause = "window watchdog";
    } else if (0U != (csr & RCC_CSR_LPWRRSTF)) {
        pCause = "low-power reset";
    } else if (0U != (csr & RCC_CSR_SFTRSTF)) {
        pCause = "software reset";
        isAbnormal = false;
    } else if (0U != (csr & RCC_CSR_PORRSTF)) {
        // BORRSTF is also set after POR, so POR is checked first
        pCause = "power-on";
        isAbnormal = false;
    } else if (0U != (csr & RCC_CSR_BORRSTF)) {
        pCause = "brown-out";
    } else if (0U != (csr & RCC_CSR_PINRSTF)) {
        pCause = "NRST pin";
        isAbnormal = false;
    } else {
        // keep "unknown"
    }

    if (true == isAbnormal) {
        LOG_WRN("reset cause: %s (RCC_CSR=0x%08lX)", pCause, (unsigned long)csr);
    } else {
        LOG_INF("reset cause: %s (RCC_CSR=0x%08lX)", pCause, (unsigned long)csr);
    }

    RCC->CSR |= RCC_CSR_RMVF;
}

/**
  * @brief Call once per main loop iteration: reports the longest iteration every DBGLOG_LOOP_REPORT_MS
  * @retval None
  */
void dbgLog_loopMonitor(void) {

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

    if ((now - gLoopReportTick) >= DBGLOG_LOOP_REPORT_MS) {

        LOG_DBG("loop: %lu iterations in %lu ms, longest %lu ms",
                (unsigned long)gLoopCount, (unsigned long)(now - gLoopReportTick), (unsigned long)gLoopMaxMs);

        gLoopReportTick = now;
        gLoopMaxMs = 0U;
        gLoopCount = 0U;
    }
}

/**
  * @brief Prints a buffer as hex, 16 bytes per line (clamped to DBGLOG_HEXDUMP_MAX)
  * @param pData Data to dump
  * @param len Data length in bytes
  * @retval None
  */
void dbgLog_hexdump(const uint8_t *pData, uint32_t len) {

    uint32_t total = (len > DBGLOG_HEXDUMP_MAX) ? DBGLOG_HEXDUMP_MAX : len;
    uint32_t i;

    LOG_DBG("hexdump, %lu byte(s)", (unsigned long)len);

    for (i = 0U; i < total; i++) {

        if (0U == (i % 16U)) {
            dbgLog_printf("%s%04lX: ", (0U == i) ? "" : "\r\n", (unsigned long)i);
        }

        dbgLog_printf("%02X ", (unsigned)pData[i]);
    }

    dbgLog_printf("\r\n");
}

#endif /* DEBUG */
