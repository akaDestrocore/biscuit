/**
 * ╔═══════════════════════════════════════════════════════════════════════╗
 * ║                              GENX-400HF-L                             ║
 * ╚═══════════════════════════════════════════════════════════════════════╝
 *
 * @file    touch.c
 * @brief   Dokunmatik olayları, ayar sayfaları ve kayıtlı programın yüklenmesi
 *
 * @author  destrocore
 * @date    2026
 */

#include "genx.h"
#define LOG_TAG "touch"

/* ============================================================
 * Özel: modül sabitleri
 * ============================================================*/
static uint8_t gVeriKayit = 1U;
static uint8_t gVolumeData = 4U;
static bool gAcilisYukle = true;

// -- Açılışta ekranın hafızasından okunması gereken değişkenler
typedef struct {
    const char *pGetCmd;
    void *pDst;
    uint16_t size;
} Get_Eeprom_t;

static const Get_Eeprom_t gSaveSteps[] = {
    { "get S2_m1_cut_watt.USER_VALUE.val",	&gMono1Cut.runtime.user_watt,       sizeof(gMono1Cut.runtime.user_watt)     },
    { "get S3_m1_cut_mod.USER_MODE.val",	&gMono1Cut.runtime.user_mode,       sizeof(gMono1Cut.runtime.user_mode)     },
    { "get S4_m1_cog_watt.USER_VALUE.val", 	&gMono1Coag.runtime.user_watt,      sizeof(gMono1Coag.runtime.user_watt)    },
    { "get S5_m1_cog_mod.USER_MODE.val",   	&gMono1Coag.runtime.user_mode, 	    sizeof(gMono1Coag.runtime.user_mode)    },
	{ "get S6_m2_cut_watt.USER_VALUE.val", 	&gMono2Cut.runtime.user_watt, 	    sizeof(gMono2Cut.runtime.user_watt)     },
	{ "get S7_m2_cut_mod.USER_MODE.val", 	&gMono2Cut.runtime.user_mode,       sizeof(gMono2Cut.runtime.user_mode)     },
	{ "get S8_m2_cog_watt.USER_VALUE.val",	&gMono2Coag.runtime.user_watt,	    sizeof(gMono2Coag.runtime.user_watt)    },
	{ "get S9_m2_cog_mod.USER_MODE.val",	&gMono2Coag.runtime.user_mode,	    sizeof(gMono2Coag.runtime.user_mode)    },
	{ "get S10_b1_cut_wat.USER_VALUE.val",	&gBipolar1Cut.runtime.user_watt,    sizeof(gBipolar1Cut.runtime.user_watt)  },
	{ "get S12_b1_cut_mod.USER_MODE.val",	&gBipolar1Cut.runtime.user_mode,	sizeof(gBipolar1Cut.runtime.user_mode)  },
	{ "get S11_b1_cog_wat.USER_VALUE.val",	&gBipolar1Coag.runtime.user_watt,   sizeof(gBipolar1Coag.runtime.user_watt) },
	{ "get S13_b1_cog_mod.USER_MODE.val",	&gBipolar1Coag.runtime.user_mode,	sizeof(gBipolar1Coag.runtime.user_mode)	},
	{ "get S14_b2_cut_wat.USER_VALUE.val",	&gBipolar2Cut.runtime.user_watt,	sizeof(gBipolar2Cut.runtime.user_watt)	},
	{ "get S16_b2_cut_mod.USER_MODE.val",	&gBipolar2Cut.runtime.user_mode,	sizeof(gBipolar2Cut.runtime.user_mode)	},
	{ "get S15_b2_cog_wat.USER_VALUE.val",	&gBipolar2Coag.runtime.user_watt,	sizeof(gBipolar2Coag.runtime.user_watt)	},
	{ "get S17_b2_cog_mod.USER_MODE.val",	&gBipolar2Coag.runtime.user_mode,	sizeof(gBipolar2Coag.runtime.user_mode)	},
    { "get S18_plate_sec.USER_PLATE.val",  	&gPlate,         	                sizeof(gPlate)				            },
    { "get S25_ses_ayar.SES_VERI.val",     	&gSesVeri,       	                sizeof(gSesVeri)			            },
    { "get S31_endo_ayar.CUT_KADEME.val",	&gEndoCutKademe,	                sizeof(gEndoCutKademe)		            },
	{ "get S31_endo_ayar.COAG_KADEME.val",	&gEndoCoagKademe,	                sizeof(gEndoCoagKademe)		            },
	{ "get S31_endo_ayar.CUT_SURE.val",		&gEndoCutSure,		                sizeof(gEndoCutSure)		            },
	{ "get S31_endo_ayar.COAG_SURE.val",	&gEndoCoagSure,		                sizeof(gEndoCoagSure)		            }
};

#define VAR_COUNT ((uint8_t)(sizeof(gSaveSteps) / sizeof(gSaveSteps[0])))

/* ============================================================
 * Özel fonksiyon prototipleri
 * ============================================================*/
static void touch_basmaOlayi(uint16_t objName);
static void touch_tumPedalKapat(Pedal_e haric);
static void touch_monoWattOk(Monopolar_Handle_t *pH);
static void touch_polGuncelle(void);
static void touch_monoModOk(Monopolar_Handle_t *pH);
static void touch_sesUygula(uint8_t seviye);
static void touch_veriKayitOku(void);
static void touch_modDogrula(void);
static void touch_bipolarWattOk(Bipolar_Handle_t *pH);
static void touch_bipolarSayfaDonus(const Bipolar_Handle_t *pH);
static bool touch_bipolarWattKontrol(const Bipolar_Handle_t *pH);
static void touch_bipolarRoleUygula(void);
static void touch_bipolarCoagModUygula(Bipolar_Handle_t *pH);
static void touch_varsayilanModYaz(const char *pVar, uint32_t varsayilanMod);
static void touch_autoStartIptal(Bipolar_Handle_t *pH, const char *pCmd);

