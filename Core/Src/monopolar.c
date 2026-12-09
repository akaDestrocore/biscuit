/**
 * ╔═══════════════════════════════════════════════════════════════════════╗
 * ║                              GENX-400HF-L                             ║
 * ╚═══════════════════════════════════════════════════════════════════════╝
 *
 * @file    monopolar.c
 * @brief   Monopolar kanallar (Mono1 CUT/COAG, Mono2 CUT/COAG).
 *          Her mod kendi başlatma ve izleme fonksiyonunu içerir.
 *          Hangi modun hangi kanalda açık olduğu `channels_cfg.h`'de belirlenir.
 *
 * @author  destrocore
 * @date    2026
 */

#include "genx.h"
#define LOG_TAG "monopolar"

/* ============================================================
 * Kanal yapılandırmaları
 * ============================================================*/
static const Monopolar_Config_t gMono1CutCfg = {
    .function = MONOPOLAR_ISLEV_CUT,
#if defined(DEBUG)    
    .pName = "mono1-cut",
#endif
    .relay_pin = MONO1_RELAY_Pin,
    .mux_ch = MUX_MONO_CUT,
    .led_beyaz = { MONO1_LED_BEYAZ_GPIO_Port, MONO1_LED_BEYAZ_Pin },
    .led_aktif = { MONO1_LED_SARI_GPIO_Port, MONO1_LED_SARI_Pin },
    .kalem = { MONO1_KALEM_CUT_GPIO_Port, MONO1_KALEM_CUT_Pin },
    .pedal = { CIFT_PEDAL_CUT_GPIO_Port, CIFT_PEDAL_CUT_Pin },
    .pedal_id = PEDAL_MONO1,
    .pHataBayrak = &gMono1Koruma,
    .varsayilan_mod = MONOPOLAR_CUTMODE_CUT,
    .pWattGetCmd = "S2_m1_cut_watt.USER_VALUE.val",
    .pModeGetCmd = "S3_m1_cut_mod.USER_MODE.val",
    .pMainSetCmd = "S1_anasayfa.n0.val=S2_m1_cut_watt.USER_VALUE.val"
};

static const Monopolar_Config_t gMono1CoagCfg = {
    .function = MONOPOLAR_ISLEV_COAG,
#if defined(DEBUG)    
    .pName = "mono1-coag",
#endif
    .relay_pin = MONO1_RELAY_Pin,
    .mux_ch = MUX_MONO_COAG,
    .led_beyaz = { MONO1_LED_BEYAZ_GPIO_Port, MONO1_LED_BEYAZ_Pin },
    .led_aktif = { MONO1_LED_MAVI_GPIO_Port, MONO1_LED_MAVI_Pin },
    .kalem = { MONO1_KALEM_COAG_GPIO_Port, MONO1_KALEM_COAG_Pin },
    .pedal = { CIFT_PEDAL_COAG_GPIO_Port, CIFT_PEDAL_COAG_Pin   },
    .pedal_id = PEDAL_MONO1,
    .pHataBayrak = &gMono1Koruma,
    .varsayilan_mod = MONOPOLAR_COAGMODE_CONTACT,
    .pWattGetCmd = "S4_m1_cog_watt.USER_VALUE.val",
    .pModeGetCmd = "S5_m1_cog_mod.USER_MODE.val",
    .pMainSetCmd = "S1_anasayfa.n1.val=S4_m1_cog_watt.USER_VALUE.val"
};

static const Monopolar_Config_t gMono2CutCfg = {
    .function = MONOPOLAR_ISLEV_CUT,
#if defined(DEBUG)    
    .pName = "mono2-cut",
#endif
    .relay_pin = MONO2_RELAY_Pin,
    .mux_ch = MUX_MONO_CUT,
    .led_beyaz = { MONO2_LED_BEYAZ_GPIO_Port, MONO2_LED_BEYAZ_Pin },
    .led_aktif = { MONO2_LED_SARI_GPIO_Port, MONO2_LED_SARI_Pin },
    .kalem = { MONO2_KALEM_CUT_GPIO_Port, MONO2_KALEM_CUT_Pin },
    .pedal = { CIFT_PEDAL_CUT_GPIO_Port, CIFT_PEDAL_CUT_Pin },
    .pedal_id = PEDAL_MONO2,
    .pHataBayrak = &gMono2Koruma,
    .varsayilan_mod = MONOPOLAR_CUTMODE_CUT,
    .pWattGetCmd = "S6_m2_cut_watt.USER_VALUE.val",
    .pModeGetCmd = "S7_m2_cut_mod.USER_MODE.val",
    .pMainSetCmd = "S1_anasayfa.n2.val=S6_m2_cut_watt.USER_VALUE.val"
};

