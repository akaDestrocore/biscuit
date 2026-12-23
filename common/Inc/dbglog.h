/**
 * @file    dbglog.h
 * @brief   Minimal debug log shared by the application and the bootloader (DEBUG builds only)
 *
 * @author  destrocore
 * @date    2026
 *
 * @details Her .c dosyası başına #include kısmın altında #define LOG_TAG "etiket" şeklinde eklenir.
 *          Sadece log amaçlı olan değikenler #if defined(DEBUG) altında saklanmalı. Sadece log satırı 
 *          için var olan koşullar için LOG_xxx_IF() makroları kullanılmalı. Formatlanmada %f yok,  virgülden 
 *          sonraki sayılar yok (%.3s), %ll yok. %s argümanları kesinlikle NULL olmamalı.
 */

#ifndef DBGLOG_H
#define DBGLOG_H

#ifdef __cplusplus
extern "C" {
#endif

#if defined(DEBUG)

#include "stm32f4xx_hal.h"

// -- Ana fonksiyonlar ------------------------------------------
void dbg_init(void);
void dbg_print(const char *pFmt, ...) __attribute__((format(printf, 1, 2)));

// -- Her hedef için birer tane uygulama -------------------------
void dbgPort_init(void);
void dbgPort_putc(int c);
void dbgPort_flush(void);
uint32_t dbgPort_free(void);

// -- Sadece hedef uygulamada kullanılan -------------------------
void dbg_printBanner(void);
void dbg_loopMonitor(void);
void dbg_hexdump(const uint8_t *pData, uint32_t len);
void dbgShell_process(void);
int32_t dbgPort_read(void);
void dbg_irqHandler(void);

#define LOG_LINE(level, fmt, ...)   dbg_print("[%7lu] " level " " LOG_TAG ": " fmt "\r\n", (unsigned long)HAL_GetTick(), ##__VA_ARGS__)

#define LOG_ERR(...)                LOG_LINE("[HATA ]", __VA_ARGS__)
#define LOG_WRN(...)                LOG_LINE("[UYARI]", __VA_ARGS__)
#define LOG_OK(...)                 LOG_LINE("[ OK  ]", __VA_ARGS__)
#define LOG_INF(...)                LOG_LINE("[BİLGİ]", __VA_ARGS__)
#define LOG_DBG(...)                LOG_LINE("[DEBUG]", __VA_ARGS__)
#define LOG_ERR_IF(cond, ...)       do { if (cond) { LOG_ERR(__VA_ARGS__); } } while (0)
#define LOG_WRN_IF(cond, ...)       do { if (cond) { LOG_WRN(__VA_ARGS__); } } while (0)
#define LOG_HEX(pData, len)         dbg_hexdump((pData), (len))

#else

#define LOG_ERR(...)                ((void)0)
#define LOG_WRN(...)                ((void)0)
#define LOG_OK(...)                 ((void)0)
#define LOG_INF(...)                ((void)0)
#define LOG_DBG(...)                ((void)0)
#define LOG_ERR_IF(cond, ...)       ((void)0)
#define LOG_WRN_IF(cond, ...)       ((void)0)
#define LOG_HEX(pData, len)         ((void)0)

#endif /* DEBUG */

#ifdef __cplusplus
}
#endif

#endif /* DBGLOG_H */