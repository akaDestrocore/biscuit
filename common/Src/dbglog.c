/**
 * @file    dbglog.c
 * @brief   Minimal debug log core: nanoprintf streams straight into the port
 *
 * @author  destrocore
 * @date    2026
 */

#include "dbglog.h"

#if defined(DEBUG)

// MISRA C:2012 deviation, debug builds only: Rule 17.1 (<stdarg.h>)
#include <stdarg.h>

#define NANOPRINTF_VISIBILITY_STATIC
#define NANOPRINTF_USE_FIELD_WIDTH_FORMAT_SPECIFIERS 1
#define NANOPRINTF_USE_PRECISION_FORMAT_SPECIFIERS   0
#define NANOPRINTF_USE_LARGE_FORMAT_SPECIFIERS       0
#define NANOPRINTF_USE_FLOAT_FORMAT_SPECIFIERS       0
#define NANOPRINTF_USE_BINARY_FORMAT_SPECIFIERS      0
#define NANOPRINTF_USE_WRITEBACK_FORMAT_SPECIFIERS   0
#define NANOPRINTF_IMPLEMENTATION
#include "nanoprintf.h"

#define DBGLOG_MIN_FREE     96U     // a call is skipped as a whole if the port has less room

static uint32_t gDropped = 0U;

/**
  * @brief nanoprintf output callback
  * @param c Character to send
  * @param pCtx Unused
  * @retval None
  */
static void cbDbgLog_putc(int c, void *pCtx) {

    (void)pCtx;
    dbgLogPort_putc(c);
}

/**
  * @brief Starts the transport
  * @retval None
  */
void dbgLog_init(void) {

    gDropped = 0U;
    dbgLogPort_init();
}

/**
  * @brief printf into the debug port. Skips the whole call when the port is nearly full.
  * @param pFmt printf-style format
  * @retval None
  */
void dbgLog_printf(const char *pFmt, ...) {

    va_list args;

    if (dbgLogPort_free() >= DBGLOG_MIN_FREE) {

        if (0U != gDropped) {
            (void)npf_pprintf(cbDbgLog_putc, NULL, "[log] %lu message(s) lost\r\n", (unsigned long)gDropped);
            gDropped = 0U;
        }

        va_start(args, pFmt);
        (void)npf_vpprintf(cbDbgLog_putc, NULL, pFmt, args);
        va_end(args);

        dbgLogPort_flush();
    } else {
        gDropped = gDropped + 1U;
    }
}

#endif /* DEBUG */