static const Monopolar_Config_t gMono2CoagCfg = {
    .function = MONOPOLAR_ISLEV_COAG,
#if defined(DEBUG)    
    .pName = "mono2-coag",
#endif
    .relay_pin = MONO2_RELAY_Pin,
    .mux_ch = MUX_MONO_COAG,
    .led_beyaz = { MONO2_LED_BEYAZ_GPIO_Port, MONO2_LED_BEYAZ_Pin },
    .led_aktif = { MONO2_LED_MAVI_GPIO_Port, MONO2_LED_MAVI_Pin },
    .kalem = { MONO2_KALEM_COAG_GPIO_Port, MONO2_KALEM_COAG_Pin },
    .pedal = { CIFT_PEDAL_COAG_GPIO_Port, CIFT_PEDAL_COAG_Pin },
    .pedal_id = PEDAL_MONO2,
    .pHataBayrak = &gMono2Koruma,
    .varsayilan_mod = MONOPOLAR_COAGMODE_CONTACT,
    .pWattGetCmd = "S8_m2_cog_watt.USER_VALUE.val",
    .pModeGetCmd = "S9_m2_cog_mod.USER_MODE.val",
    .pMainSetCmd = "S1_anasayfa.n3.val=S8_m2_cog_watt.USER_VALUE.val"
};

/* ============================================================
 * TIM5 (endocut)
 * ============================================================*/
volatile uint8_t gEndoCutSay = 0U;
Monopolar_Handle_t * volatile gEndoMutex = NULL;
volatile float gEndoCutWattPol = 50.0f;
volatile float gEndoCoagWattPol = 20.0f;
volatile uint32_t gEndoCutTicks = 1U; // 1 tick = 10 ms
volatile uint16_t gEndoCoagTimer = 1U;

/* ============================================================
 * Handle'lar
 * ============================================================*/

Monopolar_Handle_t gMono1Cut = {
    .pCfg = &gMono1CutCfg,
    .runtime = {
        .user_watt = 10U,
        .user_mode = MONOPOLAR_CUTMODE_CUT,
        .pol = 10.0f
    }
};

Monopolar_Handle_t gMono1Coag = {
    .pCfg = &gMono1CoagCfg,
    .runtime = {
        .user_watt = 10U,
        .user_mode = MONOPOLAR_COAGMODE_CONTACT,
        .pol = 10.0f
    }
};

Monopolar_Handle_t gMono2Cut = {
    .pCfg = &gMono2CutCfg,
    .runtime = {
        .user_watt = 10U,
        .user_mode = MONOPOLAR_CUTMODE_CUT,
        .pol = 10.0f
    }
};

Monopolar_Handle_t gMono2Coag = {
    .pCfg = &gMono2CoagCfg,
    .runtime = {
        .user_watt = 10U,
        .user_mode = MONOPOLAR_COAGMODE_CONTACT,
        .pol = 10.0f
    }
};

/* ============================================================
 * Özel fonksiyon prototipleri
 * ============================================================*/
static void monopolar_yonetCut(Monopolar_Handle_t *pH);
static void monopolar_cutCut(Monopolar_Handle_t *pH);
static bool monopolar_cikisBaslat(Monopolar_Handle_t *pH, uint16_t pwmCCR);
static void monopolar_aktiflestir(Monopolar_Handle_t *pH);
static void monopolar_ledAc(const Monopolar_Config_t *pCfg, bool aktifMi);
static void monopolar_stopCut(Monopolar_Handle_t *pH);

static void monopolar_yonetCoag(Monopolar_Handle_t *pH);
static void monopolar_coagContact(Monopolar_Handle_t *pH);
static void monopolar_stopCoag(Monopolar_Handle_t *pH);
static void monopolar_cutBlend1(Monopolar_Handle_t *pH);
static void monopolar_cutBlend2(Monopolar_Handle_t *pH);
static void monopolar_cutBlend3(Monopolar_Handle_t *pH);
static void monopolar_cutEndo(Monopolar_Handle_t *pH);
static void monopolar_coagSpray1(Monopolar_Handle_t *pH);
static void monopolar_coagSpray2(Monopolar_Handle_t *pH);
static void monopolar_coagSpray3(Monopolar_Handle_t *pH);

/* ============================================================
 * Genel API
 * ============================================================*/

/**
 * @brief Monopolar kanalları kanal kaydına ekler
 * @retval None
 */
void monopolar_init(void) {

    (void)genx_kanalUygula(&gMono1Cut.runtime.op, BUS_MONO1_CUT);
    (void)genx_kanalUygula(&gMono1Coag.runtime.op, BUS_MONO1_COAG);
    (void)genx_kanalUygula(&gMono2Cut.runtime.op, BUS_MONO2_CUT);
    (void)genx_kanalUygula(&gMono2Coag.runtime.op, BUS_MONO2_COAG);
}

/**
 * @brief Dört monopolar kanalın tek giriş noktası
 * @retval None
 */
void monopolar_yonet(void) {

    monopolar_yonetCut(&gMono1Cut);
    monopolar_yonetCoag(&gMono1Coag);
    monopolar_yonetCut(&gMono2Cut);
    monopolar_yonetCoag(&gMono2Coag);
}