/* ============================================================
 * Genel API
 * ============================================================*/

 /**
 * @brief Gelen dokunmatik frame'leri işler, gerekirse program yüklemeyi çalıştırır
 * @retval None
 */
void touch_yonet(void) {

    Nextion_Frame_t frame;

    (void)memset(&frame, 0x00U, sizeof(Nextion_Frame_t));

    while (NEXTION_STATUS_OK == nextion_readFrame(&frame)) {

        if (NEXTION_FRAME_TOUCH == frame.type) {

            uint16_t objName = NEXTION_TOUCH_KEY(frame.data[0], frame.data[1]);

            gAcikSayfa = (UI_Page_e)frame.data[0];
            // LOG_DBG("sayfa %u nesne %u %s", (unsigned)frame.data[0], (unsigned)frame.data[1],(1U == frame.data[2]) ? "basıldı" : "bırakıldı");

            if (1U == frame.data[2]) {
                if (false == genx_baskaAktifVarMi(NULL)) {

                    touch_basmaOlayi(objName);
                }
            } else if (0U == frame.data[2]) {
                // Ses butonu bırakıldı
                if ((UI_PAGE_VOLUME == gAcikSayfa) && ((S25__INCREASE_BUTTON == objName) || (S25__DECREASE_BUTTON == objName))) {
                    gMonopolarCutSes = 2U;
                }
            } else {
                LOG_WRN("\x1b[1;33mbeklenmeyen bir frame: tipi %u kodu 0x%02X boyutu %u", (unsigned)frame.type, (unsigned)frame.code, (unsigned)frame.length);
                LOG_HEX(frame.data, (frame.length < 16U) ? frame.length : 16U);
            }
        }
    }

    if (1U == gVeriKayit) {
        touch_veriKayitOku();
    }
}


/* ================================================================
 * Yardımcı fonskiyonlar
 * ================================================================*/

 /**
 * @brief Buton basma olayını işler
 * @param objName Sayfa ve nesne ID'den oluşan kombinasyon
 * @retval None
 */
