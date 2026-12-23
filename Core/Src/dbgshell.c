/**
 * @file    dbgshell.c
 * @brief   Debug log RX yolu üzerinde yer alan, read-only diagnostik terminal 
 *          (yalnızca DEBUG derlemelerinde vardır).
 *
 * @author  destrocore
 * @date    2026
 */

#include "dbglog.h"
#include "genx.h"

#if defined(DEBUG)

#include <string.h>

typedef void (*DbgShell_Handler_t)(uint32_t argc, char *ppArgv[]);

typedef struct {
    const char *pName;
    const char *pHelp;
    DbgShell_Handler_t pHandler;
} DbgShell_Cmd_t;

#define DBGSHELL_LINE_MAX	64U
#define DBGSHELL_ARGV_MAX 	4U
#define DBGSHELL_PROMPT		"genx> "


static char gLineBuff[DBGSHELL_LINE_MAX];
static uint32_t gLineLen = 0U;

/* ============================================================
 * Özel fonksiyon prototipleri
 * ============================================================*/
static void dbgShell_execute(void);
static void cbShell_help(uint32_t argc, char *ppArgv[]);
static void cbShell_clear(uint32_t argc, char *ppArgv[]);
static void cbShell_flags(uint32_t argc, char *ppArgv[]);
static void cbShell_adc(uint32_t argc, char *ppArgv[]);
static void cbShell_upload(uint32_t argc, char *ppArgv[]);


static const DbgShell_Cmd_t gCmdTable[] = {
    { "help", 	"komutları listele", 												cbShell_help 	},
	{ "clear", 	"terminali temizle", 												cbShell_clear	},
	{ "flags", 	"bayrak durumlarını yazdır", 										cbShell_flags 	},
	{ "adc", 	"gerçek zamandaki ADC değerlerini yazdır",							cbShell_adc 	},
	{ "upload",	"ekran yazılımını güncellemek için USART1'i USART3'e yönlendirir", 	cbShell_upload 	}
};

#define DBGSHELL_CMD_COUNT  ((uint32_t)(sizeof(gCmdTable) / sizeof(gCmdTable[0])))

/* ============================================================
 * Genel API
 * ============================================================*/

/**
 * @brief Ana döngüden çağrılmalı
 * @retval None
 */
void dbgShell_process(void) {

	int32_t byte = dbgPort_read();

    while (byte >= 0) {

		if ('\r' == byte) {
			
			dbg_print("\r\n");
			dbgShell_execute();
		} else if (('\b' == byte) || (0x7F == byte)) {
			
			if (gLineLen > 0U) {
				gLineLen--;
				dbg_print("\b \b");
			}
		} else if ((byte >= 0x20) && (byte <= 0x7E) && (gLineLen < (DBGSHELL_LINE_MAX - 1U))) {

            gLineBuff[gLineLen] = (char)byte;
            gLineLen++;
            dbg_print("%c", (int)byte);

        } else {
			//
        }

        byte = dbgPort_read();
	}
}


/* ============================================================
 * Özel fonksiyonlar
 * ============================================================*/
static void dbgShell_execute(void);
static void cbShell_help(uint32_t argc, char *ppArgv[]);

/**
 * @brief Satırı argümanlara böler ve eşleşen komutu çalıştırır
 * @retval None
 */
