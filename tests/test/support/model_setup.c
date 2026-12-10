#include "model_setup.h"
#include "flash_memory_sim.h"
#include "image.h"

#include <string.h>

/**
 * @brief Verilen seri ve alt model bilgileriyle bir imaj başlığını,
 *      simülasyon yapılan flash belleğin APP_ADDR adresine yazar
 * @param series 100, 200, 300, 400
 * @param submodel Ref No
 * @retval None
 */
void modelSetup_writeHeader(uint16_t series, uint16_t submodel) {

    Image_Hdr_t hdr;

    flashMemSim_init();
    flashMemSim_eraseRange((uint32_t)APP_ADDR, (uint32_t)sizeof(Image_Hdr_t));

    // Silinmiş flash 0xFF'tir, başlığın diğer alanları da öyle kalır
    (void)memset(&hdr, 0xFFU, sizeof(hdr));
    hdr.image_magic = IMAGE_MAGIC_APP;
    hdr.series = series;
    hdr.submodel = submodel;

    (void)memcpy((void *)(uintptr_t)APP_ADDR, &hdr, sizeof(hdr));
}

/**
 * @brief Simüle edilmiş flash bellekteki imaj başlığını siler (0xFF değerine döndürür)
 * @retval None
 */
void modelSetup_eraseHeader(void) {

    flashMemSim_init();
    flashMemSim_eraseRange((uint32_t)APP_ADDR, (uint32_t)sizeof(Image_Hdr_t));
}