static void touch_basmaOlayi(uint16_t objName) {

    if (UI_PAGE_PLATE == gAcikSayfa) {
        
        if (PLATE_DUAL == gPlate) {
            (void)genx_sendCmd("S18_plate_sec.p3.pic=111");
            (void)genx_sendCmd("S18_plate_sec.p2.pic=103");
            (void)genx_sendCmd("S18_plate_sec.p5.pic=110");
        }

        if (PLATE_SINGLE == gPlate) {
            (void)genx_sendCmd("S18_plate_sec.p5.pic=111");
            (void)genx_sendCmd("S18_plate_sec.p0.pic=102");
            (void)genx_sendCmd("S18_plate_sec.p3.pic=110");
        }
    }

    if (0 == objName) {
        return;
    }

    switch (objName) {

        // -- Ana sayfadan ayar sayfalarına geçiş -------------------
        case S1__MONO1_CUT_WATT_BUTTON: {
            
            if (( (MONOPOLAR_CUTMODE_POLYPECTOMY == gMono1Cut.runtime.user_mode) && (true == genx_modEtkinMi(&gMono1Cut.runtime.op, MONOPOLAR_CUTMODE_POLYPECTOMY)) ) \
                || ((MONOPOLAR_CUTMODE_PAPILLOTOMES == gMono1Cut.runtime.user_mode) && (true == genx_modEtkinMi(&gMono1Cut.runtime.op, MONOPOLAR_CUTMODE_PAPILLOTOMES))) ) {
                
                (void)genx_setPage(UI_PAGE_MONO1_ENDO);

            } else {
                
                (void)genx_setPage(UI_PAGE_MONO1_CUT_WATT);
            }
            break;
        }

        case S1__MONO1_CUT_MODE_BUTTON: {
            
            (void)genx_setPage(UI_PAGE_MONO1_CUT_MODE);
            break;
        }

        case S1__MONO1_COAG_WATT_BUTTON: {
            
            (void)genx_setPage(UI_PAGE_MONO1_COAG_WATT);
            break;
        }

        case S1__MONO1_COAG_MODE_BUTTON: {
            
            (void)genx_setPage(UI_PAGE_MONO1_COAG_MODE);
            break;
        }

        case S1__MONO2_CUT_WATT_BUTTON: {

            if (( (MONOPOLAR_CUTMODE_POLYPECTOMY == gMono2Cut.runtime.user_mode) && (true == genx_modEtkinMi(&gMono2Cut.runtime.op, MONOPOLAR_CUTMODE_POLYPECTOMY)) ) \
                || ((MONOPOLAR_CUTMODE_PAPILLOTOMES == gMono2Cut.runtime.user_mode) && (true == genx_modEtkinMi(&gMono2Cut.runtime.op, MONOPOLAR_CUTMODE_PAPILLOTOMES))) ) {
                 
                // (void)genx_setPage(UI_PAGE_MONO2_ENDO);
            } else {
                
                (void)genx_setPage(UI_PAGE_MONO2_CUT_WATT);
            }
            break;
        }

        case S1__MONO2_CUT_MODE_BUTTON: {
            
            (void)genx_setPage(UI_PAGE_MONO2_CUT_MODE);
            break;
        }

        case S1__MONO2_COAG_WATT_BUTTON: {
            
            (void)genx_setPage(UI_PAGE_MONO2_COAG_WATT);
            break;
        }

        case S1__MONO2_COAG_MODE_BUTTON: {
            
            (void)genx_setPage(UI_PAGE_MONO2_COAG_MODE);
            break;
        }

        case S1__BIPOLAR1_CUT_WATT_BUTTON: {
            
            (void)genx_setPage(UI_PAGE_BIPOLAR1_CUT_WATT);
            break;
        }

        case S1__BIPOLAR1_CUT_MODE_BUTTON: {
            
            (void)genx_setPage(UI_PAGE_BIPOLAR1_CUT_MODE);
            break;
        }

        case S1__BIPOLAR1_COAG_WATT_BUTTON: {
            
            (void)genx_setPage(UI_PAGE_BIPOLAR1_COAG_WATT);
            break;
        }

        case S1__BIPOLAR1_COAG_MODE_BUTTON: {
            
            (void)genx_setPage(UI_PAGE_BIPOLAR1_COAG_MODE);
            break;
        }

        case S1__BIPOLAR2_CUT_WATT_BUTTON: {
            
            (void)genx_setPage(UI_PAGE_BIPOLAR2_CUT_WATT);
            break;
        }

        case S1__BIPOLAR2_CUT_MODE_BUTTON: {
            
            (void)genx_setPage(UI_PAGE_BIPOLAR2_CUT_MODE);
            break;
        }

        case S1__BIPOLAR2_COAG_WATT_BUTTON: {
            
            (void)genx_setPage(UI_PAGE_BIPOLAR2_COAG_WATT);
            break;
        }

        case S1__BIPOLAR2_COAG_MODE_BUTTON: {
            
            (void)genx_setPage(UI_PAGE_BIPOLAR2_COAG_MODE);
            break;
        }

        case S1__PLATE_BUTTON: {
            
            (void)genx_setPage(UI_PAGE_PLATE);
            break;
        }

        case S1__PROGRAM_FAV_BUTTON:
        case S1__SELECTED_PROG_FIELD: {
            
            (void)genx_setPage(UI_PAGE_PROGRAM);
            break;
        }

        case S1__LOG_BUTTON: {
            (void)genx_setPage(UI_PAGE_LOG);
            break;
        }

        case S1__MENU_BUTTON_BUTTON: {
            (void)genx_setPage(UI_PAGE_MENU_SETTINGS);
            break;
        }

        // -- Pedal seçimi -----------------------------------------
        case S1__MONO1_PEDAL_BUTTON: {
            if (PEDAL_MONO1 == gSeciliPedal) {
                
                gSeciliPedal = PEDAL_NONE;
                LOG_DBG("monopolar1 pedal seçimi kaldırıldı");
                (void)genx_sendCmd("S1_anasayfa.p4.pic=6");
            
            } else {
                
                (void)genx_sendCmd("S1_anasayfa.p4.pic=0");
                LOG_DBG("monopolar1 pedal seçildi");
                touch_tumPedalKapat(PEDAL_MONO1);
            }
            break;
        }

        case S1__MONO2_PEDAL_BUTTON: {
            if (PEDAL_MONO2 == gSeciliPedal) {
                LOG_DBG("monopolar2 pedal seçimi kaldırıldı");
                gSeciliPedal = PEDAL_NONE;
                (void)genx_sendCmd("S1_anasayfa.p5.pic=6");
            
            } else {

                (void)genx_sendCmd("S1_anasayfa.p5.pic=0");
                LOG_DBG("monopolar2 pedal seçildi");
                touch_tumPedalKapat(PEDAL_MONO2);
            }
            break;
        }

        case S1__BIPOLAR_PEDAL_BUTTON: {

            if (PEDAL_BIPOLAR1 == gSeciliPedal) {
                
                gSeciliPedal = PEDAL_NONE;
                LOG_DBG("bipolar1 pedal seçimi kaldırıldı");
                (void)genx_sendCmd("S1_anasayfa.p6.pic=5");
                touch_bipolarRoleUygula();
            
            } else {
                
                const Bipolar_ModeInfo_t *pModBilgi;

                (void)genx_sendCmd("S1_anasayfa.p6.pic=4");
                touch_tumPedalKapat(PEDAL_BIPOLAR1);

                // START gibi hand modu pedalla çalışmaz, STANDARD'a döner
                pModBilgi = bipolar_modBul(gBipolar1Coag.pCfg->function, gBipolar1Coag.runtime.user_mode);

                if ((NULL != pModBilgi) && (BIPOLAR_TRIGGER_HAND == pModBilgi->trigger) && (false == pModBilgi->ligature_mu)) {
                    
                    gBipolar1Coag.runtime.user_mode = BIPOLAR_STD_COAGMODE_STANDARD;
                    bipolar_polHesap(&gBipolar1Coag);
                    LOG_WRN("\x1b[1;33mhand modları pedal seçili iken çalışmaz\x1b[0m");
                    (void)genx_sendNum(gNumBuff, sizeof(gNumBuff), "S13_b1_cog_mod.USER_MODE.val=", (int16_t)BIPOLAR_STD_COAGMODE_STANDARD);
                    (void)genx_sendCmd("S1_anasayfa.p20.pic=52");
                }
            }
            break;
        }

        case S1__SEAL_PEDAL_BUTTON: {

            if (PEDAL_BIPOLAR2 == gSeciliPedal) {

                gSeciliPedal = PEDAL_NONE;
                LOG_DBG("bipolar2 pedal seçimi kaldırıldı");
                (void)genx_sendCmd("S1_anasayfa.p7.pic=5");
                touch_bipolarRoleUygula();

            } else {
                LOG_DBG("bipolar2 pedal seçildi");
                (void)genx_sendCmd("S1_anasayfa.p7.pic=4");
                touch_tumPedalKapat(PEDAL_BIPOLAR2);
            }

            break;
        }

        // -- Geri butonları ---------------------------------------
        case S2__BACK_BUTTON:
        case S3__BACK_BUTTON:
        case S4__BACK_BUTTON:
        case S5__BACK_BUTTON:
        case S6__BACK_BUTTON:
        case S7__BACK_BUTTON:
        case S8__BACK_BUTTON:
        case S9__BACK_BUTTON:
        case S10__BACK_BUTTON:
        case S11__BACK_BUTTON:
        case S12__BACK_BUTTON:
        case S13__BACK_BUTTON:
        case S14__BACK_BUTTON:
        case S15__BACK_BUTTON:
        case S16__BACK_BUTTON:
        case S17__BACK_BUTTON:
        case S18__BACK_BUTTON:
        case S18__OK_BUTTON:
        case S20__BACK_BUTTON:
        case S21__BACK_BUTTON: {
            (void)genx_setPage(UI_PAGE_MAIN);
            break;
        }

        // -- Watt sayfaları ---------------------------------------
        case S2__OK_BUTTON: {
            
            touch_monoWattOk(&gMono1Cut);
            break;
        }

        case S4__OK_BUTTON: {
            
            touch_monoWattOk(&gMono1Coag);
            break;
        }

        case S6__OK_BUTTON: {
            
            touch_monoWattOk(&gMono2Cut);
            break;
        }

        case S8__OK_BUTTON: {
            
            touch_monoWattOk(&gMono2Coag);
            break;
        }

        case S10__OK_BUTTON: {
            
            touch_bipolarWattOk(&gBipolar1Cut);
            break;
        }

        case S11__OK_BUTTON: {
            
            touch_bipolarWattOk(&gBipolar1Coag);
            break;
        }

        case S14__OK_BUTTON: {
            
            if (0 != BIPOLAR2_CUT_MASK) {
                touch_bipolarWattOk(&gBipolar2Cut);
            }

            break;
        }

        case S15__OK_BUTTON: {
            if (0 != BIPOLAR2_COAG_MASK) {
                touch_bipolarWattOk(&gBipolar2Coag);
            }

            break;
        }

        // -- Mod sayfaları ----------------------------------------
        case S3__POLYPECTOMY_BUTTON: {
            
            if (true == genx_modEtkinMi(&gMono1Cut.runtime.op, MONOPOLAR_CUTMODE_POLYPECTOMY)) {
                gMono1Cut.runtime.user_mode = MONOPOLAR_CUTMODE_POLYPECTOMY;
                (void)genx_setPage(UI_PAGE_MONO1_ENDO);
            }
            break;
        }

        case S3__PAPILLOTOMES_BUTTON: {
            
            if (true == genx_modEtkinMi(&gMono1Cut.runtime.op, MONOPOLAR_CUTMODE_PAPILLOTOMES)) {
                gMono1Cut.runtime.user_mode = MONOPOLAR_CUTMODE_PAPILLOTOMES;
                (void)genx_setPage(UI_PAGE_MONO1_ENDO);
            }
            break;
        }

        case S3__OK_BUTTON: {
            
            touch_monoModOk(&gMono1Cut);
            break;
        }

        case S5__OK_BUTTON: {
            
            touch_monoModOk(&gMono1Coag);
            break;
        }

        case S7__OK_BUTTON: {
            
            touch_monoModOk(&gMono2Cut);
            break;
        }

        case S9__OK_BUTTON: {
            
            touch_monoModOk(&gMono2Coag);
            break;
        }

        case S12__OK_BUTTON: {
            
            (void)genx_getVarRetry(&gBipolar1Cut.runtime.user_mode, gBipolar1Cut.pCfg->pModeGetCmd, sizeof(gBipolar1Cut.runtime.user_mode));
            
            if (true == bipolar_modKontrol(&gBipolar1Cut)) {
                touch_varsayilanModYaz(gBipolar1Cut.pCfg->pModeGetCmd, gBipolar1Cut.pCfg->varsayilan_mod);
                return;
            }
            touch_bipolarSayfaDonus(&gBipolar1Cut);
            break;
        }

        case S16__OK_BUTTON: {
            
            if (0 != BIPOLAR2_CUT_MASK) {

                (void)genx_getVarRetry(&gBipolar2Cut.runtime.user_mode, gBipolar2Cut.pCfg->pModeGetCmd, sizeof(gBipolar2Cut.runtime.user_mode));
        
                if (true == bipolar_modKontrol(&gBipolar2Cut)) {
                    touch_varsayilanModYaz(gBipolar2Cut.pCfg->pModeGetCmd, gBipolar2Cut.pCfg->varsayilan_mod);
                    return;
                }

                touch_bipolarSayfaDonus(&gBipolar2Cut);
            }

            break;
        }

        case S13__OK_BUTTON: {
            
            (void)genx_getVarRetry(&gBipolar1Coag.runtime.user_mode, gBipolar1Coag.pCfg->pModeGetCmd, sizeof(gBipolar1Coag.runtime.user_mode));
    
            if (true == bipolar_modKontrol(&gBipolar1Coag)) {
                touch_varsayilanModYaz(gBipolar1Coag.pCfg->pModeGetCmd, gBipolar1Coag.pCfg->varsayilan_mod);
                return;
            }
            touch_bipolarCoagModUygula(&gBipolar1Coag);
            touch_bipolarSayfaDonus(&gBipolar1Coag);
            break;
        }

        case S17__OK_BUTTON: {
            
            if (0 != BIPOLAR2_COAG_MASK) {

                (void)genx_getVarRetry(&gBipolar2Coag.runtime.user_mode, gBipolar2Coag.pCfg->pModeGetCmd, sizeof(gBipolar2Coag.runtime.user_mode));
        
                if (true == bipolar_modKontrol(&gBipolar2Coag)) {
                    touch_varsayilanModYaz(gBipolar2Coag.pCfg->pModeGetCmd, gBipolar2Coag.pCfg->varsayilan_mod);
                    return;
                }
                touch_bipolarCoagModUygula(&gBipolar2Coag);
                touch_bipolarSayfaDonus(&gBipolar2Coag);
            }

            break;
        }

        case S31__OK_BUTTON: {
            
            if ( ((MONOPOLAR_CUTMODE_POLYPECTOMY == gMono1Cut.runtime.user_mode) && (true == genx_modEtkinMi(&gMono1Cut.runtime.op, MONOPOLAR_CUTMODE_POLYPECTOMY))) \
                || ((MONOPOLAR_CUTMODE_PAPILLOTOMES == gMono1Cut.runtime.user_mode) && (true == genx_modEtkinMi(&gMono1Cut.runtime.op, MONOPOLAR_CUTMODE_PAPILLOTOMES))) ) {
                
                (void)genx_getVarRetry(&gEndoCutKademe, "get S31_endo_ayar.CUT_KADEME.val", sizeof(gEndoCutKademe));
                (void)genx_getVarRetry(&gEndoCoagKademe, "get S31_endo_ayar.COAG_KADEME.val", sizeof(gEndoCoagKademe));
                (void)genx_getVarRetry(&gEndoCutSure, "get S31_endo_ayar.CUT_SURE.val", sizeof(gEndoCutSure));
                (void)genx_getVarRetry(&gEndoCoagSure, "get S31_endo_ayar.COAG_SURE.val", sizeof(gEndoCoagSure));

                monopolar_endoHesap(&gMono1Cut);
                LOG_DBG("%s için seçilen mod: %lu", gMono1Cut.pCfg->pName,(unsigned long)gMono1Cut.runtime.user_mode);
                (void)genx_setPage(UI_PAGE_MAIN);
            }

            break;
        }

        // -- Plate seçimi -----------------------------------------
        case S18__DUALPLATE_BUTTON: {
            
            gPlate = PLATE_DUAL;
            (void)genx_sendCmd("S18_plate_sec.p3.pic=111");
            (void)genx_sendCmd("S18_plate_sec.p5.pic=110");
            (void)genx_sendCmd("S18_plate_sec.p2.pic=103");
            (void)genx_sendCmd("S18_plate_sec.j2.val=0");
            break;
        }

        case S18__SINGLEPLATE_BUTTON: {
            
            gPlate = PLATE_SINGLE;
            (void)genx_sendCmd("S18_plate_sec.p3.pic=110");
            (void)genx_sendCmd("S18_plate_sec.p5.pic=111");
            (void)genx_sendCmd("S18_plate_sec.p0.pic=102");
            (void)genx_sendCmd("S18_plate_sec.j0.val=0");
            break;
        }

        // -- Program yükleme ve ses -------------------------------
        case S21__OK_BUTTON: {
            
            (void)genx_sendCmd("tsw 255,0");
            gVeriKayit = 1U;
            break;
        }

        case S25__INCREASE_BUTTON: {

            if (gVolumeData < 4U) {
                gMonopolarCutSes = 1U;
                gVolumeData++;
                touch_sesUygula(gVolumeData);
                LOG_DBG("SES +");
                (void)genx_sendNum(gNumBuff, sizeof(gNumBuff), "S25_ses_ayar.j0.val=", (int16_t)(gVolumeData * 25U));
            }
            break;
        }

        case S25__DECREASE_BUTTON: {

            if (gVolumeData > 0U) {
                gMonopolarCutSes = 1U;
                gVolumeData--;
                touch_sesUygula(gVolumeData);
                LOG_DBG("SES -");
                (void)genx_sendNum(gNumBuff, sizeof(gNumBuff), "S25_ses_ayar.j0.val=", (int16_t)(gVolumeData * 25U));
            }
            break;
        }

        // -- Hata sayfasından dönüş -------------------------------
        case S29__OK_BUTTON: {
            gAlarmPlate = ALARM_PLATE_DISABLE;
            alarm_yonet();
            genx_delay(50U);
            gPedalError3 = 0U;
            gPlateError = 0U;
            gMono1Koruma = 0U;
            gMono2Koruma = 0U;
            gBipolarKoruma = 0U;
            gBiPwrKoruma = 0U;
            gMonoPwrKoruma = 0U;
            gPwrKoruma = 0U;
            (void)genx_setPage(UI_PAGE_MAIN);
            genx_delay(100U);
            (void)genx_sendCmd("tsw 255,1");
            break;
        }

        default: {
            LOG_DBG("Dokunan nesne bilinmiyor 0x%04X", (unsigned)objName);
            break;
        }
    }
}