static void dbgShell_execute(void) {

	char *ppArgv[DBGSHELL_ARGV_MAX];
	char *pCur = gLineBuff;
	uint32_t argc = 0U;
	uint32_t i;
	bool isFound = false;

    gLineBuff[gLineLen] = '\0';
    gLineLen = 0U;

    while (('\0' != *pCur) && (argc < DBGSHELL_ARGV_MAX)) {

		while (' ' == *pCur) {
			
			*pCur = '\0';
			pCur++;
		}
		
		if ('\0' != *pCur) {
			
			ppArgv[argc] = pCur;
			argc++;
			
			while (('\0' != *pCur) && (' ' != *pCur)) {
				pCur++;
			}
		}
    }

    if (argc > 0U) {

	 	for (i = 0U; (i < DBGSHELL_CMD_COUNT) && (false == isFound); i++) {

			if (0 == strcmp(ppArgv[0], gCmdTable[i].pName)) {
				isFound = true;
				gCmdTable[i].pHandler(argc, ppArgv);
			}
		}
		
		if (false == isFound) {
			dbg_print("bilinmeyen komut '%s', 'help' deneyin\r\n", ppArgv[0]);
		}
    }

    dbg_print(DBGSHELL_PROMPT);
}

/**
 * @brief Shell komutu: komutları listele
 * @param argc Argüman sayısı
 * @param ppArgv Argümanlar
 * @retval None
 */
static void cbShell_help(uint32_t argc, char *ppArgv[]) {

	uint32_t i;

    (void)argc;
    (void)ppArgv;

    for (i = 0U; i < DBGSHELL_CMD_COUNT; i++) {

		dbg_print(" %-8s %s\r\n", gCmdTable[i].pName, gCmdTable[i].pHelp);
	}
}

/**
 * @brief Shell komutu: terminal ekranını temizle
 * @param argc Argüman sayısı
 * @param ppArgv Argümanlar
 * @retval None
 */
static void cbShell_clear(uint32_t argc, char *ppArgv[]) {

    (void)argc;
    (void)ppArgv;

    dbg_print("\033[2J\033[H");
}

/**
 * @brief SHell komutu: koruma bayrakları, HV hattı, sayfa ve plaka durumu
 * @param argc Argüman sayısı
 * @param ppArgv Argümanlar
 * @retval None
 */
static void cbShell_flags(uint32_t argc, char *ppArgv[]) {

    (void)argc;
    (void)ppArgv;

    dbg_print("gPedalError3=%u\r\ngPwrKoruma=%u\r\ngBiPwrKoruma=%u\r\ngMonoPwrKoruma=%u\r\ngBipolarKoruma=%u\r\ngMono1Koruma=%u\r\ngMono2Koruma=%u\r\n",
        (unsigned)gPedalError3, (unsigned)gPwrKoruma, (unsigned)gBiPwrKoruma, (unsigned)gMonoPwrKoruma,
		(unsigned)gBipolarKoruma, (unsigned)gMono1Koruma, (unsigned)gMono2Koruma);
    dbg_print("gHighVolt=%lu\r\ngAcikSayfa=%u\r\ngPlate=%lu\r\ngPlate100Overresistance=%u\r\ngAlarmPlate=%u\r\n",
		(unsigned long)gHighVolt, (unsigned)gAcikSayfa, (unsigned long)gPlate, (unsigned)gPlate100Overresistance, 
		(unsigned)gAlarmPlate);
}

/**
 * @brief Shell komutu: ADC kanalları
 * @param argc Argüman sayısı
 * @param ppArgv Argümanlar
 * @retval None
 */
static void cbShell_adc(uint32_t argc, char *ppArgv[]) {

    static const char *const pNames[ADC_CH_COUNT] = { "MONO", "PLATE", "POWER SUPPLY", "BIPOLAR", "NTC" };
    uint32_t i;

    (void)argc;
    (void)ppArgv;

    for (i = 0U; i < (uint32_t)ADC_CH_COUNT; i++) {
        dbg_print("  %-12s: %u\r\n", pNames[i], (unsigned)gAdc1DmaBuff[i]);
    }
}

/**
 * @brief Shell komutu: ekran güncelleme
 * @param argc Argüman sayısı
 * @param ppArgv Argümanlar
 * @retval None
 */
static void cbShell_upload(uint32_t argc, char *ppArgv[]) {
	
	(void)argc;
	(void)ppArgv;

    // TODO:
}

#endif /* DEBUG */