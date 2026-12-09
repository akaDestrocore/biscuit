/**
 * ╔═══════════════════════════════════════════════════════════════════════╗
 * ║                              GENX-400HF-L                             ║
 * ╚═══════════════════════════════════════════════════════════════════════╝
 *
 * @file    core.c
 * @brief   Modüller arası paylaşılan durum ve donanım yardımcıları
 *
 * @author  destrocore
 * @date    2026
 */

#include "genx.h"
#define LOG_TAG "core"

// -- Numaralı komutlar için kullanılacak olan global bir buffer 
char gNumBuff[NEXTION_CMD_MAX_LEN + 1U];

// -- ADC / DAC ------------------------------------------------

// DMA buraya CPU'yu meşgul etmeye gerek kalmadan arka planda yazacak
volatile uint16_t gAdc1DmaBuff[5];

volatile uint8_t gDacVeri = 0U;
bool gPwrYeni = false;
uint32_t gHighVolt = 0U;

// -- Pedal yardımcı bayrakları ----------------------------
Pedal_e gSeciliPedal = PEDAL_NONE;

// -- Bipolar yardımcı bayrakları ------------------------------
uint32_t gLigasureWattYaz = 0U;
uint8_t gBipolarAutoStop = 0U;
uint8_t gLigasureStart = 0U;
uint8_t gLigasurePedal = 0U;
uint8_t gAutoStop2 = 0U;
uint8_t gBipolarHand = 0U;
uint8_t gAutoStopTekPedal = 0U;
uint8_t gAutoStopCiftPedal = 0U;

// -- Hata bayrakları ------------------------------------------
uint8_t gMono1Koruma = 0U;
uint8_t gMono2Koruma = 0U;
uint8_t gPwrKoruma = 0U;
uint8_t gMonoPwrKoruma = 0U;
uint8_t gPedalError3 = 0U;
uint8_t gBipolarKoruma = 0U;
uint8_t gBiPwrKoruma = 0U;

// -- Kanal kaydı ve çıkış sahipliği ---------------------------
static Core_Channel_t *gpChannels[CORE_MAX_CH];
static uint8_t gChannelCount = 0U;
static const Core_Channel_t *gMutex = NULL;

// -- Sayfa/plate/alarm ----------------------------------------
uint8_t gPlate100Overresistance = 0U;
uint8_t gMonopolarCutSes = 0U;
uint8_t gMonopolarCoagSes = 0U;
UI_Page_e gAcikSayfa = UI_PAGE_BOOT;
uint8_t gAlarmPlate = ALARM_PLATE_OFF;
uint32_t gPlate = 0U;
uint8_t gPlateError = 0U;
uint8_t gDusukOncelikAlarm = 0U;
uint32_t gDusukAlarmBasla = 0U;
uint8_t gBipolarCutSes = 0U;
uint8_t gBipolarCoagSes = 0U;
volatile uint16_t gBeepTick = 0U;
volatile bool gBeepAktif = false;

// -- Ekran ayarları -------------------------------------------
uint32_t gEndoCutKademe = 1U;
uint32_t gEndoCoagKademe = 1U;
uint32_t gEndoCutSure = 1U;
uint32_t gEndoCoagSure = 1U;
uint32_t gSesVeri = 0U;

// -- Canlı konfigürasyon --------------------------------------
typedef struct {
    uint16_t ref_no;
    uint32_t mode_mask[BUS_COUNT];
} Core_Model_t;

#define CORE_MASK_MONO_CUT  (CORE_BIT(MONOPOLAR_CUTMODE_CUT) | CORE_BIT(MONOPOLAR_CUTMODE_BLEND1) \
							| CORE_BIT(MONOPOLAR_CUTMODE_BLEND2) | CORE_BIT(MONOPOLAR_CUTMODE_BLEND3))
#define CORE_MASK_MONO_ENDO (CORE_BIT(MONOPOLAR_CUTMODE_POLYPECTOMY) | CORE_BIT(MONOPOLAR_CUTMODE_PAPILLOTOMES))
#define CORE_MASK_MONO_TURP  (CORE_BIT(MONOPOLAR_CUTMODE_RESECTION1) | CORE_BIT(MONOPOLAR_CUTMODE_RESECTION2))
#define CORE_MASK_MONO_COAG (CORE_BIT(MONOPOLAR_COAGMODE_CONTACT) | CORE_BIT(MONOPOLAR_COAGMODE_SPRAY1) \
                            | CORE_BIT(MONOPOLAR_COAGMODE_SPRAY2) | CORE_BIT(MONOPOLAR_COAGMODE_SPRAY3) \
                            | CORE_BIT(MONOPOLAR_COAGMODE_FULGURATION))
#define CORE_MASK_BIP_COAG_SEAL (CORE_BIT(BIPOLAR_SEAL_COAGMODE_LIGATION) | CORE_BIT(BIPOLAR_SEAL_COAGMODE_SEALSURE) \
								| CORE_BIT(BIPOLAR_SEAL_COAGMODE_TISSUELOCK))
#define CORE_MASK_BIP_COAG_STD (CORE_BIT(BIPOLAR_STD_COAGMODE_STANDARD) | CORE_BIT(BIPOLAR_STD_COAGMODE_FORCED) \
								| CORE_BIT(BIPOLAR_STD_COAGMODE_STOP) | CORE_BIT(BIPOLAR_STD_COAGMODE_START))

