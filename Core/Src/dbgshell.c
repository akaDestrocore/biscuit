/**
 * @file    dbgshell.c
 * @brief   Read-only diagnostic command line on top of the debug log RX path (debug builds only).
 *          Do not add commands that enable RF output or change power settings.
 *
 * @author  destrocore
 * @date    2026
 */

#include "genx.h"

#if defined(DEBUG)

#include <string.h>

#define DBGSHELL_LINE_MAX   64U
#define DBGSHELL_ARGV_MAX   4U
#define DBGSHELL_PROMPT     "> "

typedef void (*DbgShell_Handler_t)(uint32_t argc, char *ppArgv[]);

typedef struct {
    const char *pName;
    const char *pHelp;
    DbgShell_Handler_t pHandler;
} DbgShell_Cmd_t;

static char gLineBuff[DBGSHELL_LINE_MAX];
static uint32_t gLineLen = 0U;

// -- Private function prototypes ---------------------------------
static void dbgShell_execute(void);
static void cbShell_help(uint32_t argc, char *ppArgv[]);
static void cbShell_uptime(uint32_t argc, char *ppArgv[]);
static void cbShell_flags(uint32_t argc, char *ppArgv[]);
static void cbShell_adc(uint32_t argc, char *ppArgv[]);
static void cbShell_reset(uint32_t argc, char *ppArgv[]);

static const DbgShell_Cmd_t gCmdTable[] = {
    { "help",   "list commands",                    cbShell_help   },
    { "uptime", "time since reset",                 cbShell_uptime },
    { "flags",  "protection flags, HV rail, page",  cbShell_flags  },
    { "adc",    "raw ADC channels",                 cbShell_adc    },
    { "reset",  "software reset",                   cbShell_reset  }
};

#define DBGSHELL_CMD_COUNT  ((uint32_t)(sizeof(gCmdTable) / sizeof(gCmdTable[0])))

/**
  * @brief Call from the main loop: reads typed bytes, echoes them, runs a command on Enter
  * @retval None
  */
void dbgShell_process(void) {

    int32_t byte = dbgLogPort_read();

    while (byte >= 0) {

        if ('\r' == byte) {

            dbgLog_printf("\r\n");
            dbgShell_execute();

        } else if (('\b' == byte) || (0x7F == byte)) {

            if (gLineLen > 0U) {
                gLineLen--;
                dbgLog_printf("\b \b");
            }

        } else if ((byte >= 0x20) && (byte <= 0x7E) && (gLineLen < (DBGSHELL_LINE_MAX - 1U))) {

            gLineBuff[gLineLen] = (char)byte;
            gLineLen++;
            dbgLog_printf("%c", (int)byte);

        } else {
            // ignore LF and everything else
        }

        byte = dbgLogPort_read();
    }
}

/**
  * @brief Splits the line into arguments in place and runs the matching command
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
            dbgLog_printf("unknown command '%s', try 'help'\r\n", ppArgv[0]);
        }
    }

    dbgLog_printf(DBGSHELL_PROMPT);
}

/**
  * @brief Shell command: list the commands
  * @param argc Argument count
  * @param ppArgv Arguments
  * @retval None
  */
static void cbShell_help(uint32_t argc, char *ppArgv[]) {

    uint32_t i;

    (void)argc;
    (void)ppArgv;

    for (i = 0U; i < DBGSHELL_CMD_COUNT; i++) {
        dbgLog_printf("  %-8s %s\r\n", gCmdTable[i].pName, gCmdTable[i].pHelp);
    }
}

/**
  * @brief Shell command: time since reset
  * @param argc Argument count
  * @param ppArgv Arguments
  * @retval None
  */
static void cbShell_uptime(uint32_t argc, char *ppArgv[]) {

    uint32_t tick = HAL_GetTick();

    (void)argc;
    (void)ppArgv;

    dbgLog_printf("up %lu.%03lu s\r\n", (unsigned long)(tick / 1000U), (unsigned long)(tick % 1000U));
}

/**
  * @brief Shell command: protection flags, HV rail, page and plate state
  * @param argc Argument count
  * @param ppArgv Arguments
  * @retval None
  */
static void cbShell_flags(uint32_t argc, char *ppArgv[]) {

    (void)argc;
    (void)ppArgv;

    dbgLog_printf("pedal3=%u pwr=%u biPwr=%u monoPwr=%u bipolar=%u mono1=%u mono2=%u\r\n",
                  (unsigned)gPedalError3, (unsigned)gPwrKoruma, (unsigned)gBiPwrKoruma, (unsigned)gMonoPwrKoruma,
                  (unsigned)gBipolarKoruma, (unsigned)gMono1Koruma, (unsigned)gMono2Koruma);
    dbgLog_printf("highVolt=%lu page=%u plate=%lu over=%u alarmPlate=%u\r\n",
                  (unsigned long)gHighVolt, (unsigned)gAcikSayfa, (unsigned long)gPlate,
                  (unsigned)gPlate100Overresistance, (unsigned)gAlarmPlate);
}

/**
  * @brief Shell command: raw ADC channels
  * @param argc Argument count
  * @param ppArgv Arguments
  * @retval None
  */
static void cbShell_adc(uint32_t argc, char *ppArgv[]) {

    static const char *const pNames[ADC_CH_COUNT] = { "mono", "plate", "hv", "bipolar", "ntc" };
    uint32_t i;

    (void)argc;
    (void)ppArgv;

    for (i = 0U; i < (uint32_t)ADC_CH_COUNT; i++) {
        dbgLog_printf("  %-8s %u\r\n", pNames[i], (unsigned)gAdc1DmaBuff[i]);
    }
}

/**
  * @brief Shell command: software reset
  * @param argc Argument count
  * @param ppArgv Arguments
  * @retval None
  */
static void cbShell_reset(uint32_t argc, char *ppArgv[]) {

    (void)argc;
    (void)ppArgv;

    dbgLog_printf("resetting...\r\n");
    HAL_Delay(20U);     // let the TX ring drain
    NVIC_SystemReset();
}

#endif /* DEBUG */