/**
 * @brief Kalem/pedal sinyalini kanalın Start bayrağına dönüştürür
 * @param pH Kanal handle'ı
 * @retval None
 */
void monopolar_girisTara(Monopolar_Handle_t *pH) {

    const Monopolar_Config_t *pCfg = pH->pCfg;
    Monopolar_Runtime_t *pRt = &pH->runtime;
    bool kalem = (GPIO_PIN_RESET == HAL_GPIO_ReadPin(pCfg->kalem.pPort, pCfg->kalem.pin));
    bool pedal = (GPIO_PIN_RESET == HAL_GPIO_ReadPin(pCfg->pedal.pPort, pCfg->pedal.pin)) && (pCfg->pedal_id == gSeciliPedal);
    bool basildi = kalem || pedal;
    bool kilitli = (1U == pRt->hata) && ((1U == pRt->op.start) || (ALARM_PLATE_ENABLE == gAlarmPlate));

    if (GENX_SUCCESS == genx_sayacBittiMi((true != basildi) && (true == kilitli), &pRt->birakma)) {
        
        pRt->basma = 0U;
        pRt->hata = 0U;
        pRt->op.start = 0U;
    }

    if (GENX_SUCCESS == genx_sayacBittiMi((true == basildi) && (false == genx_baskaAktifVarMi(&pRt->op)), &pRt->basma)) {
        
        pRt->birakma = 0U;
        pRt->hata = 1U;
        if (0U == gPlate100Overresistance) {
            
            pRt->op.start = 1U;
        } else {
            
            pRt->op.start = 0U;
            gAlarmPlate = ALARM_PLATE_ENABLE;
            LOG_WRN("\x1b[1;33m%s: başlatma engellendi, plaka teması yok\x1b[0m", pCfg->pName);
        }
    }
}

/**
 * @brief Kullanıcı watt ve mod değerinden kanalın işlenmiş watt değerini hesaplar
 * @param pH Kanal handle'ı
 * @retval None
 */
void monopolar_polHesap(Monopolar_Handle_t *pH) {

    Monopolar_Runtime_t *pRt = &pH->runtime;
    float pol = (float)pRt->user_watt;
    float limit = (float)genx_modePolLimit(&pRt->op, pRt->user_mode);
    float offset = 0.0f;

    if (MONOPOLAR_ISLEV_CUT == pH->pCfg->function) {

        switch (pRt->user_mode) {

            case MONOPOLAR_CUTMODE_CUT:
            case MONOPOLAR_CUTMODE_BLEND1: {

                offset = 5.0f;
                break;
            }

            case MONOPOLAR_CUTMODE_RESECTION1:
            case MONOPOLAR_CUTMODE_RESECTION2: {

                offset = 4.0f;
                break;
            }

            default: {
                break;
            }
        }

        if (pol < 10U) {
          pol = 10U;
        }

        if ((pol < 16.0f) && (pol > offset)) {

            pol -= offset;
        }
    }

    if (pol > limit) {

        pol = limit;
    }

    pRt->pol = pol;
    LOG_DBG("%s için polinom uygulandı. Yeni değer: %lu", pH->pCfg->pName,(unsigned long)pRt->pol);
}

/**
 * @brief Endo ayarlarını TIM5 kesmesinin kullandığı değerlere çevirir
 * @param pH Kanal handle'ı
 * @retval None
 */
void monopolar_endoHesap(const Monopolar_Handle_t *pH) {

    uint32_t mode = pH->runtime.user_mode;

    if ((gEndoCutKademe >= ENDO_CUT_KADEME_MIN) && (gEndoCutKademe <= ENDO_CUT_KADEME_MAX)) {
        
        if (MONOPOLAR_CUTMODE_POLYPECTOMY == mode) {
            
            gEndoCutWattPol = (float)(gEndoCutKademe * POWER_POLYPECTOMY_CUT_MULTIPLIER);
        }

        if (MONOPOLAR_CUTMODE_PAPILLOTOMES == mode) {
            
            gEndoCutWattPol = (float)(gEndoCutKademe * POWER_PAPILLOTOMES_CUT_MULTIPLIER);
        }
    }

    if ((gEndoCoagKademe >= ENDO_COAG_KADEME_MIN) && (gEndoCoagKademe <= ENDO_COAG_KADEME_MAX)) {
        
        if (MONOPOLAR_CUTMODE_POLYPECTOMY == mode) {
            
            gEndoCoagWattPol = (float)(gEndoCoagKademe * POWER_POLYPECTOMY_COAG_MULTIPLIER);
        }

        if (MONOPOLAR_CUTMODE_PAPILLOTOMES == mode) {
            
            gEndoCoagWattPol = (float)(gEndoCoagKademe * POWER_PAPILLOTOMES_COAG_MULTIPLIER);
        }
    }

    if (gEndoCutSure < ENDO_CUT_TICKS_MIN) {
        
        gEndoCutSure = ENDO_CUT_TICKS_MIN;
    } 

    else if (gEndoCutSure > ENDO_CUT_TICKS_MAX) {
        
        gEndoCutSure = ENDO_CUT_TICKS_MAX;
    }

    gEndoCutTicks = gEndoCutSure;

    if ((gEndoCoagSure >= ENDO_COAG_TICKS_MIN) && (gEndoCoagSure <= ENDO_COAG_TICKS_MAX)) {
        
        gEndoCoagTimer = (uint16_t)(gEndoCoagSure);
    }
}


