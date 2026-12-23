/**
 * @file    dbglog.c
 * @brief   nanoprintf doğrudan porta veri akışı sağlar
 *
 * @author  destrocore
 * @date    2026
 */

#include "dbglog.h"

#if defined(DEBUG)

#include <stdarg.h>
#include "nanoprintf.h"

#define DBGLOG_MIN_FREE 96U // portta yeterli alan yoksa, satırın tamamı atlanır

static uint32_t gDropped = 0U;

/**
 * @brief nanoprintf çıktı callback'i
 * @param c Gönderilecek olan karakter
 * @param pCtx Kullanılmıyor
 * @retval None
 */
static void cbDbg_putc(int c, void *pCtx) {
    (void)pCtx;
    (void)dbgPort_putc(c);
}

/**
 * @brief Akış aracını başlatır
 * @retval None
 */
void dbg_init(void) {

    gDropped = 0U;
    dbgPort_init();
}

/**
 * @brief Debug portuna `printf` ile veri gönderir. Port neredeyse dolduğunda, çağrının tamamını atlar
 * @param pFmt printf tarzı formatında
 * @retval None
 */
void dbg_print(const char *pFmt, ...) {

    va_list args;

    if (dbgPort_free() >= DBGLOG_MIN_FREE) {

        if (0U != gDropped) {
            (void)npf_pprintf(cbDbg_putc, NULL, "[log] %lu mesaj kayboldu\r\n", (unsigned long)gDropped);
            gDropped = 0U;
        }

        va_start(args, pFmt);
        (void)npf_vpprintf(cbDbg_putc, NULL, pFmt, args);
        va_end(args);

        dbgPort_flush();
    } else {
        gDropped = gDropped + 1U;
    }
}


#endif /* DEBUG */