/**
 * @brief Önceki pedalın görselini kapatır ve yeni pedalı seçili yapar
 * @param haric Seçili kalacak pedal, hepsini kapatmak için PEDAL_NONE
 * @retval None
 */
static void touch_tumPedalKapat(Pedal_e haric) {

    if (PEDAL_NONE != haric) {
        gBipolarHandSahibi = NULL;
    }

    if (haric != gSeciliPedal) {

        switch (gSeciliPedal) {

            case PEDAL_MONO1: {
                
                (void)genx_sendCmd("S1_anasayfa.p4.pic=6");
                LOG_DBG("mono1 pedalı açığa alındı");
                break;
            }

            case PEDAL_MONO2: {
                
                (void)genx_sendCmd("S1_anasayfa.p5.pic=6");
                LOG_DBG("mono2 pedalı açığa alındı");
                break;
            }

            case PEDAL_BIPOLAR1: {
                
                (void)genx_sendCmd("S1_anasayfa.p6.pic=5");
                LOG_DBG("bipolar1 pedalı açığa alındı");
                break;
            }

            case PEDAL_BIPOLAR2: {
                
                (void)genx_sendCmd("S1_anasayfa.p7.pic=5");
                LOG_DBG("bipolar2 pedalı açığa alındı");
                break;
            }

            default: {

                break;
            }
        }
    }

    gSeciliPedal = haric;

    touch_bipolarRoleUygula();
}

