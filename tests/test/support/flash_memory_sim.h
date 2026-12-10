/**
 * @file    flash_memory_sim.h
 * @brief   Host-RAM backed simulation of the STM32F4 embedded flash array,
 *          used only by Ceedling/host-side unit tests.
 */
#ifndef FLASH_MEMORY_SIM_H
#define FLASH_MEMORY_SIM_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

/**
 * @brief Reserves the FLASH_BASE..FLASH_END host virtual address range
 * @retval None
 * @note Idempotent - safe to call from every test's setUp(). Aborts the
 *       process if the fixed mapping cannot be established.
 */
void flashMemSim_init(void);

/**
 * @brief Releases the mapping reserved by `flashMemSim_init()`
 * @retval None
 */
void flashMemSim_deinit(void);

/**
 * @brief Fills the whole simulated flash region with the erased-state byte
 * @retval None
 */
void flashMemSim_eraseAll(void);

/**
 * @brief Fills len bytes starting at addr with the erased-state byte (0xFF)
 * @param addr Absolute address, must fall within FLASH_BASE..FLASH_END
 * @param len Number of bytes to erase
 * @retval None
 */
void flashMemSim_eraseRange(uint32_t addr, uint32_t len);

/**
 * @brief Returns whether `flashMemSim_init()` has successfully mapped memory
 * @retval Non-zero if mapped, zero otherwise
 */
uint8_t isFlashMemSimReady(void);

#ifdef __cplusplus
}
#endif

#endif /* FLASH_MEMORY_SIM_H */