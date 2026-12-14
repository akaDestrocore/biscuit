/**
 * ╔═══════════════════════════════════════════════════════════════════════╗
 * ║                              GENX-400HF-L                             ║
 * ╚═══════════════════════════════════════════════════════════════════════╝
 *
 * @file    input.c
 * @brief   Start bayraklarının yönetimi
 *
 * @author  destrocore
 * @date    2026
 */

#include "genx.h"
#define LOG_TAG "input"

/* ============================================================
 * Özel: modül sabitleri
 * ============================================================*/
static uint32_t gPedalError2Burst = 0U;
static uint32_t gHandBirakma = 0U;
static uint32_t gHandBasma = 0U;
static uint32_t gTekPedalBirakma = 0U;
static uint32_t gTekPedalBasma = 0U;

/* ============================================================
 * Özel fonksiyon prototipleri
 * ============================================================*/
static void input_autoStopTemizle(void);
static void input_bipolarTara(void);

/* ============================================================
 * Genel API
 * ============================================================*/

/**
 * @brief Ham pedal/kalem/el sinyallerini Start bayraklarına dönüştürür
 * @retval None
 */
void input_yonet(void) {

    if (UI_PAGE_MAIN == gAcikSayfa) {

        bool basildi;
        bool izinVerildi;

        monopolar_girisTara(&gMono1Cut);
        monopolar_girisTara(&gMono1Coag);
        monopolar_girisTara(&gMono2Cut);
        monopolar_girisTara(&gMono2Coag);

        input_bipolarTara();

        // -- Pedal seçilmedi (Error-3) --------------------------
        basildi = (GPIO_PIN_RESET == HAL_GPIO_ReadPin(CIFT_PEDAL_CUT_GPIO_Port, CIFT_PEDAL_CUT_Pin)) \
                    || (GPIO_PIN_RESET == HAL_GPIO_ReadPin(CIFT_PEDAL_COAG_GPIO_Port, CIFT_PEDAL_COAG_Pin));
        izinVerildi = (PEDAL_NONE == gSeciliPedal) && (ALARM_PLATE_OFF == gAlarmPlate) && (0U == gPedalError3) \
                        && (false == genx_baskaAktifVarMi(NULL));

        if (GENX_SUCCESS == genx_sayacBittiMi(basildi && izinVerildi, &gPedalError2Burst)) {
            gPedalError3 = 1U;
        }
    }
}

/* ================================================================
 * Yardımcı fonskiyonlar
 * ================================================================*/

/**
 * @brief Her iki bipolar COAG kanalın autostop kurulumunu ve ligasure watt değerini sıfırlar
 * @retval None
 */
static void input_autoStopTemizle(void) {

    gBipolar1Coag.runtime.autostop_etkin = 0U;
    gBipolar2Coag.runtime.autostop_etkin = 0U;
    gLigasureWattYaz = 0U;
}

/**
 * @brief Bipolar pedal/tek pedal/hand girişlerini Start bayraklarına dönüştürür
 * @retval None
 */
