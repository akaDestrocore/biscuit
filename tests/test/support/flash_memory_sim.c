#include "flash_memory_sim.h"
#include "flash.h"
#include "host_mmap.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FLASH_SIM_ERASED_BYTE   (0xFFU)
#define FLASH_SIM_REGION_SIZE   ((size_t)((uint32_t)FLASH_END - (uint32_t)FLASH_BASE + 1U))

static uint8_t *gpFlashSimBase = NULL;
static uint8_t gFlashSimReady = 0U;

/**
 * @brief FLASH_BASE..FLASH_END host virtual address range is reserved.
 * @retval None
 */
void flashMemSim_init(void) {

    if (0U != gFlashSimReady) {
        return;
    }

    gpFlashSimBase = (uint8_t *)hostMmap_reserveFixed(
        (void *)(uintptr_t)FLASH_BASE,
        FLASH_SIM_REGION_SIZE);

    if (NULL == gpFlashSimBase) {
        (void)fprintf(stderr, "flashMemSim_init: failed to map flash simulation memory\n");
        abort();
    }

    if ((uintptr_t)gpFlashSimBase != (uintptr_t)FLASH_BASE) {
        (void)fprintf(stderr, "flashMemSim_init: mapped at unexpected address\n");
        abort();
    }

    gFlashSimReady = 1U;
    flashMemSim_eraseAll();
}

/**
 * @brief Releases the mapping created by flashMemSim_init().
 * @retval None
 */
void flashMemSim_deinit(void) {

    if (0U == gFlashSimReady) {
        return;
    }

    hostMmap_release(gpFlashSimBase, FLASH_SIM_REGION_SIZE);

    gpFlashSimBase = NULL;
    gFlashSimReady = 0U;
}

/**
 * @brief Fills the complete simulated flash with erased bytes.
 * @param None
 * @retval None
 */
void flashMemSim_eraseAll(void) {

    flashMemSim_eraseRange(
        (uint32_t)FLASH_BASE,
        (uint32_t)FLASH_SIM_REGION_SIZE);
}

/**
 * @brief Erases a flash range.
 * @param addr Absolute address inside FLASH_BASE..FLASH_END.
 * @param len Length in bytes.
 * @retval None
 */
void flashMemSim_eraseRange(uint32_t addr, uint32_t len) {

    if (0U == gFlashSimReady) {
        return;
    }

    if ((addr < (uint32_t)FLASH_BASE) ||
        ((uint64_t)addr + (uint64_t)len >
         (uint64_t)FLASH_BASE + (uint64_t)FLASH_SIM_REGION_SIZE)) {
        return;
    }

    (void)memset(
        &gpFlashSimBase[addr - (uint32_t)FLASH_BASE],
        (int)FLASH_SIM_ERASED_BYTE,
        (size_t)len);
}

/**
 * @brief Returns whether the flash simulator has been initialized.
 * @param None
 * @retval Non-zero if initialized, zero otherwise.
 */
uint8_t isFlashMemSimReady(void) {

    return gFlashSimReady;
}