/**
 * @brief Monopolar watt sayfası OK: değeri okur, işler, ana sayfaya yazar ve sayfaya döner
 * @param pH Kanal handle'ı
 * @retval None
 */
static void touch_monoWattOk(Monopolar_Handle_t *pH) {

    (void)genx_getVarRetry(&pH->runtime.user_watt, pH->pCfg->pWattGetCmd, sizeof(pH->runtime.user_watt));
    monopolar_polHesap(pH);
    LOG_DBG("%s için seçilen değer: %lu", pH->pCfg->pName,(unsigned long)pH->runtime.user_watt);
    (void)genx_sendCmd(pH->pCfg->pMainSetCmd);
    (void)genx_setPage(UI_PAGE_MAIN);
}

/**
 * @brief Kullanıcı watt ve mod değerlerinden işlenmiş değerlerini hesaplar
 * @retval None
 */
static void touch_polGuncelle(void) {

    monopolar_polHesap(&gMono1Cut);
    monopolar_polHesap(&gMono1Coag);
    monopolar_polHesap(&gMono2Cut);
    monopolar_polHesap(&gMono2Coag);
    bipolar_polHesap(&gBipolar1Cut);
    bipolar_polHesap(&gBipolar1Coag);
    if (0 != BIPOLAR2_CUT_MASK) {
        bipolar_polHesap(&gBipolar2Cut);
    }

    if (0 != BIPOLAR2_COAG_MASK) {
        bipolar_polHesap(&gBipolar2Coag);
    }

}