static void input_bipolarTara(void) {
    
    Bipolar_Runtime_t *pB1Cut = &gBipolar1Cut.runtime;
    Bipolar_Runtime_t *pB1Coag = &gBipolar1Coag.runtime;
    Bipolar_Runtime_t *pB2Cut = &gBipolar2Cut.runtime;
    Bipolar_Runtime_t *pB2Coag = &gBipolar2Coag.runtime;

    bool izinVerildi;
    bool modAktif;

    // -- Bipolar1 CUT ---------------------------------------
    izinVerildi = (false == genx_baskaAktifVarMi(NULL));

    if (GENX_SUCCESS == genx_sayacBittiMi(BIPOLAR1_CUT_AYAK_BASILI() && izinVerildi, &pB1Cut->basma)) {
        pB1Cut->birakma = 0U;
        pB1Cut->op.start = 1U;
        LOG_INF("%s pedal basıldı", gBipolar1Cut.pCfg->pName);
    }

    if (GENX_SUCCESS == genx_sayacBittiMi(BIPOLAR1_CUT_AYAK_SERBEST() && (1U == pB1Cut->op.start), &pB1Cut->birakma)) {
        pB1Cut->basma = 0U;
        pB1Cut->op.start = 0U;
        LOG_INF("%s pedal bırakıldı", gBipolar1Cut.pCfg->pName);
    }

    // -- Bipolar1 COAG --------------------------------------
    izinVerildi = (false == genx_baskaAktifVarMi(NULL)) && (0U == gAutoStopCiftPedal) && (0U == gAutoStopTekPedal) && (0U == gBipolarHand);
    modAktif = (0U == gAutoStopTekPedal) && (0U == gBipolarHand) && ((1U == pB1Coag->op.start)
                || (1U == gAutoStopCiftPedal)) && (PEDAL_BIPOLAR2 != gSeciliPedal);

    const Bipolar_ModeInfo_t *pModBilgi = bipolar_modBul(gBipolar1Coag.pCfg->function, gBipolar1Coag.runtime.user_mode);

    if (GENX_SUCCESS == genx_sayacBittiMi(BIPOLAR1_COAG_AYAK_BASILI() && izinVerildi, &pB1Coag->basma)) {
        pB1Coag->birakma = 0U;
        pB1Coag->op.start = 1U;
        gAutoStopCiftPedal = 1U;
        LOG_INF("%s pedal basıldı", gBipolar1Coag.pCfg->pName);
        
        if ((NULL != pModBilgi) && (0U != pModBilgi->stop_high)) {
            gLigasurePedal = 1U;
            LOG_INF("%s ligature aktif", gBipolar1Coag.pCfg->pName);
        }
    }

    if (GENX_SUCCESS == genx_sayacBittiMi(BIPOLAR1_COAG_AYAK_SERBEST() && modAktif, &pB1Coag->birakma)) {
        pB1Coag->basma = 0U;
        pB1Coag->op.start = 0U;
        gAutoStopCiftPedal = 0U;
        LOG_INF("%s pedal bırakıldı", gBipolar1Coag.pCfg->pName);
        input_autoStopTemizle();
        if ((NULL != pModBilgi) && (0U != pModBilgi->stop_high)) {
          gLigasurePedal = 0U;
          LOG_INF("%s ligature pasif", gBipolar1Coag.pCfg->pName);
        }
    }

    // -- Bipolar2 CUT ---------------------------------------
    if (0 != BIPOLAR2_CUT_MASK) {
        izinVerildi = (false == genx_baskaAktifVarMi(NULL));

        if (GENX_SUCCESS == genx_sayacBittiMi(BIPOLAR2_CUT_SEAL_AYAK_BASILI() && izinVerildi, &pB2Cut->basma)) {
            pB2Cut->birakma = 0U;
            pB2Cut->op.start = 1U;
            LOG_INF("%s pedal basıldı", gBipolar2Cut.pCfg->pName);
        }

        if (GENX_SUCCESS == genx_sayacBittiMi(BIPOLAR2_CUT_SEAL_AYAK_SERBEST() && (1U == pB2Cut->op.start), &pB2Cut->birakma)) {
            pB2Cut->basma = 0U;
            pB2Cut->op.start = 0U;
            LOG_INF("%s pedal bırakıldı", gBipolar2Cut.pCfg->pName);
        }
    }

    // -- Bipolar2 COAG --------------------------------------
    if (0 != BIPOLAR2_COAG_MASK) {
        izinVerildi = (false == genx_baskaAktifVarMi(NULL)) && (0U == gAutoStopCiftPedal) && (0U == gAutoStopTekPedal) && (0U == gBipolarHand);
        modAktif = (0U == gAutoStopTekPedal) && (0U == gBipolarHand) && ((1U == pB2Coag->op.start) || (1U == gAutoStopCiftPedal)) \
                    && (PEDAL_BIPOLAR2 == gSeciliPedal);

        pModBilgi = bipolar_modBul(gBipolar2Coag.pCfg->function, gBipolar2Coag.runtime.user_mode);
                    
        if (GENX_SUCCESS == genx_sayacBittiMi(BIPOLAR2_COAG_SEAL_AYAK_BASILI() && izinVerildi, &pB2Coag->basma)) {

            pB2Coag->birakma = 0U;
            pB2Coag->op.start = 1U;
            gAutoStopCiftPedal = 1U;
            LOG_INF("%s pedal basıldı", gBipolar2Coag.pCfg->pName);
            if ((NULL != pModBilgi) && (0U != pModBilgi->stop_high)) {
                LOG_INF("%s ligature aktif", gBipolar2Coag.pCfg->pName);
                gLigasurePedal = 1U;
            }
        }

        if (GENX_SUCCESS == genx_sayacBittiMi(BIPOLAR2_COAG_SEAL_AYAK_SERBEST() && modAktif, &pB2Coag->birakma)) {
            pB2Coag->basma = 0U;
            pB2Coag->op.start = 0U;
            gAutoStopCiftPedal = 0U;
            LOG_INF("%s pedal bırakıldı", gBipolar2Coag.pCfg->pName);
            input_autoStopTemizle();
            if ((NULL != pModBilgi) && (0U != pModBilgi->stop_high)) {
                LOG_INF("%s ligature pasif", gBipolar2Coag.pCfg->pName);
                gLigasurePedal = 0U;
            }
        }
    }

    // -- Bipolar tek pedal ----------------------------------
    izinVerildi = (false == genx_baskaAktifVarMi(NULL)) && (0U == gAutoStopTekPedal) && (0U == gBipolarHand);
    modAktif = (1U == pB1Coag->op.start) && (1U == gAutoStopTekPedal) && (0U == gBipolarHand);

    if (GENX_SUCCESS == genx_sayacBittiMi(BIPOLAR_TEK_PEDAL_BASILI() && izinVerildi, &gTekPedalBasma)) {
        gTekPedalBirakma = 0U;
        pB1Coag->op.start = 1U;
        gAutoStopTekPedal = 1U;
        LOG_INF("%s tek pedal basıldı", gBipolar1Coag.pCfg->pName);
    }

    if (GENX_SUCCESS == genx_sayacBittiMi(BIPOLAR_TEK_PEDAL_SERBEST() && modAktif, &gTekPedalBirakma)) {
        gTekPedalBasma = 0U;
        pB1Coag->op.start = 0U;
        gAutoStopTekPedal = 0U;
        LOG_INF("%s tek pedal bırakıldı", gBipolar1Coag.pCfg->pName);
        input_autoStopTemizle();
    }

    // -- Bipolar hand ---------------------------------------
    izinVerildi = (0U == pB1Coag->op.start) && (0U == gAutoStop2) && (1U == gBipolarHand) 
                && (PEDAL_BIPOLAR1 != gSeciliPedal) && (PEDAL_BIPOLAR2 != gSeciliPedal) 
                && (0U == pB2Cut->op.start) && (0U == pB2Coag->op.start) && (false == genx_baskaAktifVarMi(NULL));
    
    modAktif = ((1U == pB1Coag->op.start) || (1U == gAutoStop2) || (1U == pB2Coag->op.start)) && (1U == gBipolarHand);

    if (NULL != gBipolarHandSahibi) {
        pModBilgi = bipolar_modBul(gBipolarHandSahibi->pCfg->function, gBipolarHandSahibi->runtime.user_mode);
    } else {
        pModBilgi = NULL;
    }


    if (GENX_SUCCESS == genx_sayacBittiMi(BIPOLAR_HAND_BASILI() && izinVerildi, &gHandBasma)) {

        gHandBirakma = 0U;

        if (NULL != gBipolarHandSahibi) {
            
            gBipolarHandSahibi->runtime.op.start = 1U;

            if ((NULL != pModBilgi) && (0U != pModBilgi->stop_high)) {
                LOG_INF("%s ligature aktif", gBipolarHandSahibi->pCfg->pName);
                gLigasurePedal = 1U;
            }
        }
    }

    if (GENX_SUCCESS == genx_sayacBittiMi(BIPOLAR_HAND_SERBEST() && modAktif, &gHandBirakma)) {

        gHandBasma = 0U;

        input_autoStopTemizle();

        if (NULL != gBipolarHandSahibi) {
            gBipolarHandSahibi->runtime.op.start = 0U;

            if ((NULL != pModBilgi) && (0U != pModBilgi->stop_high)) {
                gAutoStop2 = 0U;
                gLigasurePedal = 0U;
                LOG_INF("%s ligature pasif", gBipolarHandSahibi->pCfg->pName);
            }
        }
    }

}