static const Core_Model_t gModelTable[] = {
    { 101, {
        [BUS_MONO1_CUT] = CORE_MASK_MONO_CUT,
        [BUS_MONO1_COAG] = CORE_MASK_MONO_COAG,
        [BUS_MONO2_CUT] = CORE_MASK_MONO_CUT,
        [BUS_MONO2_COAG] = CORE_MASK_MONO_COAG,
        [BUS_BIPOLAR1_CUT] = CORE_BIT(BIPOLAR_CUTMODE_CUTTING),
        [BUS_BIPOLAR1_COAG] = CORE_MASK_BIP_COAG_STD
    } },
    { 103, {
        [BUS_MONO1_CUT] = CORE_MASK_MONO_CUT | CORE_MASK_MONO_ENDO | CORE_MASK_MONO_TURP,
        [BUS_MONO1_COAG] = CORE_MASK_MONO_COAG,
        [BUS_MONO2_CUT] = CORE_MASK_MONO_CUT | CORE_MASK_MONO_TURP,
        [BUS_MONO2_COAG] = CORE_MASK_MONO_COAG,
        [BUS_BIPOLAR1_CUT] = CORE_BIT(BIPOLAR_CUTMODE_CUTTING) | CORE_BIT(BIPOLAR_CUTMODE_BIREZO) \
                            | CORE_BIT(BIPOLAR_CUTMODE_BIVAPO) | CORE_BIT(BIPOLAR_CUTMODE_SCISSORS),
        [BUS_BIPOLAR1_COAG] = CORE_MASK_BIP_COAG_STD
    } },
    { 104, {
        [BUS_MONO1_CUT] = CORE_MASK_MONO_CUT,
        [BUS_MONO1_COAG] = CORE_MASK_MONO_COAG,
        [BUS_MONO2_CUT] = CORE_MASK_MONO_CUT,
        [BUS_MONO2_COAG] = CORE_MASK_MONO_COAG,
        [BUS_BIPOLAR1_CUT] = CORE_BIT(BIPOLAR_CUTMODE_CUTTING),
        [BUS_BIPOLAR1_COAG] = CORE_MASK_BIP_COAG_STD
        // TODO: RF
    } },
    { 102, {
        [BUS_MONO1_CUT] = CORE_MASK_MONO_CUT | CORE_MASK_MONO_ENDO,
        [BUS_MONO1_COAG] = CORE_MASK_MONO_COAG,
        [BUS_MONO2_CUT] = CORE_MASK_MONO_CUT,
        [BUS_MONO2_COAG] = CORE_MASK_MONO_COAG,
        [BUS_BIPOLAR1_CUT] = CORE_BIT(BIPOLAR_CUTMODE_CUTTING) | CORE_BIT(BIPOLAR_CUTMODE_BIREZO) \
                            | CORE_BIT(BIPOLAR_CUTMODE_BIVAPO) | CORE_BIT(BIPOLAR_CUTMODE_SCISSORS),
        [BUS_BIPOLAR1_COAG] = CORE_MASK_BIP_COAG_STD
    } },
    { 105, {
        [BUS_MONO1_CUT] = CORE_MASK_MONO_CUT | CORE_MASK_MONO_ENDO | CORE_MASK_MONO_TURP,
        [BUS_MONO1_COAG] = CORE_MASK_MONO_COAG,
        [BUS_MONO2_CUT] = CORE_MASK_MONO_CUT,
        [BUS_MONO2_COAG] = CORE_MASK_MONO_COAG,
        [BUS_BIPOLAR1_CUT] = CORE_BIT(BIPOLAR_CUTMODE_CUTTING) | CORE_BIT(BIPOLAR_CUTMODE_BIREZO) \
                            | CORE_BIT(BIPOLAR_CUTMODE_BIVAPO) | CORE_BIT(BIPOLAR_CUTMODE_SCISSORS),
        [BUS_BIPOLAR1_COAG] = CORE_MASK_BIP_COAG_STD
    } },
    { 201, {
        [BUS_MONO1_CUT] = CORE_MASK_MONO_CUT,
        [BUS_MONO1_COAG] = CORE_MASK_MONO_COAG,
        [BUS_MONO2_CUT] = CORE_MASK_MONO_CUT,
        [BUS_MONO2_COAG] = CORE_MASK_MONO_COAG,
        [BUS_BIPOLAR1_CUT] = CORE_BIT(BIPOLAR_CUTMODE_CUTTING),
        [BUS_BIPOLAR1_COAG] = CORE_MASK_BIP_COAG_STD
    } },
    { 202, {
        [BUS_MONO1_CUT] = CORE_MASK_MONO_CUT | CORE_MASK_MONO_ENDO | CORE_MASK_MONO_TURP,
        [BUS_MONO1_COAG] = CORE_MASK_MONO_COAG,
        [BUS_MONO2_CUT] = CORE_MASK_MONO_CUT,
        [BUS_MONO2_COAG] = CORE_MASK_MONO_COAG,
        [BUS_BIPOLAR1_CUT] = CORE_BIT(BIPOLAR_CUTMODE_CUTTING) | CORE_BIT(BIPOLAR_CUTMODE_SCISSORS) 
                            | CORE_BIT(BIPOLAR_CUTMODE_BIREZO) |  CORE_BIT(BIPOLAR_CUTMODE_BIVAPO),
        [BUS_BIPOLAR1_COAG] = CORE_MASK_BIP_COAG_STD
    } },
    { 203, {
        [BUS_MONO1_CUT] = CORE_MASK_MONO_CUT | CORE_MASK_MONO_ENDO | CORE_MASK_MONO_TURP,
        [BUS_MONO1_COAG] = CORE_MASK_MONO_COAG,
        [BUS_MONO2_CUT] = CORE_MASK_MONO_CUT,
        [BUS_MONO2_COAG] = CORE_MASK_MONO_COAG,
        [BUS_BIPOLAR1_CUT] = CORE_BIT(BIPOLAR_CUTMODE_CUTTING) | CORE_BIT(BIPOLAR_CUTMODE_BIREZO) \
                            | CORE_BIT(BIPOLAR_CUTMODE_BIVAPO) | CORE_BIT(BIPOLAR_CUTMODE_SCISSORS),
        [BUS_BIPOLAR1_COAG] = CORE_MASK_BIP_COAG_STD,
        [BUS_BIPOLAR2_CUT] = CORE_BIT(BIPOLAR_CUTMODE_CUTTING) | CORE_BIT(BIPOLAR_CUTMODE_BIREZO) \
                            | CORE_BIT(BIPOLAR_CUTMODE_BIVAPO) | CORE_BIT(BIPOLAR_CUTMODE_SCISSORS),
        [BUS_BIPOLAR2_COAG] = CORE_MASK_BIP_COAG_SEAL
    } }
};
                                    //  GENX100 GENX200 GENX300 GENX400     GENX100 GENX200 GENX300 GENX400 