/**
 * @brief Monopolar mod sayfası OK: modu okur, doğrular, işler. Watt geçerliyse sayfaya döner
 * @param pH Kanal handle'ı
 * @retval None
 */
static void touch_monoModOk(Monopolar_Handle_t *pH) {

    (void)genx_getVarRetry(&pH->runtime.user_mode, pH->pCfg->pModeGetCmd, sizeof(pH->runtime.user_mode));

    if (true == monopolar_modKontrol(pH)) {
        touch_varsayilanModYaz(pH->pCfg->pModeGetCmd, pH->pCfg->varsayilan_mod);
        return;
    }

    monopolar_polHesap(pH);

    if ((pH->runtime.user_watt > 0U) && (pH->runtime.user_watt <= genx_modeMaxWatt(&pH->runtime.op, pH->runtime.user_mode))) {
        LOG_DBG("%s için seçilen mod: %lu", pH->pCfg->pName, (unsigned long)pH->runtime.user_mode);
        (void)genx_setPage(UI_PAGE_MAIN);
    }
    LOG_ERR_IF((pH->runtime.user_watt == 0U) || (pH->runtime.user_watt > genx_modeMaxWatt(&pH->runtime.op, pH->runtime.user_mode)), "\x1b[1;31m%lu. mod için W değeri %lu değeri geçmemeli\x1b[0m", 
    (unsigned long)pH->runtime.user_mode, (unsigned long)genx_modeMaxWatt(&pH->runtime.op, pH->runtime.user_mode));
}

/**
 * @brief Ses seviyesine göre dört ses rölesini ayarlar
 * @param seviye 0-4
 * @retval None
 */
static void touch_sesUygula(uint8_t seviye) {

    HAL_GPIO_WritePin(VOLUME_1_GPIO_Port, VOLUME_1_Pin, (seviye >= 1U) ? GPIO_PIN_RESET : GPIO_PIN_SET);
    HAL_GPIO_WritePin(VOLUME_2_GPIO_Port, VOLUME_2_Pin, (seviye >= 2U) ? GPIO_PIN_RESET : GPIO_PIN_SET);
    HAL_GPIO_WritePin(VOLUME_3_GPIO_Port, VOLUME_3_Pin, (seviye >= 3U) ? GPIO_PIN_RESET : GPIO_PIN_SET);
    HAL_GPIO_WritePin(VOLUME_4_GPIO_Port, VOLUME_4_Pin, (seviye >= 4U) ? GPIO_PIN_RESET : GPIO_PIN_SET);
}

/**
 * @brief Nextion'daki kayıtlı programı okur ve tüm ayarları uygular
 * @retval None
 */
static void touch_veriKayitOku(void) {

    Nextion_Status_e status;

    LOG_INF("Ekranın EEPROM'undan %u değişken yüklenmekte", (unsigned)VAR_COUNT);

    for (uint8_t i = 0U; i < VAR_COUNT; i++) {
        const Get_Eeprom_t *pAdim = &gSaveSteps[i];
        uint8_t ilerleme;

        do {
            status = nextion_getVarBlocking(pAdim->pDst, pAdim->pGetCmd, pAdim->size);
        } while (NEXTION_STATUS_OK != status);

        ilerleme = (uint8_t)(((uint16_t)(i + 1U) * 100U) / VAR_COUNT);

        (void)genx_sendNum(gNumBuff, sizeof(gNumBuff), "j0.val=", (int16_t)ilerleme);
    }

    (void)genx_sendCmd("S0_acilma.t1.txt=\"OK\"");
    LOG_OK("Değişkenler ekrandan yüklendi!");

    // Kayıtlı mod bu kanalda kapalıysa varsayılana dönülür
    touch_modDogrula();
    // Açılışta autostart modu kullanıcı onayı olmadan aktif olmaz
    if (true == gAcilisYukle) {

        if (0 != BIPOLAR1_COAG_MASK) {
            touch_autoStartIptal(&gBipolar1Coag, "S1_anasayfa.p20.pic=52");
        }

        gAcilisYukle = false;
    }
    touch_polGuncelle();

    // Son uygulanan hand sahibi olur
    if (true == touch_bipolarWattKontrol(&gBipolar1Coag)) {
        touch_bipolarCoagModUygula(&gBipolar1Coag);
    }

    if (0 != BIPOLAR2_COAG_MASK) {
        if (true == touch_bipolarWattKontrol(&gBipolar2Coag)) {
            touch_bipolarCoagModUygula(&gBipolar2Coag);
        }
    }

    if ((PLATE_SINGLE != gPlate) && (PLATE_DUAL != gPlate)) {
        
        gPlate = PLATE_SINGLE;
    }

    if (gSesVeri <= 4U) {
        
        gVolumeData = (uint8_t)gSesVeri;
        touch_sesUygula(gVolumeData);
    }

    if (true == genx_endoEtkinMi()) {
        monopolar_endoHesap(&gMono1Cut);
        // TODO:
        // monopolar_endoHesap(&gMono2Cut);
    }

    genx_delay(50U);
    gVeriKayit = 0U;
    (void)genx_sendCmd("tsw 255,1");
    (void)genx_setPage(UI_PAGE_MAIN);
}