/**
 * @brief Kayıtlı mod bu kanalda kapalıysa geri dönüş moduna çevirir
 * @param pH Kanal handle'ı
 * @retval true mod düzeltildi, false değişiklik yok
 */
bool monopolar_modKontrol(Monopolar_Handle_t *pH) {

    bool varsayilan = false;

    if (false == genx_modEtkinMi(&pH->runtime.op, pH->runtime.user_mode)) {
        LOG_ERR("\x1b[1;31m%s için bu modelde(%lu) mod %lu etkin değil, varsayılan mod atandı\x1b[0m", pH->pCfg->pName, 
            (unsigned long)(*(const Image_Hdr_t *)APP_ADDR).submodel, (unsigned long)pH->runtime.user_mode);
        pH->runtime.user_mode = pH->pCfg->varsayilan_mod;
        varsayilan = true;
    }

    return varsayilan;
}


/* ================================================================
 * Yardımcı fonksiyonlar
 * ================================================================*/

/**
 * @brief Start bayrağına göre mod fonksiyonunu veya durdurmayı çağırır
 * @param pH Kanal handle'ı
 * @retval None
 */
static void monopolar_yonetCut(Monopolar_Handle_t *pH) {

    Monopolar_Runtime_t *pRuntime = &pH->runtime;

    if (1U == pRuntime->op.start) {

        bool pwrOkundu = false;

        if (true == genx_modEtkinMi(&pH->runtime.op, pRuntime->user_mode)) {
            
            switch (pRuntime->user_mode) {

                case MONOPOLAR_CUTMODE_CUT:
                case MONOPOLAR_CUTMODE_RESECTION1:
                case MONOPOLAR_CUTMODE_RESECTION2: {
                    
                    monopolar_cutCut(pH);
                    pwrOkundu = true;
                    break;
                }

                case MONOPOLAR_CUTMODE_BLEND1: {

                    monopolar_cutBlend1(pH);
                    pwrOkundu = true;

                    break;
                }

                case MONOPOLAR_CUTMODE_BLEND2: {

                    monopolar_cutBlend2(pH);
                    pwrOkundu = true;

                    break;
                }

                case MONOPOLAR_CUTMODE_BLEND3: {

                    monopolar_cutBlend3(pH);
                    pwrOkundu = true;
                    
                    break;
                }

                case MONOPOLAR_CUTMODE_POLYPECTOMY:
                case MONOPOLAR_CUTMODE_PAPILLOTOMES: {

                    monopolar_cutEndo(pH);
                    
                    break;
                }
            }
        }

        // Güç kaynağı kontrolü
        if ((true == pwrOkundu) && (true == gPwrYeni)) {

            if (gHighVolt <= 2U) {
                LOG_ERR("\x1b[1;30m%s: kısa devre, ADC=%lu\x1b[0m", pH->pCfg->pName, (unsigned long)gHighVolt);
                gPwrKoruma = 1U;
            }

            if ((((pRuntime->user_watt >= 10U) && (pRuntime->user_watt <= 45U)) || ((pRuntime->user_watt >= 50U) \
            && (pRuntime->user_watt <= 400U))) && (gHighVolt < 200U)) {
                
                gMonoPwrKoruma = 1U;
                LOG_ERR("\x1b[1;30m%s: %luW için ölçülen değer çok düşük , ADC=%lu\x1b[0m", pH->pCfg->pName, (unsigned long)pRuntime->user_watt, (unsigned long)gHighVolt);
            }
        }
    } else if (MONOPOLAR_DURUM_AKTIF == pRuntime->durum) {

        monopolar_stopCut(pH);
    }
}

/**
 * @brief CUT/RESECTION1/RESECTION2 başlatma ve çıkış gücü izleme
 * @param pH Kanal handle'ı
 * @retval None
 */
