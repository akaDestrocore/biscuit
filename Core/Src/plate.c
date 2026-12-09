/**
 * ╔═══════════════════════════════════════════════════════════════════════╗
 * ║                              GENX-400HF-L                             ║
 * ╚═══════════════════════════════════════════════════════════════════════╝
 *
 * @file    plate.c
 * @brief   Hasta plakası direnç ölçümü, LED gösterimi ve plate hata sayfası
 *
 * @author  destrocore
 * @date    2026
 */

#include "genx.h"
#define LOG_TAG "plate"

/* ============================================================
 * Özel: modül sabitleri
 * ============================================================*/

 typedef struct {
    uint32_t son_tick;
    uint8_t dual_to_single;
    uint32_t son_plate;
    uint8_t son_asiri_direnc;
    UI_Page_e son_sayfa;
} Plate_State_t;

static Plate_State_t gPlateState = {
    .son_tick = 0U,
    .dual_to_single = 0U,
    .son_plate = 0U,
    .son_asiri_direnc = UINT8_MAX,
    .son_sayfa = UI_PAGE_BOOT
};

/**
 * @brief Plate direncini her 900 milisaniyede bir ölçer, limit uygular, ekranı günceller
 * @retval None
 */
void plate_yonet(void) {

    // Ana sayfaya her dönüşte resim yeniden gönderilsin
    if ((UI_PAGE_MAIN == gAcikSayfa) && (UI_PAGE_MAIN != gPlateState.son_sayfa)) {
        gPlateState.son_asiri_direnc = 0xFFU;
    }
    
    gPlateState.son_sayfa = gAcikSayfa;

    if ((HAL_GetTick() - gPlateState.son_tick) >= 900U) {
        
        float direnc = (float)gAdc1DmaBuff[ADC_CH_PLATE_RES];
        float ohmF;
        uint32_t ohm;
        uint8_t ohmYaz;
        uint8_t ohmPb;

        gPlateState.son_tick = HAL_GetTick();
        
        if (direnc > 4090.0f) { 
            
            direnc = 4090.0f; 
        }
        
        if (direnc < 150.0f) { 
            
            direnc = 150.0f; 
        }
        
        ohmF = (0.0000000265f * direnc * direnc * direnc) - (0.000076f * direnc * direnc) + (0.11f * direnc) - 22.0f;

        if (ohmF < 0.0f) {
            ohmF = 0.0f;
        }

        ohm = (uint32_t)ohmF;
        
        if (ohm > 200U) {
            
            ohm = 200U;
        }
        
        if ((ohm > 10U) && (ohm < 46U)) { 
            
            ohm -= 4U; 
        }

        ohmYaz = (uint8_t)ohm;
        ohmPb = (uint8_t)(ohm / 2U);

        // Plate temassızlığı
        if ((ohmYaz >= 100U) && (PLATE_DUAL == gPlate) && (0U == gPlate100Overresistance)) {
            
            gPlate100Overresistance = 1U;
            LOG_WRN("\x1b[1;33mÇiftli plaka: temas yok, %u ohm\x1b[0m", (unsigned)ohmYaz);
        }
        
        if ((ohmYaz <= 99U) && (ohmYaz >= 10U) && (1U == gPlate100Overresistance) && (PLATE_DUAL == gPlate)) {
            
            gPlate100Overresistance = 0U;
            gPlateState.dual_to_single = 0U;
            LOG_OK("Çiftli plaka: temas yenilendi, %u ohm", (unsigned)ohmYaz);
        }
        
        if ((ohmYaz <= 10U) && (PLATE_DUAL == gPlate) && (0U == gPlate100Overresistance)) {
            
            gPlate100Overresistance = 1U;
            gPlateState.dual_to_single = 1U;
            LOG_WRN("\x1b[1;33mÇiftli plaka seçildi ama okunan değer %u ohm: tekli plaka mı takılı?\x1b[0m", (unsigned)ohmYaz);
        }
        
        if ((ohmYaz >= 51U) && (PLATE_SINGLE == gPlate) && (0U == gPlate100Overresistance)) {
            
            gPlate100Overresistance = 1U;
            gPlateState.dual_to_single = 0U;
            LOG_WRN("\x1b[1;33mTekli plaka: temas yok, %u ohm\x1b[0m", (unsigned)ohmYaz);
        }
        
        if ((ohmYaz <= 50U) && (1U == gPlate100Overresistance) && (PLATE_SINGLE == gPlate)) {
            
            gPlate100Overresistance = 0U;
            gPlateState.dual_to_single = 0U;
            LOG_OK("\x1b[1;33mTekli plaka: temas yenilendi, %u ohm\x1b[0m", (unsigned)ohmYaz);
        }

        // Ana sayfada plate resmi ve LED
        if ((PLATE_DUAL == gPlate) || (PLATE_SINGLE == gPlate)) {
            
            const char *pKomut;

            genx_delay(10U);
            
            if (PLATE_DUAL == gPlate) {
                
                pKomut = (1U == gPlate100Overresistance) ? "S1_anasayfa.p1.pic=129" : "S1_anasayfa.p1.pic=130";
            } else {
                
                pKomut = (1U == gPlate100Overresistance) ? "S1_anasayfa.p1.pic=131" : "S1_anasayfa.p1.pic=132";
            }

            if ((UI_PAGE_MAIN == gAcikSayfa) && ((gPlate != gPlateState.son_plate) || (gPlate100Overresistance != gPlateState.son_asiri_direnc))) {
                
                (void)genx_sendCmd(pKomut);
                gPlateState.son_plate = gPlate;
                gPlateState.son_asiri_direnc = gPlate100Overresistance;
            }

            HAL_GPIO_WritePin(PLATE_LED_YESIL_GPIO_Port, PLATE_LED_YESIL_Pin, (1U == gPlate100Overresistance) ? GPIO_PIN_RESET : GPIO_PIN_SET);
            HAL_GPIO_WritePin(PLATE_LED_KIRMIZI_GPIO_Port, PLATE_LED_KIRMIZI_Pin, (1U == gPlate100Overresistance) ? GPIO_PIN_SET : GPIO_PIN_RESET);
            genx_delay(10U);
        }

        // Plate hata sayfası
        if ((ALARM_PLATE_ENABLE == gAlarmPlate) && (0U == gPlateError)) {
            
            gPlateError = 1U;
            (void)genx_setPage(UI_PAGE_ERROR);
            
            if (PLATE_DUAL == gPlate) {
                (void)genx_sendCmd((0U == gPlateState.dual_to_single) ? "t0.txt=\"ERROR-01\"" : "t0.txt=\"ERROR-03\"");
            }
            
            if (PLATE_SINGLE == gPlate) {
                (void)genx_sendCmd("t0.txt=\"ERROR-02\"");
            }
        }

        // Plate seçim sayfası
        if ((UI_PAGE_PLATE == gAcikSayfa) && (0U == gPlateError)) {
            
            (void)genx_sendNum(gNumBuff, sizeof(gNumBuff), "S18_plate_sec.n0.val=", (int16_t)ohmYaz);
            genx_delay(10U);

            if ((PLATE_DUAL == gPlate) || (PLATE_SINGLE == gPlate)) {
                
                const char *pPbKomut = (PLATE_DUAL == gPlate) ? "S18_plate_sec.j0.val=" : "S18_plate_sec.j2.val=";
                const char *pResim;

                if (PLATE_DUAL == gPlate) {
                    pResim = (1U == gPlate100Overresistance) ? "S18_plate_sec.p0.pic=106" : "S18_plate_sec.p0.pic=109";
                } else {
                    pResim = (1U == gPlate100Overresistance) ? "S18_plate_sec.p2.pic=104" : "S18_plate_sec.p2.pic=107";
                }

                (void)genx_sendNum(gNumBuff, sizeof(gNumBuff), pPbKomut, (int16_t)ohmPb);

                genx_delay(1U);
                
                (void)genx_sendCmd(pResim);

                HAL_GPIO_WritePin(PLATE_LED_YESIL_GPIO_Port, PLATE_LED_YESIL_Pin, (1U == gPlate100Overresistance) ? GPIO_PIN_RESET : GPIO_PIN_SET);
                HAL_GPIO_WritePin(PLATE_LED_KIRMIZI_GPIO_Port, PLATE_LED_KIRMIZI_Pin, (1U == gPlate100Overresistance) ? GPIO_PIN_SET : GPIO_PIN_RESET);
                
                genx_delay(50U);
            }
        }
    }
}