/**
 * @brief Her kanalın kayıtlı modunu doğrular, kapalı modsa geri dönüş moduna çevirir
 * @retval None
 */
static void touch_modDogrula(void) {

    if (true == monopolar_modKontrol(&gMono1Cut)) {
        (void)genx_sendNum(gNumBuff, sizeof(gNumBuff), "S3_m1_cut_mod.USER_MODE.val=", (int16_t)gMono1Cut.pCfg->varsayilan_mod);
    }

    if (true == monopolar_modKontrol(&gMono1Coag)) {
        (void)genx_sendNum(gNumBuff, sizeof(gNumBuff), "S5_m1_cog_mod.USER_MODE.val=", (int16_t)gMono1Coag.pCfg->varsayilan_mod);
    }

    if (true == monopolar_modKontrol(&gMono2Cut)) {
        (void)genx_sendNum(gNumBuff, sizeof(gNumBuff), "S7_m2_cut_mod.USER_MODE.val=", (int16_t)gMono2Cut.pCfg->varsayilan_mod);
    }

    if (true == monopolar_modKontrol(&gMono2Coag)) {
        (void)genx_sendNum(gNumBuff, sizeof(gNumBuff), "S9_m2_cog_mod.USER_MODE.val=", (int16_t)gMono2Coag.pCfg->varsayilan_mod);
    }

    if (true == bipolar_modKontrol(&gBipolar1Cut)) {
        (void)genx_sendNum(gNumBuff, sizeof(gNumBuff), "S12_b1_cut_mod.USER_MODE.val=", (int16_t)gBipolar1Cut.pCfg->varsayilan_mod);
    }

    if (true == bipolar_modKontrol(&gBipolar1Coag)) {
        (void)genx_sendNum(gNumBuff, sizeof(gNumBuff), "S13_b1_cog_mod.USER_MODE.val=", (int16_t)gBipolar1Coag.pCfg->varsayilan_mod);
    }

    if (true == bipolar_modKontrol(&gBipolar2Cut)) {
        (void)genx_sendNum(gNumBuff, sizeof(gNumBuff), "S16_b2_cut_mod.USER_MODE.val=", (int16_t)gBipolar2Cut.pCfg->varsayilan_mod);
    }

    if (true == bipolar_modKontrol(&gBipolar2Coag)) {
        (void)genx_sendNum(gNumBuff, sizeof(gNumBuff), "S17_b2_cog_mod.USER_MODE.val=", (int16_t)gBipolar2Coag.pCfg->varsayilan_mod);
    }

}

/**
 * @brief Bipolar watt sayfası OK: değeri okur, işler, ana sayfaya yazar ve sayfaya döner
 * @param pH Kanal handle'ı
 * @retval None
 */
static void touch_bipolarWattOk(Bipolar_Handle_t *pH) {

    (void)genx_getVarRetry(&pH->runtime.user_watt, pH->pCfg->pWattGetCmd, sizeof(pH->runtime.user_watt));
    bipolar_polHesap(pH);
    LOG_DBG("%s için seçilen değer: %lu", pH->pCfg->pName,(unsigned long)pH->runtime.user_watt);
    (void)genx_sendCmd(pH->pCfg->pMainSetCmd);
    (void)genx_setPage(UI_PAGE_MAIN);
}

/**
 * @brief Bipolar mod sayfası OK, son kısım: watt geçerliyse ana sayfaya döner
 * @param pH Kanal handle'ı
 * @retval None
 */
static void touch_bipolarSayfaDonus(const Bipolar_Handle_t *pH) {

    if (NULL == pH) {
        return;
    }

    if ((pH->runtime.user_watt > 0U) && (pH->runtime.user_watt <= genx_modeMaxWatt(&pH->runtime.op, pH->runtime.user_mode))) {
        LOG_DBG("%s için seçilen mod: %lu", pH->pCfg->pName, (unsigned long)pH->runtime.user_mode);
        (void)genx_setPage(UI_PAGE_MAIN);
    }
    LOG_ERR_IF((pH->runtime.user_watt == 0U) || (pH->runtime.user_watt > genx_modeMaxWatt(&pH->runtime.op, pH->runtime.user_mode)), "\x1b[1;31m%lu. mod için W değeri %lu değeri geçmemeli\x1b[0m", 
    (unsigned long)pH->runtime.user_mode, (unsigned long)genx_modeMaxWatt(&pH->runtime.op, pH->runtime.user_mode));

}

/**
 * @brief Bipolar COAG kanalının watt değeri modun sınırı içinde mi
 * @param pH Kanal handle'ı
 * @retval true geçerli, false geçersiz
 */
static bool touch_bipolarWattKontrol(const Bipolar_Handle_t *pH) {

    bool isValid = false;

    if (NULL != pH) {
        isValid = ((pH->runtime.user_watt > 0U) && (pH->runtime.user_watt <= genx_modeMaxWatt(&pH->runtime.op, pH->runtime.user_mode)));
    }

    return isValid;
}