static void monopolar_cutCut(Monopolar_Handle_t *pH) {

    Monopolar_Runtime_t *pRt = &pH->runtime;

    if (MONOPOLAR_DURUM_BOSTA == pRt->durum) {
        
        if ((0U == gPlate100Overresistance) && (true == monopolar_cikisBaslat(pH, 0U))) {
            float x = pRt->pol;

            if (x >= 100.0f) {
                pRt->yuz_start = 1U;
                x = 100.0f;
            }

            x = (0.000022f * x * x * x) - (0.0205f * x * x) + (10.25f * x) + 287.0f;
            x /= 10.0f;

            genx_dacUygula(x);
            monopolar_aktiflestir(pH);
        }

    } else {

        if (((HAL_GetTick() - pRt->guc_tick) >= 100U) && (1U == pRt->op.start)) {

            uint32_t guc = gAdc1DmaBuff[ADC_CH_MONO_PWR];

            pRt->guc_tick = HAL_GetTick();

            if ((1U == pRt->yuz_start) && (guc > 70U)) {
                float x = pRt->pol;

                pRt->yuz_start = 0U;
                x = ((0.000021f * x * x * x) - (0.0205f * x * x) + (10.1f * x) + 287.0f);
                x /= 10.0f;

                genx_dacUygula(x);
            }

            float p = pRt->pol;
            uint16_t korumaVeri = (uint16_t)((0.0000278f * p * p * p) - (0.0383f * p * p) + (19.136f * p) + (683.43f));

            if ((p >= 50.0f) && (guc > (uint32_t)korumaVeri)) {
                LOG_ERR("\x1b[1;30m%s: çıkış aşırı yüklendi ADC=%lu > limit %u (pol %dW)\x1b[0m", pH->pCfg->pName,
                                        (unsigned long)guc, (unsigned)korumaVeri, (int)p);
                *pH->pCfg->pHataBayrak = 1U;
            }
        }
    }
}

/**
 * @brief Çıkış sahipliğini alır ve kanalı donanımsal olarak açar
 * @param pH Kanal handle'ı
 * @param pwmCCR TIM2 CCR değeri. 0 ise TIM2 durdurulur
 * @retval true çıkış açıldı, false başka kanal sahip
 */
static bool monopolar_cikisBaslat(Monopolar_Handle_t *pH, uint16_t pwmCCR) {

    const Monopolar_Config_t *pCfg = pH->pCfg;
    bool basladiMi = false;

    if (GENX_ERROR != genx_sahiplendir(&pH->runtime.op)) {

        LOG_INF("%s çıkış sahibi oldu", pH->pCfg->pName);
        (void)genx_sendCmd("tsw 255,0");

        if (0U == pwmCCR) {
            
            HAL_TIM_PWM_Stop(&htim2, TIM_CHANNEL_1);
        }

        if ( (MONOPOLAR_ISLEV_COAG == pH->pCfg->function) && ((MONOPOLAR_COAGMODE_SPRAY1 == pH->runtime.user_mode) || (MONOPOLAR_COAGMODE_SPRAY2 == pH->runtime.user_mode) 
        || (MONOPOLAR_COAGMODE_SPRAY3 == pH->runtime.user_mode) || (MONOPOLAR_COAGMODE_FULGURATION == pH->runtime.user_mode)) ) {
            
            HAL_GPIO_WritePin(SPRAY_RELAY_GPIO_Port, SPRAY_RELAY_Pin, GPIO_PIN_SET);
        }

        if (0U != pwmCCR) {
            __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_1, pwmCCR);
            HAL_TIM_PWM_Start(&htim2, TIM_CHANNEL_1);
        }

        genx_monoAc(pCfg->relay_pin, pCfg->mux_ch);

        if (MONOPOLAR_ISLEV_CUT == pCfg->function) {
            
            gMonopolarCutSes = 1U;
        } else {

            gMonopolarCoagSes = 1U;
        }

        genx_delay(200U);
        pH->runtime.guc_tick = HAL_GetTick();

        basladiMi = true;

    } else {
        LOG_WRN("\x1b[1;33m%s: Çıkış sahipliği başka kanala ait, başlatma reddedildi\x1b[0m", pCfg->pName);
        pH->runtime.op.start = 0U;
    }

    return basladiMi;
}

/**
 * @brief Kanalı aktif duruma geçirir ve LED'lerini yakar
 * @param pH Kanal handle'ı
 * @retval None
 */
static void monopolar_aktiflestir(Monopolar_Handle_t *pH) {

    pH->runtime.durum = MONOPOLAR_DURUM_AKTIF;
    monopolar_ledAc(pH->pCfg, true);

    LOG_INF("%s AÇIK : mod=%lu user=%luW pol=%dW dac=%u", pH->pCfg->pName, (unsigned long)pH->runtime.user_mode, 
                                (unsigned long)pH->runtime.user_watt, (int)pH->runtime.pol, (unsigned)gDacVeri);
}

/**
 * @brief Kanal LED'lerini ayarlar
 * @param pCfg Kanal yapısı
 * @param aktifMi true aktif, false boşta
 * @retval None
 */
static void monopolar_ledAc(const Monopolar_Config_t *pCfg, bool aktifMi) {

    HAL_GPIO_WritePin(pCfg->led_aktif.pPort, pCfg->led_aktif.pin, (true == aktifMi) ? GPIO_PIN_SET : GPIO_PIN_RESET);
    HAL_GPIO_WritePin(pCfg->led_beyaz.pPort, pCfg->led_beyaz.pin, (true == aktifMi) ? GPIO_PIN_RESET : GPIO_PIN_SET);
}

/**
 * @brief CUT çıkışını kapatır ve çıkış sahipliğini bırakır
 * @param pH Kanal handle'ı
 * @retval None
 */
