/**
 * ╔═══════════════════════════════════════════════════════════════════════╗
 * ║                              GENX-400HF-L                             ║
 * ╚═══════════════════════════════════════════════════════════════════════╝
 *
 * @file    channels_cfg.h
 * @brief   Kanal başına mod açma/kapama anahtarları.
 *          Bir modu açmak/kapatmak için ilgili satırdaki 1/0 değerini değiştirmek yeterlidir
 *
 * @author  destrocore
 * @date    2026
 */

#ifndef CHANNELS_CFG_H
#define CHANNELS_CFG_H

#ifdef __cplusplus
extern "C" {
#endif

/* =========================================================================
 * Model ayarları
 * ========================================================================= */

#if defined (GENX_400HF_L)
// -- MONO1 CUT ------------------------------------------------
#define MONO1_CUT_EN_CUT            1U
#define MONO1_CUT_EN_BLEND1         1U
#define MONO1_CUT_EN_BLEND2         1U
#define MONO1_CUT_EN_BLEND3         1U
#define MONO1_CUT_EN_POLYPECTOMY    1U
#define MONO1_CUT_EN_PAPILLOTOMES   1U
#define MONO1_CUT_EN_RESECTION1     1U
#define MONO1_CUT_EN_RESECTION2     1U

// -- MONO1 COAG -----------------------------------------------
#define MONO1_COAG_EN_CONTACT       1U
#define MONO1_COAG_EN_SPRAY1        1U
#define MONO1_COAG_EN_SPRAY2        1U
#define MONO1_COAG_EN_SPRAY3        1U
#define MONO1_COAG_EN_FULGURATION   1U

// -- MONO2 CUT ------------------------------------------------
#define MONO2_CUT_EN_CUT            1U
#define MONO2_CUT_EN_BLEND1         1U
#define MONO2_CUT_EN_BLEND2         1U
#define MONO2_CUT_EN_BLEND3         1U
#define MONO2_CUT_EN_POLYPECTOMY    0U
#define MONO2_CUT_EN_PAPILLOTOMES   0U
#define MONO2_CUT_EN_RESECTION1     1U
#define MONO2_CUT_EN_RESECTION2     1U

// -- MONO2 COAG -----------------------------------------------
#define MONO2_COAG_EN_CONTACT       1U
#define MONO2_COAG_EN_SPRAY1        1U
#define MONO2_COAG_EN_SPRAY2        1U
#define MONO2_COAG_EN_SPRAY3        1U
#define MONO2_COAG_EN_FULGURATION   1U

// -- BIPOLAR1 CUT ---------------------------------------------
#define BIPOLAR1_CUT_EN_CUTTING     1U
#define BIPOLAR1_CUT_EN_SCISSORS    1U
#define BIPOLAR1_CUT_EN_BIVAPO      1U
#define BIPOLAR1_CUT_EN_BIREZO      1U

// -- BIPOLAR1 COAG --------------------------------------------
#define BIPOLAR1_COAG_EN_STANDARD   1U
#define BIPOLAR1_COAG_EN_FORCED     1U
#define BIPOLAR1_COAG_EN_STOP       1U
#define BIPOLAR1_COAG_EN_START      1U
#define BIPOLAR1_COAG_EN_LIGATION   0U
#define BIPOLAR1_COAG_EN_SEALSURE   0U
#define BIPOLAR1_COAG_EN_TISSUELOCK 0U

// -- BIPOLAR2 CUT ---------------------------------------------
#define BIPOLAR2_CUT_EN_CUTTING     1U
#define BIPOLAR2_CUT_EN_SCISSORS    1U
#define BIPOLAR2_CUT_EN_BIVAPO      1U
#define BIPOLAR2_CUT_EN_BIREZO      1U

// -- BIPOLAR2 COAG --------------------------------------------
#define BIPOLAR2_COAG_EN_STANDARD   0U
#define BIPOLAR2_COAG_EN_FORCED     0U
#define BIPOLAR2_COAG_EN_STOP       0U
#define BIPOLAR2_COAG_EN_START      0U
#define BIPOLAR2_COAG_EN_LIGATION   1U
#define BIPOLAR2_COAG_EN_SEALSURE   1U
#define BIPOLAR2_COAG_EN_TISSUELOCK 1U

#elif defined (GENX_400HF)
// -- MONO1 CUT ------------------------------------------------
#define MONO1_CUT_EN_CUT            1U
#define MONO1_CUT_EN_BLEND1         1U
#define MONO1_CUT_EN_BLEND2         1U
#define MONO1_CUT_EN_BLEND3         1U
#define MONO1_CUT_EN_POLYPECTOMY    1U
#define MONO1_CUT_EN_PAPILLOTOMES   1U
#define MONO1_CUT_EN_RESECTION1     1U
#define MONO1_CUT_EN_RESECTION2     1U

// -- MONO1 COAG -----------------------------------------------
#define MONO1_COAG_EN_CONTACT       1U
#define MONO1_COAG_EN_SPRAY1        1U
#define MONO1_COAG_EN_SPRAY2        1U
#define MONO1_COAG_EN_SPRAY3        1U
#define MONO1_COAG_EN_FULGURATION   1U

// -- MONO2 CUT ------------------------------------------------
#define MONO2_CUT_EN_CUT            1U
#define MONO2_CUT_EN_BLEND1         1U
#define MONO2_CUT_EN_BLEND2         1U
#define MONO2_CUT_EN_BLEND3         1U
#define MONO2_CUT_EN_POLYPECTOMY    0U
#define MONO2_CUT_EN_PAPILLOTOMES   0U
#define MONO2_CUT_EN_RESECTION1     1U
#define MONO2_CUT_EN_RESECTION2     1U

// -- MONO2 COAG -----------------------------------------------
#define MONO2_COAG_EN_CONTACT       1U
#define MONO2_COAG_EN_SPRAY1        1U
#define MONO2_COAG_EN_SPRAY2        1U
#define MONO2_COAG_EN_SPRAY3        1U
#define MONO2_COAG_EN_FULGURATION   1U

// -- BIPOLAR1 CUT ---------------------------------------------
#define BIPOLAR1_CUT_EN_CUTTING     1U
#define BIPOLAR1_CUT_EN_SCISSORS    1U
#define BIPOLAR1_CUT_EN_BIVAPO      1U
#define BIPOLAR1_CUT_EN_BIREZO      1U

// -- BIPOLAR1 COAG --------------------------------------------
#define BIPOLAR1_COAG_EN_STANDARD   1U
#define BIPOLAR1_COAG_EN_FORCED     1U
#define BIPOLAR1_COAG_EN_STOP       1U
#define BIPOLAR1_COAG_EN_START      1U
#define BIPOLAR1_COAG_EN_LIGATION   0U
#define BIPOLAR1_COAG_EN_SEALSURE   0U
#define BIPOLAR1_COAG_EN_TISSUELOCK 0U

// -- BIPOLAR2 CUT ---------------------------------------------
#define BIPOLAR2_CUT_EN_CUTTING     0U
#define BIPOLAR2_CUT_EN_SCISSORS    0U
#define BIPOLAR2_CUT_EN_BIVAPO      0U
#define BIPOLAR2_CUT_EN_BIREZO      0U

// -- BIPOLAR2 COAG --------------------------------------------
#define BIPOLAR2_COAG_EN_STANDARD   0U
#define BIPOLAR2_COAG_EN_FORCED     0U
#define BIPOLAR2_COAG_EN_STOP       0U
#define BIPOLAR2_COAG_EN_START      0U
#define BIPOLAR2_COAG_EN_LIGATION   0U
#define BIPOLAR2_COAG_EN_SEALSURE   0U
#define BIPOLAR2_COAG_EN_TISSUELOCK 0U

#endif


/* =========================================================================
 * Güç ayarları
 * ========================================================================= */

#if defined (POWER_400W)
#define POWER_MAX_LIMIT                     385.0f
#define POWER_MONO_CUT_CUT_MAX              385.0f
#define POWER_MONO_CUT_BLEND1_MAX           240.0f
#define POWER_MONO_CUT_BLEND2_MAX           200.0f
#define POWER_MONO_CUT_BLEND3_MAX           150.0f
#define POWER_MONO_CUT_POLYPECTOMY_MAX      350.0f
#define POWER_MONO_CUT_PAPILLOTOMES_MAX     150.0f
#define POWER_MONO_COAG_POLYPECTOMY_MAX     100.0f
#define POWER_MONO_COAG_PAPILLOTOMES_MAX    50.0f
#define POWER_MONO_CUT_RESECTION1_MAX       350.0f
#define POWER_MONO_CUT_RESECTION2_MAX       350.0f
#define POWER_MONO_COAG_CONTACT_MAX         120.0f
#define POWER_MONO_COAG_SPRAY_MAX           100.0f
#define POWER_MONO_COAG_FULGURATION_MAX     100.0f

#define POWER_POLYPECTOMY_CUT_MULTIPLIER    50.0f
#define POWER_PAPILLOTOMES_CUT_MULTIPLIER   22.0f
#define POWER_POLYPECTOMY_COAG_MULTIPLIER   20.0f
#define POWER_PAPILLOTOMES_COAG_MULTIPLIER  10.0f

#define ENDO_CUT_KADEME_MAX                 (POWER_MONO_CUT_POLYPECTOMY_MAX / POWER_POLYPECTOMY_CUT_MULTIPLIER)
#define ENDO_CUT_KADEME_MIN                 1U
#define ENDO_COAG_KADEME_MAX                (POWER_MONO_COAG_POLYPECTOMY_MAX / POWER_POLYPECTOMY_COAG_MULTIPLIER)
#define ENDO_COAG_KADEME_MIN                1U
#define ENDO_CUT_TICKS_MAX                  5U
#define ENDO_CUT_TICKS_MIN                  3U
#define ENDO_COAG_TICKS_MAX                 150U
#define ENDO_COAG_TICKS_MIN                 10U

#elif defined (POWER_300W)
#define POWER_MAX_LIMIT                     300.0f
#define POWER_MONO_CUT_CUT_MAX              300.0f
#define POWER_MONO_CUT_BLEND1_MAX           240.0f
#define POWER_MONO_CUT_BLEND2_MAX           200.0f
#define POWER_MONO_CUT_BLEND3_MAX           150.0f
#define POWER_MONO_CUT_POLYPECTOMY_MAX      350.0f
#define POWER_MONO_CUT_PAPILLOTOMES_MAX     150.0f
#define POWER_MONO_CUT_RESECTION1_MAX       300.0f
#define POWER_MONO_CUT_RESECTION2_MAX       300.0f
#define POWER_MONO_COAG_CONTACT_MAX         120.0f
#define POWER_MONO_COAG_SPRAY_MAX           100.0f
#define POWER_MONO_COAG_FULGURATION_MAX     100.0f

#define POWER_POLYPECTOMY_CUT_MULTIPLIER    50.0f
#define POWER_PAPILLOTOMES_CUT_MULTIPLIER   22.0f
#define POWER_POLYPECTOMY_COAG_MULTIPLIER   20.0f
#define POWER_PAPILLOTOMES_COAG_MULTIPLIER  10.0f

#endif

#ifdef __cplusplus
}
#endif

#endif /* CHANNELS_CFG_H */