static const Core_ModeLimit_t gMonoCutLimits[] = {
    { MONOPOLAR_CUTMODE_CUT,            { 100U,     200U,   300U,   400U }, { 100U,     200U,   350U,   400U } },
    { MONOPOLAR_CUTMODE_BLEND1,         { 90U,      200U,   250U,   250U }, { 90U,      200U,   250U,   250U } },
    { MONOPOLAR_CUTMODE_BLEND2,         { 70U,      150U,   200U,   200U }, { 70U,      150U,   200U,   200U } },
    { MONOPOLAR_CUTMODE_BLEND3,         { 50U,      100U,   150U,   150U }, { 50U,      100U,   150U,   150U } },
    { MONOPOLAR_CUTMODE_POLYPECTOMY,    { 0U,       210U,   350U,   350U }, { 0U,       210U,   350U,   350U } },
    { MONOPOLAR_CUTMODE_PAPILLOTOMES,   { 0U,       154U,   154U,   154U }, { 0U,       154U,   154U,   154U } },
    { MONOPOLAR_CUTMODE_RESECTION1,     { 0U,       200U,   300U,   300U }, { 0U,       200U,   300U,   300U } },
    { MONOPOLAR_CUTMODE_RESECTION2,     { 0U,       200U,   300U,   300U }, { 0U,       200U,   300U,   300U } },
    { 0U,                               { 0U,       0U,     0U,     0U   }, { 0U,       0U,     0U,     0U   } }
};

static const Core_ModeLimit_t gMonoCoagLimits[] = {
    { MONOPOLAR_COAGMODE_CONTACT,       { 100U,     120U,   120U,   120U }, { 100U,     120U,   120U,   120U } },
    { MONOPOLAR_COAGMODE_SPRAY1,        { 100U,     100U,   100U,   100U }, { 100U,     100U,   100U,   100U } },
    { MONOPOLAR_COAGMODE_SPRAY2,        { 100U,     100U,   100U,   100U }, { 100U,     100U,   100U,   100U } },
    { MONOPOLAR_COAGMODE_SPRAY3,        { 100U,     100U,   100U,   100U }, { 100U,     100U,   100U,   100U } },
    { MONOPOLAR_COAGMODE_FULGURATION,   { 100U,     100U,   100U,   100U }, { 100U,     100U,   100U,   100U } },
    { 0U,                               { 0U,       0U,     0U,     0U   }, { 0U,       0U,     0U,     0U   } }
};

static const Core_ModeLimit_t gBipCutLimits[] = {
    { BIPOLAR_CUTMODE_CUTTING,          { 200U,     200U,   200U,   200U }, { 185U,     185U,   185U,   185U } },
    { BIPOLAR_CUTMODE_SCISSORS,         { 200U,     200U,   200U,   200U }, { 185U,     185U,   185U,   185U } },
    { BIPOLAR_CUTMODE_BIVAPO,           { 200U,     200U,   200U,   200U }, { 185U,     185U,   185U,   185U } },
    { BIPOLAR_CUTMODE_BIREZO,           { 200U,     200U,   200U,   200U }, { 185U,     185U,   185U,   185U } },
    { 0U,                               { 0U,       0U,     0U,     0U   }, { 0U,       0U,     0U,     0U   } }
};

static const Core_ModeLimit_t gBipCoagLimits[] = {
    { BIPOLAR_STD_COAGMODE_STANDARD,    { 100U,     150U,   150U,   150U }, { 100U,     150U,   150U,   150U } },
    { BIPOLAR_STD_COAGMODE_FORCED,      { 100U,     150U,   150U,   150U }, { 100U,     150U,   150U,   150U } },
    { BIPOLAR_STD_COAGMODE_STOP,        { 100U,     120U,   120U,   120U }, { 100U,     120U,   120U,   120U } },
    { BIPOLAR_STD_COAGMODE_START,       {   0U,     120U,   120U,   120U }, {   0U,     120U,   120U,   120U } },
    { BIPOLAR_SEAL_COAGMODE_LIGATION,   {   0U,     0U,     300U,   350U }, {   0U,     0U,     300U,   310U } },
    { BIPOLAR_SEAL_COAGMODE_SEALSURE,   {   0U,     0U,     300U,   350U }, {   0U,     0U,     300U,   310U } },
    { BIPOLAR_SEAL_COAGMODE_TISSUELOCK, {   0U,     0U,     300U,   350U }, {   0U,     0U,     300U,   310U } },
    { 0U,                               {   0U,     0U,     0U,     0U   }, { 0U,       0U,     0U,     0U   } }
};