static void monopolar_stopCut(Monopolar_Handle_t *pH) {

    const Monopolar_Config_t *pCfg = pH->pCfg;

    genx_dacUygula(0.0f);
    gMonopolarCutSes = 2U;
    genx_delay(100U);
    gEndoCutSay = 11U;
    genx_muxSecimi(0U);
    HAL_TIM_Base_Stop_IT(&htim5);
    gEndoMutex = NULL;
    HAL_GPIO_WritePin(MONO_KORUMA_GPIO_Port, MONO_KORUMA_Pin, GPIO_PIN_RESET);

    if (MONO1_RELAY_Pin == pCfg->relay_pin) {
        HAL_GPIO_WritePin(MONO1_RELAY_GPIO_Port, pCfg->relay_pin | PWR_ON_R_Pin, GPIO_PIN_RESET);
    }

    else if (MONO2_RELAY_Pin == pCfg->relay_pin) {
        HAL_GPIO_WritePin(MONO2_RELAY_GPIO_Port, pCfg->relay_pin | PWR_ON_R_Pin, GPIO_PIN_RESET);
    }
   
    HAL_TIM_PWM_Stop(&htim13, TIM_CHANNEL_1);
    HAL_TIM_PWM_Stop(&htim2, TIM_CHANNEL_1);
    HAL_GPIO_WritePin(FAN_R_GPIO_Port, FAN_R_Pin, GPIO_PIN_RESET);
    pH->runtime.durum = MONOPOLAR_DURUM_BOSTA;
    pH->runtime.yuz_start = 0U;

    monopolar_ledAc(pCfg, false);
    LOG_INF("%s KAPALI", pCfg->pName);
    
    genx_serbestBirak(&pH->runtime.op);
    genx_delay(300U);

    (void)genx_sendCmd("tsw 255,1");
}

/**
 * @brief BLEND1 başlatma ve çıkış gücü izleme
 * @param pH Kanal handle'ı
 * @retval None
 */
static void monopolar_cutBlend1(Monopolar_Handle_t *pH) {

    Monopolar_Runtime_t *pRt = &pH->runtime;

    if (MONOPOLAR_DURUM_BOSTA == pRt->durum) {

        if ((0U == gPlate100Overresistance) && (true == monopolar_cikisBaslat(pH, 212U))) {  // %80
            
            float x = pRt->pol;

            if (x >= 100.0f) {

                pRt->yuz_start = 1U;
                x = 100.0f;
            }

            x = (0.0000126f * x * x * x) - (0.0063f * x * x) + (1.6669f * x) + 31.0f;

            genx_dacUygula(x);
            monopolar_aktiflestir(pH);
        }
    } else {

        if (((HAL_GetTick() - pRt->guc_tick) >= 100U) && (1U == pRt->op.start)) {

            uint32_t guc = gAdc1DmaBuff[ADC_CH_MONO_PWR];

            pRt->guc_tick = HAL_GetTick();

            if ((1U == pRt->yuz_start) && (guc > 120U)) {
                
                float x = pRt->pol;

                pRt->yuz_start = 0U;
                x = (0.0000126f * x * x * x) - (0.0063f * x * x) + (1.6669f * x) + 31.0f;

                genx_dacUygula(x);
            }

            float p = pRt->pol;
            uint16_t korumaVeri = (uint16_t)((0.000186f * p * p * p) - (0.0928f * p * p) + (23.777f * p) + (548.8f));

            if ((p >= 30.0f) && (guc > (uint32_t)korumaVeri)) {
                LOG_ERR("\x1b[1;30m%s: çıkış aşırı yüklendi ADC=%lu > limit %u (pol %dW)\x1b[0m", pH->pCfg->pName,
                                            (unsigned long)guc, (unsigned)korumaVeri, (int)p);
                *pH->pCfg->pHataBayrak = 1U;
            }
        }
    }
}

/**
 * @brief BLEND2 başlatma ve çıkış gücü izleme
 * @param pH Kanal handle'ı
 * @retval None
 */
static void monopolar_cutBlend2(Monopolar_Handle_t *pH) {

    Monopolar_Runtime_t *pRt = &pH->runtime;

    if (MONOPOLAR_DURUM_BOSTA == pRt->durum) {

        if ((0U == gPlate100Overresistance) && (true == monopolar_cikisBaslat(pH, 160U))) {     // %60
            
            float x = pRt->pol;

            if (x >= 100.0f) {
                
                pRt->yuz_start = 1U;
                x = 100.0f;
            }

            x = (0.0000173f * x * x * x) - (0.00755f * x * x) + (1.9052f * x) + 33.0f;

            genx_dacUygula(x);
            monopolar_aktiflestir(pH);
        }

    } else {

        if (((HAL_GetTick() - pRt->guc_tick) >= 100U) && (1U == pRt->op.start)) {

            uint32_t guc = gAdc1DmaBuff[ADC_CH_MONO_PWR];

            pRt->guc_tick = HAL_GetTick();

            if ((1U == pRt->yuz_start) && (guc > 130U)) {
                
                float x = pRt->pol;

                pRt->yuz_start = 0U;
                x = (0.0000173f * x * x * x) - (0.00755f * x * x) + (1.9052f * x) + 33.0f;

                genx_dacUygula(x);
            }

            float p = pRt->pol;
            uint16_t korumaVeri = (uint16_t)((0.000115f * p * p * p) - (0.058f * p * p) + (18.493f * p) + (704.0f));

            if ((p >= 30.0f) && (guc > (uint32_t)korumaVeri)) {
                LOG_ERR("\x1b[1;30m%s: çıkış aşırı yüklendi ADC=%lu > limit %u (pol %dW)\x1b[0m", pH->pCfg->pName,
                                            (unsigned long)guc, (unsigned)korumaVeri, (int)p);
                *pH->pCfg->pHataBayrak = 1U;
            }
        }
    }
}

