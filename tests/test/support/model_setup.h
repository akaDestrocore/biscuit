#ifndef MODEL_SETUP_H
#define MODEL_SETUP_H

#include <stdint.h>

/* =========================================================================
 * REF_203 mod maskeleri
 * ========================================================================= */
#define REF203_MONO1_CUT   (CORE_BIT(MONOPOLAR_CUTMODE_CUT) | CORE_BIT(MONOPOLAR_CUTMODE_BLEND1) \
                                | CORE_BIT(MONOPOLAR_CUTMODE_BLEND2) | CORE_BIT(MONOPOLAR_CUTMODE_BLEND3) \
                                | CORE_BIT(MONOPOLAR_CUTMODE_POLYPECTOMY) | CORE_BIT(MONOPOLAR_CUTMODE_PAPILLOTOMES) \
                                | CORE_BIT(MONOPOLAR_CUTMODE_RESECTION1) | CORE_BIT(MONOPOLAR_CUTMODE_RESECTION2))
#define REF203_MONO2_CUT   (CORE_BIT(MONOPOLAR_CUTMODE_CUT) | CORE_BIT(MONOPOLAR_CUTMODE_BLEND1) \
                                | CORE_BIT(MONOPOLAR_CUTMODE_BLEND2) | CORE_BIT(MONOPOLAR_CUTMODE_BLEND3))
#define REF203_MONO_COAG   (CORE_BIT(MONOPOLAR_COAGMODE_CONTACT) | CORE_BIT(MONOPOLAR_COAGMODE_SPRAY1) \
                                | CORE_BIT(MONOPOLAR_COAGMODE_SPRAY2) | CORE_BIT(MONOPOLAR_COAGMODE_SPRAY3) \
                                | CORE_BIT(MONOPOLAR_COAGMODE_FULGURATION))
#define REF203_BIP_CUT     (CORE_BIT(BIPOLAR_CUTMODE_CUTTING) | CORE_BIT(BIPOLAR_CUTMODE_SCISSORS) \
                                | CORE_BIT(BIPOLAR_CUTMODE_BIVAPO) | CORE_BIT(BIPOLAR_CUTMODE_BIREZO))
#define REF203_BIP1_COAG   (CORE_BIT(BIPOLAR_STD_COAGMODE_STANDARD) | CORE_BIT(BIPOLAR_STD_COAGMODE_FORCED) \
                                | CORE_BIT(BIPOLAR_STD_COAGMODE_STOP) | CORE_BIT(BIPOLAR_STD_COAGMODE_START))
#define REF203_BIP2_COAG   (CORE_BIT(BIPOLAR_SEAL_COAGMODE_LIGATION) | CORE_BIT(BIPOLAR_SEAL_COAGMODE_SEALSURE) \
                                | CORE_BIT(BIPOLAR_SEAL_COAGMODE_TISSUELOCK))

/* =========================================================================
 * Prototipler
 * ========================================================================= */
void modelSetup_writeHeader(uint16_t series, uint16_t submodel);
void modelSetup_eraseHeader(void);

#endif /* MODEL_SETUP_H */