static const Core_ModeLimit_t * const gBusLimits[BUS_COUNT] = {
    [BUS_MONO1_CUT]     = gMonoCutLimits,
    [BUS_MONO1_COAG]    = gMonoCoagLimits,
    [BUS_MONO2_CUT]     = gMonoCutLimits,
    [BUS_MONO2_COAG]    = gMonoCoagLimits,
    [BUS_BIPOLAR1_CUT]  = gBipCutLimits,
    [BUS_BIPOLAR1_COAG] = gBipCoagLimits,
    [BUS_BIPOLAR2_CUT]  = gBipCutLimits,
    [BUS_BIPOLAR2_COAG] = gBipCoagLimits
};

static const Core_Model_t *gpModel = NULL;
static uint8_t gSeriesIdx = 0U;

uint16_t gSeri = 0xFFFFU;
uint16_t gRefNo = 0xFFFFU;

float POWER_POLYPECTOMY_CUT_MULTIPLIER  = 0.0f;
float POWER_PAPILLOTOMES_CUT_MULTIPLIER = 0.0f;
float POWER_POLYPECTOMY_COAG_MULTIPLIER = 0.0f;
float POWER_PAPILLOTOMES_COAG_MULTIPLIER = 0.0f;

uint8_t ENDO_CUT_KADEME_MAX         = 1U;
uint8_t ENDO_CUT_KADEME_MIN         = 1U;
uint8_t ENDO_COAG_KADEME_MAX        = 1U;
uint8_t ENDO_COAG_KADEME_MIN        = 1U;
uint8_t ENDO_CUT_TICKS_MAX          = 0U;
uint8_t ENDO_CUT_TICKS_MIN          = 0U;
uint8_t ENDO_COAG_TICKS_MAX         = 0U;
uint8_t ENDO_COAG_TICKS_MIN         = 0U;

/* ============================================================
 * Özel fonksiyon prototipleri
 * ============================================================*/
static void genx_seriUygula(uint16_t seri);
static const Core_Model_t *genx_modelBul(uint16_t refNo);
static const Core_ModeLimit_t *genx_modSatiriBul(const Core_Channel_t *pCh, uint32_t modeId);
uint32_t genx_modeMaxWatt(const Core_Channel_t *pCh, uint32_t modeId);
uint32_t genx_modePolLimit(const Core_Channel_t *pCh, uint32_t modeId);

/* ============================================================
 * Genel API
 * ============================================================*/

/**
 * @brief DAC çıkışını 0-255 aralığında sınırlayıp yazar
 * @param val Ham DAC değeri
 * @retval None
 */
void genx_dacUygula(float val) {
    
    float edge = 0.0f;
    uint8_t dac;

    // NaN ve negatif değerler için false'dur. Çıktı 0 olarak kalır
    if (val > 0.0f) {
        edge = (val > 255.0f) ? 255.0f : val;
    }

    dac = (uint8_t)edge;

    // küsüratlı kısımlar yukarı yuvarlanır
    if ((float)dac < edge) {
        dac++;
    }

    gDacVeri = dac;
    LOG_DBG("DAC=%u", (unsigned)gDacVeri);
    (void)HAL_DAC_SetValue(&hdac, DAC_CHANNEL_1, DAC_ALIGN_8B_R, gDacVeri);
}

/**
 * @brief Bir kanalı kanal kaydına ekler
 * @param pCh Core_Channel_t tipinde kanalın ortak başlığı
 * @param bus Bulunduğu bus
 * @retval Başarı durumunda GENX_OK, aksi halde GENX_ERROR
 */
Genx_Status_t genx_kanalUygula(Core_Channel_t *pCh, Core_Bus_e bus) {

    Genx_Status_t status = GENX_ERROR;

    if ((NULL != pCh) && (NULL != gpModel) && (bus < BUS_COUNT)) {
        pCh->mode_mask = gpModel->mode_mask[bus];
        pCh->max = gBusLimits[bus];
        pCh->seri_idx = gSeriesIdx;

        if ((0U != pCh->mode_mask) && (gChannelCount < CORE_MAX_CH)) {
            gpChannels[gChannelCount] = pCh;
            gChannelCount++;
            status = GENX_SUCCESS;
            LOG_OK("Hat %u kaydedildi, mod maskesi 0x%08lX", (unsigned)bus, (unsigned long)pCh->mode_mask);
        } else {
            LOG_INF("Hat %u bu modelde mevcut değildir (maske 0x%08lX)", (unsigned)bus, (unsigned long)pCh->mode_mask);
        }

    } else {
        LOG_ERR("\x1b[1;31mHat %u: model yüklenmedi veya argüman yanlıştır\x1b[0m", (unsigned)bus);
    }

    return status;
}


/**
 * @brief Güç çıkışı sahipliğini almaya çalışır. Aynı sahip tekrar çağırırsa başarılıdır.
 * @param pSahip Sahipliği isteyen kanalın ortak yapısı
 * @retval 0 sahiplik alındı, 1 başka bir kanal sahip
 */
Genx_Status_t genx_sahiplendir(const Core_Channel_t *pSahip) {

    Genx_Status_t status = GENX_ERROR;

    if ((NULL == gMutex) || (pSahip == gMutex)) {
        gMutex = pSahip;
        status = GENX_SUCCESS;
        LOG_INF("çıkış sahipliği başarıyla verilmiştir");
    }

    return status;
}

/**
 * @brief CD4051 kanalını seçer
 * @param ch 0-7 (bit2=PA12, bit1=PA11, bit0=PA8), 0 hepsini kapatır
 * @retval None
 */