/**
 * @brief BLEND3 başlatma ve çıkış gücü izleme
 * @param pH Kanal handle'ı
 * @retval None
 */
static void monopolar_cutBlend3(Monopolar_Handle_t *pH) {

    Monopolar_Runtime_t *pRt = &pH->runtime;

    if (MONOPOLAR_DURUM_BOSTA == pRt->durum) {
        
        if ((0U == gPlate100Overresistance) && (true == monopolar_cikisBaslat(pH, 127U))) {     // %50
            
            float x = pRt->pol;

            if (x >= 100.0f) {
                
                pRt->yuz_start = 1U;
                x = 100.0f;
            }

            x = (0.000039f * x * x * x) - (0.0135f * x * x) + (2.5977f * x) + 33.355f;

            genx_dacUygula(x);
            monopolar_aktiflestir(pH);
        }
    } else {

        if (((HAL_GetTick() - pRt->guc_tick) >= 100U) && (1U == pRt->op.start)) {

            uint32_t guc = gAdc1DmaBuff[ADC_CH_MONO_PWR];

            pRt->guc_tick = HAL_GetTick();

            if ((1U == pRt->yuz_start) && (guc > 130U)) {
                
                float x = pRt->pol;

                pRt->yuz_start = 0U;
                x = (0.000039f * x * x * x) - (0.0135f * x * x) + (2.5977f * x) + 33.355f;

                genx_dacUygula(x);
            }

            float p = pRt->pol;
            uint16_t korumaVeri = (uint16_t)((0.000465f * p * p * p) - (0.1818f * p * p) + (34.623f * p) + (319.0f));

            if ((p >= 30.0f) && (guc > (uint32_t)korumaVeri)) {
                LOG_ERR("\x1b[1;30m%s: çıkış aşırı yüklendi ADC=%lu > limit %u (pol %dW)\x1b[0m", pH->pCfg->pName,
                                            (unsigned long)guc, (unsigned)korumaVeri, (int)p);
                *pH->pCfg->pHataBayrak = 1U;
            }
        }
    }
}

/**
 * @brief Endocut başlatma
 * @param pH Kanal handle'ı
 * @retval None
 */
static void monopolar_cutEndo(Monopolar_Handle_t *pH) {
    
    if ((MONOPOLAR_DURUM_BOSTA == pH->runtime.durum) && (0U == gPlate100Overresistance)) {
        if (true == monopolar_cikisBaslat(pH, 0U)) {
            genx_dacUygula(0.0f);
            gEndoCutSay = 0U;
            gEndoMutex = pH;
            HAL_TIM_Base_Start_IT(&htim5);
            monopolar_aktiflestir(pH);
        }
    }
}

/**
 * @brief Start bayrağına göre mod fonksiyonunu veya durdurmayı çağırır
 * @param pH Kanal handle'ı
 * @retval None
 */
static void monopolar_yonetCoag(Monopolar_Handle_t *pH) {

    Monopolar_Runtime_t *pRt = &pH->runtime;

    if (1U == pRt->op.start) {

        if (true == genx_modEtkinMi(&pH->runtime.op, pRt->user_mode)) {
            
            switch (pRt->user_mode) {

                case MONOPOLAR_COAGMODE_CONTACT: {
                    monopolar_coagContact(pH);
                    break;
                }

                case MONOPOLAR_COAGMODE_SPRAY1: {

                    monopolar_coagSpray1(pH);

                    break;
                }

                case MONOPOLAR_COAGMODE_SPRAY2: {

                    monopolar_coagSpray2(pH);
                    
                    break;
                }

                case MONOPOLAR_COAGMODE_SPRAY3:
                case MONOPOLAR_COAGMODE_FULGURATION: {
                    
                    monopolar_coagSpray3(pH);
                    
                    break;
                }
            }
        }

        if ((true == gPwrYeni) && (pRt->user_watt >= 10U) && (pRt->user_watt <= 120U)) {

            if (gHighVolt <= 2U) {
                LOG_ERR("\x1b[1;30m%s: kısa devre, ADC=%lu\x1b[0m", pH->pCfg->pName, (unsigned long)gHighVolt);
                gPwrKoruma = 1U;
            }

            if (gHighVolt < 200U) {
                gMonoPwrKoruma = 1U;
            }
        }
    } else if (MONOPOLAR_DURUM_AKTIF == pRt->durum) {

        monopolar_stopCoag(pH);
    }
}