/**
 * @brief Aktif bipolar kanalı (hand sahibi, yoksa seçili pedal) bulur ve bayrakları ona göre ayarlar
 * @retval None
 */
static void touch_bipolarRoleUygula(void) {

    const Bipolar_Handle_t *pAktif = NULL;
    const Bipolar_ModeInfo_t *pModBilgi;
    bool ligature = false;
    bool autostop = false;

    if (NULL != gBipolarHandSahibi) {
        pAktif = gBipolarHandSahibi;
    
    } else if (PEDAL_BIPOLAR2 == gSeciliPedal) {
        pAktif = &gBipolar2Coag;
    } else if (PEDAL_BIPOLAR1 == gSeciliPedal) {
        pAktif = &gBipolar1Coag;
    
    } else {
        // aktif kanal yok
    }

    if (NULL != pAktif) {
        LOG_DBG("bipolar hand çıkış sahibi -> %s", pAktif->pCfg->pName);
        pModBilgi = bipolar_modBul(pAktif->pCfg->function, pAktif->runtime.user_mode);

        if (NULL != pModBilgi) {
            ligature = pModBilgi->ligature_mu;
            autostop = (0U != pModBilgi->stop_high);
        }
    }

    gBipolarHand = (NULL != gBipolarHandSahibi) ? 1U : 0U;
    gLigasureStart = (true == ligature) ? 1U : 0U;
    gBipolarAutoStop = (true == autostop) ? 1U : 0U;
    LOG_DBG("hand=%u, ligature=%u, autostop=%u", (unsigned int)gBipolarHand, (unsigned int)gLigasureStart, (unsigned int)gBipolarAutoStop);

    HAL_GPIO_WritePin(HAND_RELAY_GPIO_Port, HAND_RELAY_Pin, (1U == gBipolarHand) ? GPIO_PIN_SET : GPIO_PIN_RESET);
    HAL_GPIO_WritePin(LIGASURE_R1_GPIO_Port, LIGASURE_R1_Pin | LIGASURE_R2_Pin | LIGASURE_R3_Pin, (true == ligature) ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

/**
 * @brief Kanalın COAG modunu uygular: hand sahipliği, pedal seçimi, röleler, bayraklar
 * @param pH Kanal handle'ı
 * @retval None
 */
static void touch_bipolarCoagModUygula(Bipolar_Handle_t *pH) {

    if (NULL == pH) {
        return;
    }

    const Bipolar_ModeInfo_t *pModBilgi = bipolar_modBul(pH->pCfg->function, pH->runtime.user_mode);

    if (NULL == pModBilgi) {
        return;
    }

    gAutoStop2 = 0U;

    if (BIPOLAR_TRIGGER_HAND == pModBilgi->trigger) {
        // Son uygulanan hand modu sahip olur, tüm pedallar kapanır
        gBipolarHandSahibi = pH;
        touch_tumPedalKapat(PEDAL_NONE);

    } else {

        if (pH == gBipolarHandSahibi) {
            gBipolarHandSahibi = NULL;
        }

        touch_bipolarRoleUygula();
    }
}

/**
 * @brief Kanalın varsayılan modunu ekrandaki mod değişkenine yazar
 * @param pVar Mod değişkeninin adı
 * @param varsayilanMod Yazılacak mod değeri
 * @retval None
 */
static void touch_varsayilanModYaz(const char *pVar, uint32_t varsayilanMod) {

    char varsayilanModStr[64];
    size_t len = strlen(pVar);

    // '=' ve '\0' için 2 bayt
    if ((len + 2U) <= sizeof(varsayilanModStr)) {

        (void)memcpy(varsayilanModStr, pVar, len);
        varsayilanModStr[len] = '=';
        varsayilanModStr[len + 1U] = '\0';
        (void)genx_sendNum(gNumBuff, sizeof(gNumBuff), varsayilanModStr, (int16_t)varsayilanMod);

#if defined(DEBUG)
        if ((pVar != gBipolar1Coag.pCfg->pModeGetCmd) && (pVar != gBipolar2Coag.pCfg->pModeGetCmd)) {
            LOG_WRN_IF(BIPOLAR_STD_COAGMODE_START != varsayilanMod, "\x1b[1;33mMod %lu bu modelde(*_%lu) mevcut değildir. Yerine varsayılan atandı!\x1b[0m", 
            (unsigned long)varsayilanMod, (unsigned long)(*(const Image_Hdr_t *)APP_ADDR).submodel);
        }
#endif /* DEBUG */
        
    }
}


/**
  * @brief Kayıtlı hand tetikli autostart COAG modunu kanalın varsayılan moduna döndürür
  * @param pH Bipolar COAG kanalının handle'ı
  * @param pPicCmd Ana sayfadaki mod resmini geri yükleyen Nextion komutu, yoksa NULL
  * @retval None
  */
static void touch_autoStartIptal(Bipolar_Handle_t *pH, const char *pCmd) {

    if (NULL != pH) {

        const Bipolar_ModeInfo_t *pModBilgi = bipolar_modBul(pH->pCfg->function, pH->runtime.user_mode);

        if ((NULL != pModBilgi) && (BIPOLAR_TRIGGER_HAND == pModBilgi->trigger) && (false == pModBilgi->ligature_mu)) {

            pH->runtime.user_mode = pH->pCfg->varsayilan_mod;
            touch_varsayilanModYaz(pH->pCfg->pModeGetCmd, pH->pCfg->varsayilan_mod);
            LOG_WRN("\x1b[1;33mAutostop modu varsayılan ile değiştirildi.\x1b[0m");

            if (NULL != pCmd) {
                (void)genx_sendCmd(pCmd);
            }
        }
    }
}