void genx_muxSecimi(uint8_t ch) {

    if (ch <= 7U) {

        uint32_t allBits = (uint32_t)CD4051_A_Pin | (uint32_t)CD4051_B_Pin | (uint32_t)CD4051_C_Pin;
        uint32_t setBits = 0U;

        if (0U != (ch & 0x01U)) {

            setBits |= CD4051_A_Pin;
        }

        if (0U != (ch & 0x02U)) {

            setBits |= CD4051_B_Pin;
        }

        if (0U != (ch & 0x04U)) {

            setBits |= CD4051_C_Pin;
        }

        // Sıfırlanmaması gereken tüm pinler 0 olsun
        CD4051_A_GPIO_Port->BSRR = (allBits & ~setBits) << 16U;

        // Setlenmesi gereken pinleri 1'e ayarlansın
        CD4051_A_GPIO_Port->BSRR = setBits;
    }
}

/**
 * @brief Monopolar çıkış kanalını açar
 * @param relayPin Kanal rölesi
 * @param muxCh MUX_MONO_CUT yada MUX_MONO_COAG
 * @retval None
 */
void genx_monoAc(uint16_t relayPin, uint8_t muxCh) {

    (void)HAL_TIM_PWM_Start(&htim13, TIM_CHANNEL_1); // PIN_A6 // 380KHz
    HAL_GPIO_WritePin(BIPOLAR_ON_R_GPIO_Port, BIPOLAR_ON_R_Pin, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(MONO_KORUMA_GPIO_Port, MONO_KORUMA_Pin, GPIO_PIN_SET);
    
    if (MONO1_RELAY_Pin == relayPin) {
        HAL_GPIO_WritePin(MONO1_RELAY_GPIO_Port, relayPin | PWR_ON_R_Pin, GPIO_PIN_SET);
    }

    else if (MONO2_RELAY_Pin == relayPin) {
        HAL_GPIO_WritePin(MONO2_RELAY_GPIO_Port, relayPin | PWR_ON_R_Pin, GPIO_PIN_SET);
    }

    genx_muxSecimi(muxCh);

    HAL_GPIO_WritePin(FAN_R_GPIO_Port, FAN_R_Pin, GPIO_PIN_SET);
}

/**
 * @brief Bipolar çıkış kanalını açar
 * @param mode `BIPOLAR_MODE_CUT` veya `BIPOLAR_MODE_COAG`
 * @retval None
 */
void genx_bipolarAc(Bipolar_Mode_e mode) {

    (void)HAL_TIM_PWM_Start(&htim4, TIM_CHANNEL_1);
    HAL_GPIO_WritePin(BIPOLAR_CUT_R_GPIO_Port, BIPOLAR_CUT_R_Pin, (BIPOLAR_MODE_CUT == mode) ? GPIO_PIN_SET : GPIO_PIN_RESET);
    HAL_GPIO_WritePin(BIPOLAR_ON_R_GPIO_Port, BIPOLAR_ON_R_Pin | PWR_ON_R_Pin, GPIO_PIN_SET);
    HAL_GPIO_WritePin(_74LS_R1_GPIO_Port, _74LS_R1_Pin, GPIO_PIN_SET);
    HAL_GPIO_WritePin(_74LS_R2_GPIO_Port, _74LS_R2_Pin, GPIO_PIN_SET);
    genx_muxSecimi((BIPOLAR_MODE_CUT == mode) ? MUX_BIPOLAR_CUT : MUX_BIPOLAR_COAG);
    HAL_GPIO_WritePin(FAN_R_GPIO_Port, FAN_R_Pin, GPIO_PIN_SET);
}

/**
 * @brief Bipolar çıkış kanalını kapatır
 * @retval None
 */
void genx_bipolarKapat(void) {

    HAL_GPIO_WritePin(BIPOLAR_CUT_R_GPIO_Port, BIPOLAR_CUT_R_Pin, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(BIPOLAR_ON_R_GPIO_Port, BIPOLAR_ON_R_Pin | PWR_ON_R_Pin, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(_74LS_R1_GPIO_Port, _74LS_R1_Pin, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(_74LS_R2_GPIO_Port, _74LS_R2_Pin, GPIO_PIN_RESET);
    genx_muxSecimi(0U);
    HAL_GPIO_WritePin(FAN_R_GPIO_Port, FAN_R_Pin, GPIO_PIN_RESET);
    (void)HAL_TIM_PWM_Stop(&htim4, TIM_CHANNEL_1);
}

/**
 * @brief Güç çıkışı sahipliğini bırakır
 * @param pSahip Sahipliği bırakan kanalın ortak yapısı
 * @retval None
 */
void genx_serbestBirak(const Core_Channel_t *pSahip) {

    if (pSahip == gMutex) {
        gMutex = NULL;
        LOG_INF("çıkış sahipliğine son verilmiştir");
    }
}

/**
 * @brief Koşul 20 ms boyunca kesintisiz sağlanırsa başarılı döner
 * @param kosul Sayılacak koşul
 * @param pBasla Koşulun başladığı tick'i tutan değişkene işaretçi (0 = başlamadı)
 * @retval GENX_SUCCESS süre doldu, GENX_ERROR henüz dolmadı
 */
Genx_Status_t genx_sayacBittiMi(bool kosul, uint32_t  *pBasla) {

    Genx_Status_t status = GENX_ERROR;

    if (true == kosul) {

        uint32_t simdi = HAL_GetTick();
        
        if (0U == *pBasla) {
            
            *pBasla = simdi;
        }
        
        if ((simdi - *pBasla) >= 20U) {
            
            *pBasla = 0U;
            status = GENX_SUCCESS;
        }
        
    } else {
        
        *pBasla = 0U;
    }

    return status;
}

/**
 * @brief Sorgulanan kanal dışında Start bayrağı açık başka kanal var mı?
 * @param pSelf Sorgulayan kanalın ortak başlığı, hiçbir kanal sorgulamıyorsa NULL
 * @retval true başka kanal aktif, false hiçbiri aktif değil
 */
bool genx_baskaAktifVarMi(const Core_Channel_t *pSelf) {

    bool aktif = false;

    for (uint8_t i = 0U; i < gChannelCount; i++) {
        
        if ((pSelf != gpChannels[i]) && (0U != gpChannels[i]->start)) {
            aktif = true;
        }
    }

    if ((NULL != gMutex) && (pSelf != gMutex)) {
        aktif = true;
    }

    return aktif;
}

/**
 * @brief Kayıtlı tüm kanalların Start bayrağını kapatır
 * @retval None
 */
void genx_hepsiniDurdur(void) {

    for (uint8_t i = 0U; i < gChannelCount; i++) {
        LOG_INF("bütün hatların çıkışı durduruldu");
        gpChannels[i]->start = 0U;
    }
}

/**
 * @brief Yüksek güç kaynağı gerilimini, çıkış sahipliği alındıktan en az 80 ms sonra okur
 * @retval None
 * @note Yeni değer varsa bu çağrı için gPwrYeni = true olur
 */
void genx_pwrDegeriniOku(void) {

    static uint32_t sonTik = 0U;
    static bool zatenAktif = false;
    bool simdiAktif = (NULL != gMutex);

    gPwrYeni = false;

    if ((true == simdiAktif) && (false == zatenAktif)) {
        sonTik = HAL_GetTick();
    }

    zatenAktif = simdiAktif;

    if ((true == simdiAktif) && ((HAL_GetTick() - sonTik) >= 80U)) {     // 80 ms deneme yanılma ile bulundu
        sonTik = HAL_GetTick();
        gHighVolt = gAdc1DmaBuff[ADC_CH_PWR];
        gPwrYeni = true;
        // DBG
        // (void)genx_sendNum(gNumBuff, sizeof(gNumBuff), "n9.val=", (int16_t)gDacVeri);
        // (void)genx_sendNum(gNumBuff, sizeof(gNumBuff), "n10.val=", (int16_t)gMono1Cut.runtime.pol);
        // (void)genx_sendNum(gNumBuff, sizeof(gNumBuff), "n8.val=", (int16_t)gMono1Cut.runtime.user_watt);
    }
}

/**
 *  @brief NEXTION metin komutunu kuyruğa alır, kuyruk doluysa GENX_KUYRUK_BEKLE_MS boyunca 
 *         sürücüyü çalıştırıp tekrar dener
 * @param pCmd Gönderilecek olan metin komutu
 * @retval NEXTION_STATUS_OK, kuyruk dolu kalırsa NEXTION_STATUS_QUEUE_FULL, aksi halde kuyruk hata kodu
 */
Genx_Status_t genx_sendCmd(const char *pCmd) {

    Genx_Status_t status;
    uint32_t startTick = HAL_GetTick();

    do {
        status = (Genx_Status_t)nextion_sendCmd(pCmd);

        if ((Genx_Status_t)NEXTION_STATUS_QUEUE_FULL == status) {
            nextion_process();
        }

    } while (((Genx_Status_t)NEXTION_STATUS_QUEUE_FULL == status) && ((HAL_GetTick() - startTick) < GENX_KUYRUK_BEKLE_MS));

    LOG_WRN_IF((Genx_Status_t)NEXTION_STATUS_OK != status, "\x1b[1;33msendCmd başarısız (%d), atılan: '%s'\x1b[0m", (int)status, (NULL != pCmd) ? pCmd : "(NULL)");
 
    return status;
}

/**
 * @brief NEXTION sayı içeren komutu kuyruğa alır, kuyruk doluysa GENX_KUYRUK_BEKLE_MS boyunca 
 *         sürücüyü çalıştırıp tekrar dener
 * @param pBuf Metin önek ve sayıyı içerecek buffer
 * @param bufSize Bufferın tam boyutu
 * @param pPrefix Önek satır metni
 * @param num Komuttaki sayı
 * @retval NEXTION_STATUS_OK, kuyruk dolu kalırsa NEXTION_STATUS_QUEUE_FULL, aksi halde kuyruk hata kodu
 */
Genx_Status_t genx_sendNum(char *pBuf, uint32_t bufSize, const char *pPrefix, int16_t num) {

    Genx_Status_t status;
    uint32_t startTick = HAL_GetTick();

    do {
        status = (Genx_Status_t)nextion_sendNum(pBuf, bufSize, pPrefix, num);
        
        if ((Genx_Status_t)NEXTION_STATUS_QUEUE_FULL == status) {
            LOG_WRN_IF((Genx_Status_t)NEXTION_STATUS_OK != status, "\x1b[1;33msendNum başarısız (%d), atılan: '%s'\x1b[0m", 
                                                    (int)status, (NULL != pPrefix) ? pPrefix : "(null)");

            nextion_process();
        }

    } while (((Genx_Status_t)NEXTION_STATUS_QUEUE_FULL == status) && ((HAL_GetTick() - startTick) < GENX_KUYRUK_BEKLE_MS));
 
     return status;
}


/**
 * @brief NEXTION değişken değerini en fazla NEXTION_MAX_DENEME kez sorgular
 * @param pDst Değerin yazılacağı değişkenin göstergeci
 * @param pCmd `get` ile başlayan sorgu komutu
 * @param size Değişkenin boyutu
 * @retval NEXTION_STATUS_OK, zaman aşımında NEXTION_STATUS_TIMEOUT, aksi halde kuyruk hata kodu
 */
Genx_Status_t genx_getVarRetry(void *pDst, const char *pCmd, uint16_t size) {

    Genx_Status_t status = (Genx_Status_t)NEXTION_STATUS_TIMEOUT;
    uint8_t attempt = 0U;

    do {
        status = (Genx_Status_t)nextion_getVarBlocking(pDst, pCmd, size);
        attempt++;
    } while (((Genx_Status_t)NEXTION_STATUS_TIMEOUT == status) && (attempt < NEXTION_MAX_DENEME));

    LOG_ERR_IF((Genx_Status_t)NEXTION_STATUS_OK != status, "\x1b[1;31mget '%s' başarısız: %u denemeden sonra status %d\x1b[0m",
                                        (NULL != pCmd) ? pCmd : "(null)", (unsigned)attempt, (int)status);

    LOG_WRN_IF(((Genx_Status_t)NEXTION_STATUS_OK == status) && (attempt > 1U), "\x1b[1;33mget '%s' %u denemeden sonra geldi\x1b[0m",
                                                    (NULL != pCmd) ? pCmd : "(null)", (unsigned)attempt);

    return status;
}

/**
 * @brief NEXTION sayfaya geçiş komutu, başarılıysa gAcikSayfa güncellenir
 * @param page `UI_Page_e` tipindeki sayfa IDsi
 * @retval NEXTION_STATUS_OK, zaman aşımında NEXTION_STATUS_TIMEOUT, aksi halde kuyruk hata kodu
 */
Genx_Status_t genx_setPage(uint16_t page) {

    Genx_Status_t status = genx_sendNum(gNumBuff, sizeof(gNumBuff), "page ", (int16_t)page);

    if ((Genx_Status_t)NEXTION_STATUS_OK == status) {
        gAcikSayfa = (UI_Page_e)page;
        LOG_DBG("sayfa -> %u", (unsigned)page);
    } else {
        LOG_WRN("\x1b[1;33m%u.sayfaya geçiş başarısız (%d)\x1b[0m", (unsigned)page, (int)status);
    }

    return status;
}

/**
 * @brief Belirtilen süre boyunca bekler, bu sırada Nextion durum makinesini çalıştırır
 * @param ms Bekleme süresi (ms)
 * @retval None
 */
void genx_delay(uint32_t ms) {

    uint32_t startTick = HAL_GetTick();

    while ((HAL_GetTick() - startTick) < ms) {
        nextion_process();
    }
}

/**
 * @brief İmajın başlığından seriyi ve referans numarasını okur ve model profilini seçer
 * @retval başarılı olursa true, aksi takdirde false (hiçbir kanal kaydedilmez)
 */
bool genx_initConfig(void) {

    const volatile Image_Hdr_t *pHdr = (const volatile Image_Hdr_t *)APP_ADDR;
    bool isOk = false;

    if ((IMAGE_MAGIC_APP == pHdr->image_magic) && (0xFFFFU != pHdr->series) && (0xFFFFU != pHdr->submodel)) {

        uint16_t series = pHdr->series;

        gpModel = genx_modelBul(pHdr->submodel);

        if ((NULL != gpModel) && (series >= 100U) && (series <= 400U) && (0U == (series % 100U))) {
            gSeriesIdx = (uint8_t)((series / 100U) - 1U);
            genx_seriUygula(series);
            gSeri = series;
            gRefNo = pHdr->submodel;
            isOk = true;
        } else {
            gpModel = NULL;
            LOG_ERR("\x1b[1;30minitConfig: bilinmeyen model (seri GENX%u, Ref No %u)\x1b[0m", (unsigned)series, (unsigned)pHdr->submodel);
        }
        
    } else {

        LOG_ERR("\x1b[1;30minitConfig: imaj başlığı ilklendirilmemiş (magic 0x%08lX, seri 0x%04X, model 0x%04X)\x1b[0m", 
                        (unsigned long)pHdr->image_magic, (unsigned)pHdr->series, (unsigned)pHdr->submodel);
    }

    return isOk;
}

/**
 * @brief Endocut gerektiren herhangi bir mod açık mı
 * @retval POLYPECTOMY veya PAPILLOTOMES mevcutsa true
 */
bool genx_endoEtkinMi(void) {

    return (genx_modEtkinMi(&gMono1Cut.runtime.op, MONOPOLAR_CUTMODE_POLYPECTOMY) 
            || genx_modEtkinMi(&gMono1Cut.runtime.op, MONOPOLAR_CUTMODE_PAPILLOTOMES));
}

/**
 * @brief Seriye bağlı ayarları uygular
 * @param seri GENX400/GENX300/GENX200/GENX100
 * @retval None
 */
static void genx_seriUygula(uint16_t seri) {

    uint8_t genx = 0U;

    switch(seri) {

        case 400: {
            genx = GENX400;
            break;
        }

        case 300: {
            genx = GENX300;
            break;
        }

        case 200: {
            genx = GENX200;
            break;
        }

        case 100: {
            genx = GENX100;
            break;
        }

        default: {
            return;
        }
    }

    switch (genx) {

        case GENX400: {
            
            POWER_POLYPECTOMY_CUT_MULTIPLIER = 50.0f;
            POWER_PAPILLOTOMES_CUT_MULTIPLIER = 22.0f;
            POWER_POLYPECTOMY_COAG_MULTIPLIER = 20.0f;
            POWER_PAPILLOTOMES_COAG_MULTIPLIER = 10.0f;
            ENDO_CUT_KADEME_MAX = (350 / POWER_POLYPECTOMY_CUT_MULTIPLIER);
            ENDO_CUT_KADEME_MIN = 1U;
            ENDO_COAG_KADEME_MAX = (154 / POWER_POLYPECTOMY_COAG_MULTIPLIER);
            ENDO_COAG_KADEME_MIN = 1U;
            ENDO_CUT_TICKS_MAX = 5U;
            ENDO_CUT_TICKS_MIN = 3U;
            ENDO_COAG_TICKS_MAX = 150U;
            ENDO_COAG_TICKS_MIN = 10U;

            break;
        }

        case GENX300: {

            POWER_POLYPECTOMY_CUT_MULTIPLIER = 50.0f;
            POWER_PAPILLOTOMES_CUT_MULTIPLIER = 22.0f;
            POWER_POLYPECTOMY_COAG_MULTIPLIER = 20.0f;
            POWER_PAPILLOTOMES_COAG_MULTIPLIER = 10.0f;
            ENDO_CUT_KADEME_MAX = (350 / POWER_POLYPECTOMY_CUT_MULTIPLIER);
            ENDO_CUT_KADEME_MIN = 1U;
            ENDO_COAG_KADEME_MAX = (154 / POWER_POLYPECTOMY_COAG_MULTIPLIER);
            ENDO_COAG_KADEME_MIN = 1U;
            ENDO_CUT_TICKS_MAX = 5U;
            ENDO_CUT_TICKS_MIN = 3U;
            ENDO_COAG_TICKS_MAX = 150U;
            ENDO_COAG_TICKS_MIN = 10U;

            break;
        }

        case GENX200: {
            
            POWER_POLYPECTOMY_CUT_MULTIPLIER = 30.0f;
            POWER_PAPILLOTOMES_CUT_MULTIPLIER = 22.0f;
            POWER_POLYPECTOMY_COAG_MULTIPLIER = 20.0f;
            POWER_PAPILLOTOMES_COAG_MULTIPLIER = 10.0f;
            ENDO_CUT_KADEME_MAX = (350 / POWER_POLYPECTOMY_CUT_MULTIPLIER);
            ENDO_CUT_KADEME_MIN = 1U;
            ENDO_COAG_KADEME_MAX = (154 / POWER_POLYPECTOMY_COAG_MULTIPLIER);
            ENDO_COAG_KADEME_MIN = 1U;
            ENDO_CUT_TICKS_MAX = 5U;
            ENDO_CUT_TICKS_MIN = 3U;
            ENDO_COAG_TICKS_MAX = 150U;
            ENDO_COAG_TICKS_MIN = 10U;

            break;
        }

        default: {
            break;
        }
    }
}

/**
 * @brief Bir referans numarasına karşılık gelen Core_Model_t satırını bulur
 * @param refNo Referans numarası
 * @retval Satıra işaret eden işaretçi. Model bilinmiyorsa NULL değerini alır
 */
static const Core_Model_t *genx_modelBul(uint16_t refNo) {

    const Core_Model_t *pModel = NULL;

    for (uint32_t i = 0U; (i < (sizeof(gModelTable) / sizeof(gModelTable[0]))) && (NULL == pModel); i++) {
        
        if (refNo == gModelTable[i].ref_no) {
            pModel = &gModelTable[i];
        }
    }

    return pModel;
}

/**
 * @brief Kanal üzerinde etkinleştirilmiş bir modun limit satırını bulur
 * @param pCh Ortak kanal tanımlayıcısı
 * @param modeId Nextion'da kayıtlı Mod ID'si
 * @retval Satıra işaret eden bir işaretçi. Mod model tarafından devre dışı bırakılmışsa NULL değerini döndürür
 */
static const Core_ModeLimit_t *genx_modSatiriBul(const Core_Channel_t *pCh, uint32_t modeId) {

    const Core_ModeLimit_t *pRow = NULL;

    if ((NULL != pCh) && (NULL != pCh->max) && (modeId < 32U) && (0U != (pCh->mode_mask & CORE_BIT(modeId)))) {
        
        for (uint32_t i = 0U; (0U != pCh->max[i].mode_id) && (NULL == pRow); i++) {
            
            if ((modeId == pCh->max[i].mode_id) && (0U != pCh->max[i].watt[pCh->seri_idx])) {
                pRow = &pCh->max[i];
            }
        }
    }

    return pRow;
}

/**
 * @brief Bir modun kanalda etkin olup olmadığını belirtir
 * @param pCh Ortak kanal tanımlayıcısı
 * @param modeId Nextion'da kayıtlı Mod ID'si
 * @retval Model tarafından etkinleştirilmişse ve bu seride mevcutsa true değerini döndürür
 */
bool genx_modEtkinMi(const Core_Channel_t *pCh, uint32_t modeId) {

    return (NULL != genx_modSatiriBul(pCh, modeId));
}

/**
 * @brief Bir modun kullanıcı arayüzündeki maksimum watt değerini döndürür
 * @param pCh Ortak kanal tanımlayıcısı
 * @param modeId Nextion'da kayıtlı Mod ID'si
 * @retval Maksimum watt değerini döndürür. Mod mevcut değilse 0 değerini döndürür.
 */
uint32_t genx_modeMaxWatt(const Core_Channel_t *pCh, uint32_t modeId) {

    const Core_ModeLimit_t *pRow = genx_modSatiriBul(pCh, modeId);

    return (NULL != pRow) ? (uint32_t)pRow->watt[pCh->seri_idx] : 0U;
}

/**
  * @brief Bir modun işlenmiş watt limitini döndürür
  * @param pCh Ortak kanal tanımlayıcısı
  * @param modeId Nextion'da kayıtlı Mod ID'si
  * @retval İşlenmiş watt limitini döndürür. Mod mevcut değilse 0 değerini verir.
  */
uint32_t genx_modePolLimit(const Core_Channel_t *pCh, uint32_t modeId) {

    const Core_ModeLimit_t *pRow = genx_modSatiriBul(pCh, modeId);

    return (NULL != pRow) ? (uint32_t)pRow->pol_limit[pCh->seri_idx] : 0U;
}