/**
 * @brief COAG CONTACT başlatma
 * @param pH Kanal handle'ı
 * @retval None
 */
static void monopolar_coagContact(Monopolar_Handle_t *pH) {

    if ((MONOPOLAR_DURUM_BOSTA == pH->runtime.durum) && (0U == gPlate100Overresistance)) {

        if (true == monopolar_cikisBaslat(pH, 108U)) {
            
            float x = pH->runtime.pol;      // kullanıcı değeri bozulmaz

            x = (0.000087f * x * x * x) - (0.021f * x * x) + (3.0f * x) + 29.0f;

            genx_dacUygula(x);
            monopolar_aktiflestir(pH);
        }
    }
}

/**
 * @brief COAG SPRAY1 başlatma
 * @param pH Kanal handle'ı
 * @retval None
 */
static void monopolar_coagSpray1(Monopolar_Handle_t *pH) {

    if ((MONOPOLAR_DURUM_BOSTA == pH->runtime.durum) && (0U == gPlate100Overresistance)) {
        
        if (true == monopolar_cikisBaslat(pH, 20U)) {
            
            float x = pH->runtime.pol;      // kullanıcı değeri bozulmaz

            x = (0.000007f * x * x * x) - (0.0153f * x * x) + (3.5f * x) + 50.7f;

            genx_dacUygula(x);
            monopolar_aktiflestir(pH);
        }
    }
}

/**
 * @brief COAG SPRAY2 başlatma
 * @param pH Kanal handle'ı
 * @retval None
 */
static void monopolar_coagSpray2(Monopolar_Handle_t *pH) {

    if ((MONOPOLAR_DURUM_BOSTA == pH->runtime.durum) && (0U == gPlate100Overresistance)) {
        if (true == monopolar_cikisBaslat(pH, 22U)) {
            
            float x = pH->runtime.pol;      // kullanıcı değeri bozulmaz

            x = (0.00007f * x * x * x) - (0.0234f * x * x) + (3.7182f * x) + 42.463f;

            genx_dacUygula(x);
            monopolar_aktiflestir(pH);
        }
    }
}

/**
 * @brief COAG SPRAY3 ve FULGURATION başlatma
 * @param pH Kanal handle'ı
 * @retval None
 */
static void monopolar_coagSpray3(Monopolar_Handle_t *pH) {

    if ((MONOPOLAR_DURUM_BOSTA == pH->runtime.durum) && (0U == gPlate100Overresistance)) {
        if (true == monopolar_cikisBaslat(pH, 24U)) {
            
            float x = pH->runtime.pol;      // kullanıcı değeri bozulmaz

            x = (0.00009f * x * x * x) - (0.0244f * x * x) + (3.6567f * x) + 40.692f;

            genx_dacUygula(x);
            monopolar_aktiflestir(pH);
        }
    }
}

/**
 * @brief COAG çıkışını kapatır ve çıkış sahipliğini bırakır
 * @param pH Kanal handle'ı
 * @retval None
 */
static void monopolar_stopCoag(Monopolar_Handle_t *pH) {

    const Monopolar_Config_t *pCfg = pH->pCfg;

    genx_dacUygula(0.0f);
    gMonopolarCoagSes = 2U;
    genx_delay(100U);
    genx_muxSecimi(0U);
    HAL_GPIO_WritePin(MONO_KORUMA_GPIO_Port, MONO_KORUMA_Pin, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(SPRAY_RELAY_GPIO_Port, SPRAY_RELAY_Pin, GPIO_PIN_RESET);

    if (MONO1_RELAY_Pin == pCfg->relay_pin) {
        HAL_GPIO_WritePin(MONO1_RELAY_GPIO_Port, pCfg->relay_pin | PWR_ON_R_Pin, GPIO_PIN_RESET);
    }

    else if (MONO2_RELAY_Pin == pCfg->relay_pin) {
        HAL_GPIO_WritePin(MONO2_RELAY_GPIO_Port, pCfg->relay_pin | PWR_ON_R_Pin, GPIO_PIN_RESET);
    }

    HAL_GPIO_WritePin(FAN_R_GPIO_Port, FAN_R_Pin, GPIO_PIN_RESET);
    HAL_TIM_PWM_Stop(&htim13, TIM_CHANNEL_1);
    HAL_TIM_PWM_Stop(&htim2, TIM_CHANNEL_1);
    pH->runtime.durum = MONOPOLAR_DURUM_BOSTA;
    monopolar_ledAc(pCfg, false);
    LOG_INF("%s KAPALI", pCfg->pName);
    genx_serbestBirak(&pH->runtime.op);
    genx_delay(300U);
    (void)genx_sendCmd("tsw 255,1");
}