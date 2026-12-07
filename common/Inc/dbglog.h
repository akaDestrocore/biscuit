/**
 * @file    dbglog.h
 * @brief   Minimal debug log shared by the application and the bootloader (DEBUG builds only)
 *
 * @author  destrocore
 * @date    2026
 *
 * @details Per .c file: #define LOG_TAG "plate" after the includes. Log from the main context only.
 *          A variable that exists only for a log line goes under #if defined(DEBUG).
 *          A condition that exists only for a log line uses LOG_xxx_IF().
 *          Formats: no %f, no precision (%.3s), no %ll; a %s argument must not be NULL.
 */

#ifndef DBGLOG_H
#define DBGLOG_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

#if defined(DEBUG)

#include "stm32f4xx_hal.h"

// -- Core (common/Src/dbglog.c) --------------------------------
void dbgLog_init(void);
void dbgLog_printf(const char *pFmt, ...) __attribute__((format(printf, 1, 2)));

// -- Port: one implementation per target ------------------------
void dbgLogPort_init(void);
void dbgLogPort_putc(int c);
void dbgLogPort_flush(void);
uint32_t dbgLogPort_free(void);

// -- Application only (Core/Src) --------------------------------
void dbgLog_printBanner(void);
void dbgLog_loopMonitor(void);
void dbgLog_hexdump(const uint8_t *pData, uint32_t len);
void dbgShell_process(void);
int32_t dbgLogPort_read(void);          // next received byte or -1
void dbgLogPort_irqHandler(void);

// ##__VA_ARGS__ is a GNU extension (the project is already gnu11)
#define LOG_LINE(level, fmt, ...)   dbgLog_printf("[%7lu] " level " " LOG_TAG ": " fmt "\r\n", (unsigned long)HAL_GetTick(), ##__VA_ARGS__)

#define LOG_ERR(...)                LOG_LINE("[FAILED ]", __VA_ARGS__)
#define LOG_WRN(...)                LOG_LINE("[WARNING]", __VA_ARGS__)
#define LOG_OK(...)                 LOG_LINE("[   OK  ]", __VA_ARGS__)
#define LOG_INF(...)                LOG_LINE("[ INFO  ]", __VA_ARGS__)
#define LOG_DBG(...)                LOG_LINE("[ DEBUG ]", __VA_ARGS__)
#define LOG_ERR_IF(cond, ...)       do { if (cond) { LOG_ERR(__VA_ARGS__); } } while (0)
#define LOG_WRN_IF(cond, ...)       do { if (cond) { LOG_WRN(__VA_ARGS__); } } while (0)
#define LOG_HEX(pData, len)         dbgLog_hexdump((pData), (len))

#define LOG_INIT()                  dbgLog_init()
#define LOG_BANNER()                dbgLog_printBanner()
#define LOG_LOOP()                  dbgLog_loopMonitor()
#define LOG_SHELL()                 dbgShell_process()

#else

#define LOG_ERR(...)                ((void)0)
#define LOG_WRN(...)                ((void)0)
#define LOG_OK(...)                 ((void)0)
#define LOG_INF(...)                ((void)0)
#define LOG_DBG(...)                ((void)0)
#define LOG_ERR_IF(cond, ...)       ((void)0)
#define LOG_WRN_IF(cond, ...)       ((void)0)
#define LOG_HEX(pData, len)         ((void)0)
#define LOG_INIT()                  ((void)0)
#define LOG_BANNER()                ((void)0)
#define LOG_LOOP()                  ((void)0)
#define LOG_SHELL()                 ((void)0)

#endif

#ifdef __cplusplus
}
#endif

#endif /* DBGLOG_H */
