/**
 * @file   test_main.c
 * @brief  Core/Src/main.c için host tarafında çalışan birim testleri.
 *
 * @details main.c doğrudan include edilir (beyaz kutu). Yalnızca kullanıcı kodu test edilir.
 *
 *          CubeMX'in ürettiği kod (SOUP) test edilmez:
 *            - HAL_Init(): mock_stm32f4xx_hal.h, HAL_GPIO_xxx(): mock_stm32f4xx_hal_gpio.h
 *            - Diğer HAL çağrıları main.c include edilmeden önce makro ile test stub'larına yönlendirilir.
 */

#include "unity.h"

#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include <setjmp.h>


#include "memory_setup.h"
#include "mock_stm32f4xx_hal.h"
#include "mock_stm32f4xx_hal_gpio.h"
#include "mock_core.h"
#include "mock_genx.h"
#include "mock_nextion.h"
#include "mock_monopolar.h"
#include "mock_bipolar.h"

/* =========================================================================
 * Özel tipler ve sabitler
 * ========================================================================= */

#define TEST_PWM_BIT(channel) (1UL << (channel)) 

/* =========================================================================
 * Özel değişkenler
 * ========================================================================= */

static jmp_buf gJmpBuf;
static uint32_t gFakePclk1Freq = 0U;
static float gDacVal = (-42.0f);
static volatile bool gIrqDisabled = false;

// ADC DMA'nın en son başlatıldığı buffer ve uzunluk
static const uint32_t *gpAdcDmaBuf = NULL;
static uint32_t gAdcDmaLen = 0U;

static Nextion_Config_t gExpectedCfg;

static char gMsg[48];

/* =========================================================================
 * Yardımcı fonksiyonlar
 * ========================================================================= */

/**
 * @brief Error_Handler() içindeki __disable_irq() çağrısının yerine geçer ve sonsuz döngüden çıkar
 * @retval None
 */
static void cbDisableIrq(void) {

    gIrqDisabled = true;
    longjmp(gJmpBuf, 1);
}

#define __disable_irq() cbDisableIrq()

/* =========================================================================
 * HAL stub'ları
 * ========================================================================= */

/**
 * @brief HAL_RCC_GetPCLK1Freq() stub'ı
 * @retval gFakePclk1Freq değeri
 */
static uint32_t stubHalRccGetPclk1Freq(void) {

    return gFakePclk1Freq;
}

static uint32_t gHalFailOn = 0U;
static uint32_t gHalCheckedCalls = 0U;

/**
  * @brief HAL stub'larının ortak sonucu
  * @retval gHalFailOn iken HAL_ERROR, aksi halde HAL_OK
  */
static HAL_StatusTypeDef stubHalResult(void) {

    HAL_StatusTypeDef status = HAL_OK;

    gHalCheckedCalls++;

    if (gHalFailOn == gHalCheckedCalls) {

        status = HAL_ERROR;
    }

    return status;
}


/**
 * @brief HAL_RCC_OscConfig() stub'ı
 * @param pCfg Yapılandırma (kullanılmıyor)
 * @retval HAL_OK
 */
static HAL_StatusTypeDef stubHalRccOscConfig(const void *pCfg) {

    (void)pCfg;
    return stubHalResult();
}

/**
 * @brief HAL_RCC_ClockConfig() stub'ı
 * @param pCfg Yapılandırma (kullanılmıyor)
 * @param latency Flash gecikmesi (kullanılmıyor)
 * @retval HAL_OK
 */
static HAL_StatusTypeDef stubHalRccClockConfig(const void *pCfg, uint32_t latency) {

    (void)pCfg;
    (void)latency;
    return stubHalResult();
}

/**
 * @brief HAL_ADC_Init() stub'ı
 * @param pHadc ADC handle'ı (kullanılmıyor)
 * @retval HAL_OK
 */
static HAL_StatusTypeDef stubHalAdcInit(const void *pHadc) {

    (void)pHadc;
    return stubHalResult();
}

/**
 * @brief HAL_ADC_ConfigChannel() stub'ı
 * @param pHadc ADC handle'ı (kullanılmıyor)
 * @param pCfg Kanal yapılandırması (kullanılmıyor)
 * @retval HAL_OK
 */
static HAL_StatusTypeDef stubHalAdcConfigChannel(const void *pHadc, const void *pCfg) {

    (void)pHadc;
    (void)pCfg;
    return stubHalResult();
}

/**
 * @brief HAL_ADC_Start_DMA() stub'ı
 * @param pHadc ADC handle'ı (kullanılmıyor)
 * @param pData DMA hedef buffer'ı
 * @param length Dönüşüm sayısı
 * @retval HAL_OK
 */
static HAL_StatusTypeDef stubHalAdcStartDma(const void *pHadc, const uint32_t *pData, uint32_t length) {

    (void)pHadc;

    gpAdcDmaBuf = pData;
    gAdcDmaLen = length;

    return HAL_OK;
}

/**
 * @brief HAL_DAC_Init() stub'ı
 * @param pHdac DAC handle'ı (kullanılmıyor)
 * @retval HAL_OK
 */
static HAL_StatusTypeDef stubHalDacInit(const void *pHdac) {

    (void)pHdac;
    return stubHalResult();
}

/**
 * @brief HAL_DAC_ConfigChannel() stub'ı
 * @param pHdac DAC handle'ı (kullanılmıyor)
 * @param pCfg Kanal yapılandırması (kullanılmıyor)
 * @param channel DAC kanalı (kullanılmıyor)
 * @retval HAL_OK
 */
static HAL_StatusTypeDef stubHalDacConfigChannel(const void *pHdac, const void *pCfg, uint32_t channel) {

    (void)pHdac;
    (void)pCfg;
    (void)channel;
    return stubHalResult();
}

/**
 * @brief HAL_DAC_Start() stub'ı
 * @param pHdac DAC handle'ı (kullanılmıyor)
 * @param channel DAC kanalı (kullanılmıyor)
 * @retval HAL_OK
 */
static HAL_StatusTypeDef stubHalDacStart(const void *pHdac, uint32_t channel) {

    (void)pHdac;
    (void)channel;

    DAC->CR |= DAC_CR_EN1;

    return HAL_OK;
}

/**
 * @brief HAL_TIM_PWM_Init() stub'ı
 * @param pHtim Zamanlayıcı handle'ı (kullanılmıyor)
 * @retval HAL_OK
 */
static HAL_StatusTypeDef stubHalTimPwmInit(const void *pHtim) {

    (void)pHtim;
    return stubHalResult();
}

/**
 * @brief HAL_TIM_PWM_ConfigChannel() stub'ı
 * @param pHtim Zamanlayıcı handle'ı (kullanılmıyor)
 * @param pCfg Kanal yapılandırması (kullanılmıyor)
 * @param channel Kanal (kullanılmıyor)
 * @retval HAL_OK
 */
static HAL_StatusTypeDef stubHalTimPwmConfigChannel(const void *pHtim, const void *pCfg, uint32_t channel) {

    (void)pHtim;
    (void)pCfg;
    (void)channel;
    return stubHalResult();
}

/**
 * @brief HAL_TIMEx_MasterConfigSynchronization() stub'ı
 * @param pHtim Zamanlayıcı handle'ı (kullanılmıyor)
 * @param pCfg Master yapılandırması (kullanılmıyor)
 * @retval HAL_OK
 */
static HAL_StatusTypeDef stubHalTimExMasterConfig(const void *pHtim, const void *pCfg) {

    (void)pHtim;
    (void)pCfg;
    return stubHalResult();
}

/**
 * @brief HAL_TIM_Base_Init() stub'ı
 * @param pHtim Zamanlayıcı handle'ı (kullanılmıyor)
 * @retval HAL_OK
 */
static HAL_StatusTypeDef stubHalTimBaseInit(const void *pHtim) {

    (void)pHtim;
    return stubHalResult();
}

/**
 * @brief HAL_TIM_ConfigClockSource() stub'ı
 * @param pHtim Zamanlayıcı handle'ı (kullanılmıyor)
 * @param pCfg Saat kaynağı yapılandırması (kullanılmıyor)
 * @retval HAL_OK
 */
static HAL_StatusTypeDef stubHalTimConfigClockSource(const void *pHtim, const void *pCfg) {

    (void)pHtim;
    (void)pCfg;
    return stubHalResult();
}

/**
 * @brief HAL_TIM_PWM_Start() stub'ı
 * @param pHtim Zamanlayıcı handle'ı
 * @param channel Kanal
 * @retval HAL_OK
 */
static HAL_StatusTypeDef stubHalTimPwmStart(const TIM_HandleTypeDef *pHtim, uint32_t channel) {

    pHtim->Instance->CCER |= (uint32_t)TEST_PWM_BIT(channel);

    return HAL_OK;
}

/**
 * @brief HAL_TIM_PWM_Stop() stub'ı
 * @param pHtim Zamanlayıcı handle'ı
 * @param channel Kanal
 * @retval HAL_OK
 */
static HAL_StatusTypeDef stubHalTimPwmStop(const TIM_HandleTypeDef *pHtim, uint32_t channel) {

    pHtim->Instance->CCER &= ~((uint32_t)TEST_PWM_BIT(channel));

    return HAL_OK;
}

/**
 * @brief HAL_TIM_Base_Stop_IT() stub'ı
 * @param pHtim Zamanlayıcı handle'ı
 * @retval HAL_OK
 */
static HAL_StatusTypeDef stubHalTimBaseStopIt(const TIM_HandleTypeDef *pHtim) {

    pHtim->Instance->CR1 &= ~((uint32_t)TIM_CR1_CEN);

    return HAL_OK;
}

/**
 * @brief HAL_NVIC_SetPriority() stub'ı
 * @param irqn Kesme numarası (kullanılmıyor)
 * @param preempt Öncelik (kullanılmıyor)
 * @param sub Alt öncelik (kullanılmıyor)
 * @retval None
 */
static void stubHalNvicSetPriority(int32_t irqn, uint32_t preempt, uint32_t sub) {

    (void)irqn;
    (void)preempt;
    (void)sub;
}

/**
 * @brief HAL_NVIC_EnableIRQ() stub'ı
 * @param irqn Kesme numarası (kullanılmıyor)
 * @retval None
 */
static void stubHalNvicEnableIrq(int32_t irqn) {

    (void)irqn;
}

/**
 * @brief HAL_TIM_MspPostInit() stub'ı
 * @param pHtim Zamanlayıcı handle'ı (kullanılmıyor)
 * @retval None
 */
void HAL_TIM_MspPostInit(TIM_HandleTypeDef *pHtim) {

    (void)pHtim;
}

// Unity runner'ın main() fonksiyonu ile çakışmaması için
#define main appMain

// SOUP çağrıları test stub'larına yönlendirilir
#define HAL_RCC_GetPCLK1Freq                    stubHalRccGetPclk1Freq
#define HAL_RCC_OscConfig                       stubHalRccOscConfig
#define HAL_RCC_ClockConfig                     stubHalRccClockConfig
#define HAL_ADC_Init                            stubHalAdcInit
#define HAL_ADC_ConfigChannel                   stubHalAdcConfigChannel
#define HAL_ADC_Start_DMA                       stubHalAdcStartDma
#define HAL_DAC_Init                            stubHalDacInit
#define HAL_DAC_ConfigChannel                   stubHalDacConfigChannel
#define HAL_DAC_Start                           stubHalDacStart
#define HAL_TIM_PWM_Init                        stubHalTimPwmInit
#define HAL_TIM_PWM_ConfigChannel               stubHalTimPwmConfigChannel
#define HAL_TIMEx_MasterConfigSynchronization   stubHalTimExMasterConfig
#define HAL_TIM_Base_Init                       stubHalTimBaseInit
#define HAL_TIM_ConfigClockSource               stubHalTimConfigClockSource
#define HAL_TIM_PWM_Start                       stubHalTimPwmStart
#define HAL_TIM_PWM_Stop                        stubHalTimPwmStop
#define HAL_TIM_Base_Stop_IT                    stubHalTimBaseStopIt
#define HAL_NVIC_SetPriority                    stubHalNvicSetPriority
#define HAL_NVIC_EnableIRQ                      stubHalNvicEnableIrq

#include "main.c"

#undef main

/* =========================================================================
 * main.c'nin beklediği değişkenler
 * ========================================================================= */
volatile uint16_t gAdc1DmaBuff[ADC_CH_COUNT];
volatile uint16_t gBeepTick;
volatile bool gBeepAktif;
volatile uint8_t gEndoCutSay;
Monopolar_Handle_t * volatile gEndoMutex;
volatile float gEndoCutWattPol;
volatile float gEndoCoagWattPol;
volatile uint32_t gEndoCutTicks;
volatile uint16_t gEndoCoagTimer;

/* =========================================================================
 * HAL callback'leri
 * ========================================================================= */

/**
 * @brief HAL_GPIO_WritePin() için CMock callback'i
 * @param pPort GPIO portu
 * @param pin Pin maskesi
 * @param state Yazılan seviye
 * @param numCalls CMock çağrı sayacı (kullanılmıyor)
 * @retval None
 */
static void cbHalGpioWritePin(GPIO_TypeDef *pPort, uint16_t pin, GPIO_PinState state, int numCalls) {

    (void)numCalls;

    if (GPIO_PIN_SET == state) {

        pPort->ODR |= (uint32_t)pin;

    } else {

        pPort->ODR &= ~((uint32_t)pin);
    }
}

/**
 * @brief genx_dacUygula() için CMock callback'i
 * @param val DAC'a yazılan değer
 * @param numCalls CMock çağrı sayacı (kullanılmıyor)
 * @retval None
 */
static void cbGenxDacUygula(float val, int numCalls) {

    (void)numCalls;

    gDacVal = val;
}

/**
 * @brief Açılıştaki genx_dacUygula() için CMock callback'i
 * @param val DAC'a yazılan değer
 * @param numCalls CMock çağrı sayacı (kullanılmıyor)
 * @retval None
 */
static void cbGenxDacUygulaBoot(float val, int numCalls) {

    TEST_ASSERT_BITS_HIGH_MESSAGE(DAC_CR_EN1, DAC->CR, "DAC baslatilmadan deger uygulandi");

    cbGenxDacUygula(val, numCalls);
}

/**
 * @brief bipolar_yonet() için CMock callback'i
 * @param numCalls CMock çağrı sayacı (kullanılmıyor)
 * @retval None
 */
static void cbBipolarYonetExit(int numCalls) {

    (void)numCalls;

    longjmp(gJmpBuf, 1);
}

/* =========================================================================
 * Yardımcı fonksiyonlar
 * ========================================================================= */

#if (0 != MONO1_CUT_EN_POLYPECTOMY) || (0 != MONO1_CUT_EN_PAPILLOTOMES)
static Monopolar_Handle_t gTestEndoHandle;
#endif

/**
 * @brief Beklenen Nextion yapılandırmasını hazırlar
 * @param pclk1Freq Beklenen APB1 saat frekansı
 * @retval None
 */
static void buildExpectedNextionCfg(uint32_t pclk1Freq) {

    (void)memset(&gExpectedCfg, 0x00, sizeof(gExpectedCfg));

    gExpectedCfg.pUsart = USART3;
    gExpectedCfg.pGpio_port = GPIOB;
    gExpectedCfg.rx_pin_num = 11U;
    gExpectedCfg.tx_pin_num = 10U;
    gExpectedCfg.gpio_af = GPIO_AF7_USART3;
    gExpectedCfg.gpio_ahb1_bits = RCC_AHB1ENR_GPIOBEN;
    gExpectedCfg.apbx_bit = RCC_APB1ENR_USART3EN;
    gExpectedCfg.is_apb2 = 0U;
    gExpectedCfg.apb_freq_hz = pclk1Freq;
    gExpectedCfg.baud_rate = 115200U;
    gExpectedCfg.irqn = USART3_IRQn;
    gExpectedCfg.nvic_priority = 8U;
    gExpectedCfg.ack_timeout_ms = NEXTION_TIMEOUT_MS;
}

/**
 * @brief main() için beklenen tüm çağrıları sırayla hazırlar
 * @retval None
 * @note Döngüdeki son çağrı (bipolar_yonet) longjmp() ile main()'den çıkar
 */
static void expectMainCalls(void) {

    // Sıra önemli: açılış
    HAL_Init_ExpectAndReturn(HAL_OK);
    nextion_init_ExpectAndReturn(&gExpectedCfg, NEXTION_STATUS_OK);
    selftest_Expect();
    monopolar_init_Expect();
    bipolar_init_Expect();

#if (0U != BIPOLAR2_COAG_EN_LIGATION) || (0U != BIPOLAR2_COAG_EN_SEALSURE) || (0U != BIPOLAR2_COAG_EN_TISSUELOCK)
    genx_sendCmd_ExpectAndReturn("S0_acilma.sealOn.val=1", GENX_SUCCESS);
#endif

    // Sıra önemli: ana döngü
    alarm_yonet_Expect();
    nextion_process_Expect();
    plate_yonet_Expect();
    error_yonet_Expect();
    touch_yonet_Expect();
    input_yonet_Expect();
    genx_pwrDegeriniOku_Expect();
    monopolar_yonet_Expect();
    bipolar_yonet_StubWithCallback(cbBipolarYonetExit);
}

/**
 * @brief main() fonksiyonunu ana döngünün ilk turunun sonuna kadar çalıştırır
 * @retval None
 */
static void runMain(void) {

    volatile bool isReturned = false;

    buildExpectedNextionCfg(21000000U);
    genx_dacUygula_StubWithCallback(cbGenxDacUygulaBoot);
    expectMainCalls();

    if (0 == setjmp(gJmpBuf)) {

        (void)appMain();
        isReturned = true;
    }

    TEST_ASSERT_FALSE_MESSAGE(isReturned, "main() donmemeli");
}

#if (0 != MONO1_CUT_EN_POLYPECTOMY) || (0 != MONO1_CUT_EN_PAPILLOTOMES)
/**
 * @brief Endocut kesmesini, belirtilen sayaç değeriyle çalışmaya hazır duruma getirir
 * @param startSay gEndoCutSay başlangıç değeri
 * @retval None
 */
static void prepareEndoCycle(uint8_t startSay) {

    (void)memset(&gTestEndoHandle, 0x00, sizeof(gTestEndoHandle));
    gTestEndoHandle.runtime.op.start = 1U;

    gEndoMutex = &gTestEndoHandle;
    gEndoCutWattPol = 50.0f;
    gEndoCoagWattPol = 20.0f;
    gEndoCutTicks = 3U;
    gEndoCoagTimer = 10U;
    gEndoCutSay = startSay;

    genx_dacUygula_StubWithCallback(cbGenxDacUygula);
}
#endif /* (0 != MONO1_CUT_EN_POLYPECTOMY) || (0 != MONO1_CUT_EN_PAPILLOTOMES) */

/* =========================================================================
 * setUp / tearDown
 * ========================================================================= */

void setUp(void) {

    virtual_mem_set_all();

    HAL_GPIO_WritePin_StubWithCallback(cbHalGpioWritePin);
    HAL_GPIO_Init_Ignore();

    // main.c'nin handle'ları
    htim2.Instance = TIM2;
    htim4.Instance = TIM4;
    htim5.Instance = TIM5;
    htim9.Instance = TIM9;
    htim13.Instance = TIM13;
    htim14.Instance = TIM14;

    // main.c durumu
    gHalFailOn = 0U;
    gHalCheckedCalls = 0U;
    gBeepTick = 0U;
    gBeepAktif = false;
    gEndoCutSay = 0U;
    gEndoMutex = NULL;
    gEndoCutWattPol = 0.0f;
    gEndoCoagWattPol = 0.0f;
    gEndoCutTicks = 0U;
    gEndoCoagTimer = 0U;

    for (uint32_t i = 0U; i < ADC_CH_COUNT; i++) {
        gAdc1DmaBuff[i] = 0U;
    }

    // Sahte ortam durumu
    gFakePclk1Freq = 21000000U;
    gDacVal = -42.0f;
    gIrqDisabled = false;
    gpAdcDmaBuf = NULL;
    gAdcDmaLen = 0U;
    (void)memset(&gExpectedCfg, 0x00, sizeof(gExpectedCfg));
}

void tearDown(void) {

}

/* =========================================================================
 * main() başlatma testleri
 * ========================================================================= */

/**
 * @brief Açılış sırası ve ana döngü sırası tasarımla birebir aynı olmalı
 */
void test_main_sequence_bootThenLoopOrderMatchesDesign(void) {

    runMain();
}

/**
 * @brief Beş PWM çıkışı da durdurulmalı
 */
void test_main_boot_stopsAllPwmOutputs(void) {
// -- Test için hazırlık adımları ------------------------------
    TIM13->CCER |= TEST_PWM_BIT(TIM_CHANNEL_1);
    TIM2->CCER |= TEST_PWM_BIT(TIM_CHANNEL_1);
    TIM4->CCER |= TEST_PWM_BIT(TIM_CHANNEL_1);
    TIM9->CCER |= TEST_PWM_BIT(TIM_CHANNEL_2);
    TIM14->CCER |= TEST_PWM_BIT(TIM_CHANNEL_1);
// -------------------------------------------------------------

    runMain();

    TEST_ASSERT_BITS_LOW(TEST_PWM_BIT(TIM_CHANNEL_1), TIM13->CCER);
    TEST_ASSERT_BITS_LOW(TEST_PWM_BIT(TIM_CHANNEL_1), TIM2->CCER);
    TEST_ASSERT_BITS_LOW(TEST_PWM_BIT(TIM_CHANNEL_1), TIM4->CCER);
    TEST_ASSERT_BITS_LOW(TEST_PWM_BIT(TIM_CHANNEL_2), TIM9->CCER);
    TEST_ASSERT_BITS_LOW(TEST_PWM_BIT(TIM_CHANNEL_1), TIM14->CCER);
}

/**
 * @brief PWM karşılaştırma değerleri açılışta ayarlanmalı
 * @retval None
 */
void test_main_boot_setsPwmCompareValues(void) {

    runMain();

    TEST_ASSERT_EQUAL_UINT32(5U, TIM13->CCR1); // 400 kHz
    TEST_ASSERT_EQUAL_UINT32(127U, TIM2->CCR1); // 33 kHz
    TEST_ASSERT_EQUAL_UINT32(4U, TIM4->CCR1); // 500 Hz
    TEST_ASSERT_EQUAL_UINT32(300U, TIM9->CCR2); // 600 Hz
    TEST_ASSERT_EQUAL_UINT32(50U, TIM14->CCR1); // 40 kHz RF
}

/**
 * @brief Endocut zamanlayıcı kesmesi açılışta durdurulmalı
 */
void test_main_boot_stopsEndocutTimerInterrupt(void) {
// -- Test için hazırlık adımları ------------------------------
    TIM5->CR1 |= (uint32_t)TIM_CR1_CEN;
// -------------------------------------------------------------

    runMain();

    TEST_ASSERT_BITS_LOW(TIM_CR1_CEN, TIM5->CR1);
}

/**
 * @brief Açılışta beyaz LED'ler yanmalı, aktif LED'ler sönük kalmalı ve ses röleleri kapalı olmalı
 */
void test_main_boot_setsInitialLedAndVolumeOutputs(void) {

    runMain();

    TEST_ASSERT_BITS_HIGH(BIPOLAR_LED_BEYAZ_Pin, BIPOLAR_LED_BEYAZ_GPIO_Port->ODR);
    TEST_ASSERT_BITS_HIGH(MONO1_LED_BEYAZ_Pin, MONO1_LED_BEYAZ_GPIO_Port->ODR);
    TEST_ASSERT_BITS_HIGH(MONO2_LED_BEYAZ_Pin, MONO2_LED_BEYAZ_GPIO_Port->ODR);

    TEST_ASSERT_BITS_LOW(BIPOLAR_LED_SARI_Pin, BIPOLAR_LED_SARI_GPIO_Port->ODR);
    TEST_ASSERT_BITS_LOW(BIPOLAR_LED_MAVI_Pin, BIPOLAR_LED_MAVI_GPIO_Port->ODR);
    TEST_ASSERT_BITS_LOW(MONO1_LED_SARI_Pin, MONO1_LED_SARI_GPIO_Port->ODR);
    TEST_ASSERT_BITS_LOW(MONO1_LED_MAVI_Pin, MONO1_LED_MAVI_GPIO_Port->ODR);
    TEST_ASSERT_BITS_LOW(MONO2_LED_SARI_Pin, MONO2_LED_SARI_GPIO_Port->ODR);
    TEST_ASSERT_BITS_LOW(MONO2_LED_MAVI_Pin, MONO2_LED_MAVI_GPIO_Port->ODR);

    // SET = ses kapalı
    TEST_ASSERT_BITS_HIGH(VOLUME_1_Pin, VOLUME_1_GPIO_Port->ODR);
    TEST_ASSERT_BITS_HIGH(VOLUME_2_Pin, VOLUME_2_GPIO_Port->ODR);
    TEST_ASSERT_BITS_HIGH(VOLUME_3_Pin, VOLUME_3_GPIO_Port->ODR);
    TEST_ASSERT_BITS_HIGH(VOLUME_4_Pin, VOLUME_4_GPIO_Port->ODR);
}

/**
 * @brief Açılışta güç ve çıkış röleleri enerjilenmemiş olmalı
 */
void test_main_boot_keepsPowerRelaysOff(void) {
// -- Test için hazırlık adımları ------------------------------
    // Hepsi GPIOD üzerindedir
    const uint32_t relayMsk = (uint32_t)MONO1_RELAY_Pin | (uint32_t)MONO2_RELAY_Pin 
                                | (uint32_t)PWR_ON_R_Pin | (uint32_t)BIPOLAR_ON_R_Pin 
                                | (uint32_t)HAND_RELAY_Pin | (uint32_t)RF_PWR_RELAY_Pin;
// -------------------------------------------------------------

    runMain();

    TEST_ASSERT_BITS_LOW(relayMsk, GPIOD->ODR);
    TEST_ASSERT_BITS_LOW(SPRAY_RELAY_Pin, SPRAY_RELAY_GPIO_Port->ODR);
    TEST_ASSERT_BITS_LOW(PLATE_RELAY_Pin, PLATE_RELAY_GPIO_Port->ODR);
}

/**
 * @brief DAC başlatılmalı ve güvenli ilk değer uygulanmalı
 */
void test_main_boot_dacStartedAndInitialValueApplied(void) {

    runMain();

    TEST_ASSERT_BITS_HIGH(DAC_CR_EN1, DAC->CR);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 10.0f, gDacVal);
}

/**
 * @brief ADC DMA başlatılmalı
 */
void test_main_boot_adcDmaStartedWithConfiguredLength(void) {

    runMain();

    TEST_ASSERT_EQUAL_PTR((const void *)gAdc1DmaBuff, gpAdcDmaBuf);
    TEST_ASSERT_EQUAL_UINT32(ADC_CH_COUNT, gAdcDmaLen);
    TEST_ASSERT_EQUAL_UINT32(hadc1.Init.NbrOfConversion, gAdcDmaLen);
}

/**
 * @brief Seal modlarından biri açıksa ekrana sealOn komutu gönderilmeli, hiçbiri açık değilse gönderilmemeli.
 */
void test_main_boot_sealCommand_dependsOnSealModes(void) {

    runMain();
}

/* =========================================================================
 * NEXTION_Init() testleri
 * ========================================================================= */

/**
 * @brief Nextion sürücüsü USART3, PB10/PB11, 115200 baud ve APB1 saat frekansıyla yapılandırılmalı
 * @retval None
 */
void test_main_nextionInit_passesExpectedConfig(void) {
// -- Test için hazırlık adımları ------------------------------
    gFakePclk1Freq = 12345678U;
    buildExpectedNextionCfg(12345678U);
    nextion_init_ExpectAndReturn(&gExpectedCfg, NEXTION_STATUS_OK);
// -------------------------------------------------------------

    NEXTION_Init();
}

/* =========================================================================
 * Error_Handler() testleri
 * ========================================================================= */

/**
 * @brief Error_Handler() kesmeleri kapatmalı ve geri dönmemeli
 * @retval None
 */
void test_main_errorHandler_disablesInterruptsAndHalts(void) {
// -- Test için hazırlık adımları ------------------------------
    bool isReturned = false;
// -------------------------------------------------------------

    if (0 == setjmp(gJmpBuf)) {

        Error_Handler();
        isReturned = true;
    }

    TEST_ASSERT_FALSE(isReturned);
    TEST_ASSERT_TRUE(gIrqDisabled);
}

/* =========================================================================
 * HAL_TIM_PeriodElapsedCallback() testleri
 * ========================================================================= */

/**
 * @brief TIM5 dışındaki bir zamanlayıcı hiçbir çıkışı ve sayacı değiştirmemeli
 */
void test_main_timPeriodElapsed_otherTimer_doesNothing(void) {
// -- Test için hazırlık adımları ------------------------------
    gBeepAktif = true;
    gBeepTick = 10U;
    ALARM_PWM_S_GPIO_Port->ODR &= ~((uint32_t)ALARM_PWM_S_Pin);
    TIM2->CCER = 0U;
#if (0 != MONO1_CUT_EN_POLYPECTOMY) || (0 != MONO1_CUT_EN_PAPILLOTOMES)
    prepareEndoCycle(5U);
#endif
// -------------------------------------------------------------

    HAL_TIM_PeriodElapsedCallback(&htim2);
    HAL_TIM_PeriodElapsedCallback(&htim13);

    TEST_ASSERT_EQUAL_UINT16(10U, gBeepTick);
    TEST_ASSERT_BITS_LOW(ALARM_PWM_S_Pin, ALARM_PWM_S_GPIO_Port->ODR);
    TEST_ASSERT_EQUAL_HEX32(0U, TIM2->CCER);
    TEST_ASSERT_EQUAL_FLOAT(-42.0f, gDacVal);
#if (0 != MONO1_CUT_EN_POLYPECTOMY) || (0 != MONO1_CUT_EN_PAPILLOTOMES)
    TEST_ASSERT_EQUAL(5U, gEndoCutSay);
#endif
}

/**
 * @brief Bip aktif değilken TIM5 kesmesi sayacı ve çıkışı değiştirmemeli
 */
void test_main_timPeriodElapsed_beepInactive_doesNothing(void) {
// -- Test için hazırlık adımları ------------------------------
    gBeepAktif = false;
    gBeepTick = 10U;
    ALARM_PWM_S_GPIO_Port->ODR &= ~((uint32_t)ALARM_PWM_S_Pin);
// -------------------------------------------------------------

    HAL_TIM_PeriodElapsedCallback(&htim5);

    TEST_ASSERT_EQUAL_UINT16(10U, gBeepTick);
    TEST_ASSERT_BITS_LOW(ALARM_PWM_S_Pin, ALARM_PWM_S_GPIO_Port->ODR);
}


/**
 * @brief Bip sinyalinin HIGH/LOW sınırları ve sayaç taşması
 */
void test_main_timPeriodElapsed_beepPattern_boundaries(void) {
// -- Test için hazırlık adımları ------------------------------
    typedef struct {
        uint16_t tickBefore;
        uint16_t tickAfter;
        bool isPinHigh;
    } BeepCase_t;

    static const BeepCase_t cases[] = {
        {  0U,  1U, true  },
        { 23U, 24U, true  },
        { 24U, 25U, false },
        { 48U, 49U, false },
        { 49U,  0U, true  }
    };

    gBeepAktif = true;
// -------------------------------------------------------------

    for (uint32_t i = 0U; i < (sizeof(cases) / sizeof(cases[0])); i++) {

        uint32_t expectedBit = (true == cases[i].isPinHigh) ? (uint32_t)ALARM_PWM_S_Pin : 0U;

        gBeepTick = cases[i].tickBefore;

        if (true == cases[i].isPinHigh) {
            
            ALARM_PWM_S_GPIO_Port->ODR &= ~((uint32_t)ALARM_PWM_S_Pin);
        
        } else {
            
            ALARM_PWM_S_GPIO_Port->ODR |= (uint32_t)ALARM_PWM_S_Pin;
        }

        HAL_TIM_PeriodElapsedCallback(&htim5);

        (void)snprintf(gMsg, sizeof(gMsg), "beep boundary %u", (unsigned int)i);

        TEST_ASSERT_EQUAL_UINT16_MESSAGE(cases[i].tickAfter, gBeepTick, gMsg);

        TEST_ASSERT_EQUAL_UINT32_MESSAGE(expectedBit, ALARM_PWM_S_GPIO_Port->ODR & (uint32_t)ALARM_PWM_S_Pin, gMsg);
    }
}

/**
 * @brief Sahip kanal yokken endocut kesmesi hiçbir şey yapmamalı
 */
void test_main_timPeriodElapsed_endoMutexNull_doesNothing(void) {
#if (0 != MONO1_CUT_EN_POLYPECTOMY) || (0 != MONO1_CUT_EN_PAPILLOTOMES)
// -- Test için hazırlık adımları ------------------------------
    prepareEndoCycle(5U);
    gEndoMutex = NULL;
// -------------------------------------------------------------

    HAL_TIM_PeriodElapsedCallback(&htim5);

    TEST_ASSERT_EQUAL(5U, gEndoCutSay);
    TEST_ASSERT_EQUAL_FLOAT(-42.0f, gDacVal);
    TEST_ASSERT_EQUAL_HEX32(0U, TIM2->CCER);

#endif /* (0 != MONO1_CUT_EN_POLYPECTOMY) || (0 != MONO1_CUT_EN_PAPILLOTOMES) */
}

/**
 * @brief Kanalın start bayrağı düşükse endocut kesmesi hiçbir şey yapmamalı
 */
void test_main_timPeriodElapsed_endoStartCleared_doesNothing(void) {
#if (0 != MONO1_CUT_EN_POLYPECTOMY) || (0 != MONO1_CUT_EN_PAPILLOTOMES)
// -- Test için hazırlık adımları ------------------------------
    prepareEndoCycle(5U);
    gTestEndoHandle.runtime.op.start = 0U;
// -------------------------------------------------------------

    HAL_TIM_PeriodElapsedCallback(&htim5);

    TEST_ASSERT_EQUAL(5U, gEndoCutSay);
    TEST_ASSERT_EQUAL_FLOAT(-42.0f, gDacVal);
    TEST_ASSERT_EQUAL_HEX32(0U, TIM2->CCER);

#endif /* (0 != MONO1_CUT_EN_POLYPECTOMY) || (0 != MONO1_CUT_EN_PAPILLOTOMES) */
}

/**
  * @brief CUT fazında yalnızca CUT DAC değeri uygulanmalı, PWM başlatılmamalı
  */
void test_main_timPeriodElapsed_endoCutPhase_appliesCutDacOnly(void) {
#if (0 != MONO1_CUT_EN_POLYPECTOMY) || (0 != MONO1_CUT_EN_PAPILLOTOMES)
// -- Test için hazırlık adımları ------------------------------
    prepareEndoCycle(0U);
// -------------------------------------------------------------

    HAL_TIM_PeriodElapsedCallback(&htim5);

    TEST_ASSERT_EQUAL(1U, gEndoCutSay);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 75.1f, gDacVal);
    TEST_ASSERT_BITS_LOW(TEST_PWM_BIT(TIM_CHANNEL_1), TIM2->CCER);

#endif /* (0 != MONO1_CUT_EN_POLYPECTOMY) || (0 != MONO1_CUT_EN_PAPILLOTOMES) */
}

/**
 * @brief CUT süresinin son tick'inde hala CUT fazında olunmalı
 */
void test_main_timPeriodElapsed_endoLastCutTick_stillCutPhase(void) {
#if (0 != MONO1_CUT_EN_POLYPECTOMY) || (0 != MONO1_CUT_EN_PAPILLOTOMES)
// -- Test için hazırlık adımları ------------------------------
    prepareEndoCycle(3U - 1U);
// -------------------------------------------------------------

    HAL_TIM_PeriodElapsedCallback(&htim5);

    TEST_ASSERT_EQUAL(3U, gEndoCutSay);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 75.1f, gDacVal);
    TEST_ASSERT_BITS_LOW(TEST_PWM_BIT(TIM_CHANNEL_1), TIM2->CCER);

#endif /* (0 != MONO1_CUT_EN_POLYPECTOMY) || (0 != MONO1_CUT_EN_PAPILLOTOMES) */
}

/**
 * @brief CUT süresi aşılınca COAG fazı başlamalı
 */
void test_main_timPeriodElapsed_endoFirstCoagTick_startsPwmAndAppliesCoagDac(void) {
#if (0 != MONO1_CUT_EN_POLYPECTOMY) || (0 != MONO1_CUT_EN_PAPILLOTOMES)
// -- Test için hazırlık adımları ------------------------------
    prepareEndoCycle(3U);
// -------------------------------------------------------------

    HAL_TIM_PeriodElapsedCallback(&htim5);

    TEST_ASSERT_EQUAL(3U + 1U, gEndoCutSay);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 91.754f, gDacVal);
    TEST_ASSERT_EQUAL_UINT32(108U, TIM2->CCR1);
    TEST_ASSERT_BITS_HIGH(TEST_PWM_BIT(TIM_CHANNEL_1), TIM2->CCER);
#endif /* (0 != MONO1_CUT_EN_POLYPECTOMY) || (0 != MONO1_CUT_EN_PAPILLOTOMES) */
}

/**
 * @brief COAG süresi dolmadan PWM durdurulmamalı
 */
void test_main_timPeriodElapsed_endoOneTickBeforeEnd_doesNotStopPwm(void) {
#if (0 != MONO1_CUT_EN_POLYPECTOMY) || (0 != MONO1_CUT_EN_PAPILLOTOMES)
// -- Test için hazırlık adımları ------------------------------
    prepareEndoCycle(3U + 10U - 2U);
// -------------------------------------------------------------

    HAL_TIM_PeriodElapsedCallback(&htim5);

    TEST_ASSERT_EQUAL(3U + 10U - 1U, gEndoCutSay);
    TEST_ASSERT_BITS_HIGH(TEST_PWM_BIT(TIM_CHANNEL_1), TIM2->CCER);

#endif /* (0 != MONO1_CUT_EN_POLYPECTOMY) || (0 != MONO1_CUT_EN_PAPILLOTOMES) */
}

/**
 * @brief Döngü bitiminde (COAG süresi + CUT süresi) PWM durdurulmalı ve sayaç sıfırlanmalı
 */
void test_main_timPeriodElapsed_endoCycleEnd_stopsPwmAndResetsCounter(void) {
#if (0 != MONO1_CUT_EN_POLYPECTOMY) || (0 != MONO1_CUT_EN_PAPILLOTOMES)
// -- Test için hazırlık adımları ------------------------------
    prepareEndoCycle(3U + 10U - 1U);
// -------------------------------------------------------------

    HAL_TIM_PeriodElapsedCallback(&htim5);

    TEST_ASSERT_EQUAL(0U, gEndoCutSay);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 91.754f, gDacVal);
    TEST_ASSERT_BITS_LOW(TEST_PWM_BIT(TIM_CHANNEL_1), TIM2->CCER);

#endif /* (0 != MONO1_CUT_EN_POLYPECTOMY) || (0 != MONO1_CUT_EN_PAPILLOTOMES) */
}

/**
 * @brief Tam endocut döngüsü: CUT -> COAG -> durdurma -> yeniden CUT. Her tick sonrası DAC ve PWM durumu denetlenir
 * @retval None
 */
void test_main_timPeriodElapsed_endoFullCycle_followsCutCoagThenRestarts(void) {
#if (0 != MONO1_CUT_EN_POLYPECTOMY) || (0 != MONO1_CUT_EN_PAPILLOTOMES)
// -- Test için hazırlık adımları ------------------------------
    prepareEndoCycle(0U);
// -------------------------------------------------------------

    for (uint32_t tick = 1U; tick <= 3U + 10U; tick++) {

        bool isCutPhase = (tick <= 3U);
        bool isLastTick = (3U + 10U == tick);
        float expectedDac = (true == isCutPhase) ? 75.1f : 91.754f;

        HAL_TIM_PeriodElapsedCallback(&htim5);

        (void)snprintf(gMsg, sizeof(gMsg), "endocut tick %u", (unsigned int)tick);
        TEST_ASSERT_FLOAT_WITHIN_MESSAGE(0.01f, expectedDac, gDacVal, gMsg);

        // PWM yalnızca COAG fazında açık, döngünün son tick'inde yeniden kapanır
        if ((false == isCutPhase) && (false == isLastTick)) {

            TEST_ASSERT_BITS_HIGH_MESSAGE(TEST_PWM_BIT(TIM_CHANNEL_1), TIM2->CCER, gMsg);

        } else {

            TEST_ASSERT_BITS_LOW_MESSAGE(TEST_PWM_BIT(TIM_CHANNEL_1), TIM2->CCER, gMsg);
        }
    }

    TEST_ASSERT_EQUAL(0U, gEndoCutSay);

    // Döngü bittikten sonraki ilk tick yeniden CUT fazı olmalı
    HAL_TIM_PeriodElapsedCallback(&htim5);

    TEST_ASSERT_EQUAL(1U, gEndoCutSay);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 75.1f, gDacVal);
    TEST_ASSERT_BITS_LOW(TEST_PWM_BIT(TIM_CHANNEL_1), TIM2->CCER);

#endif /* (0 != MONO1_CUT_EN_POLYPECTOMY) || (0 != MONO1_CUT_EN_PAPILLOTOMES) */
}

/**
  * @brief Endocut modları kapalı yapılandırmada TIM5 kesmesi DAC'a dokunmamalı
  * @retval None
  */
void test_main_timPeriodElapsed_endoDisabled_doesNotTouchDac(void) {
#if (0 == MONO1_CUT_EN_POLYPECTOMY) && (0 == MONO1_CUT_EN_PAPILLOTOMES)
// -- Test için hazırlık adımları ------------------------------
    gEndoMutex = NULL;
// -------------------------------------------------------------

    HAL_TIM_PeriodElapsedCallback(&htim5);

    TEST_ASSERT_EQUAL_FLOAT(-42.0f, gDacVal);

#endif /* (0 == MONO1_CUT_EN_POLYPECTOMY) && (0 == MONO1_CUT_EN_PAPILLOTOMES) */
}

/**
  * @brief Kontrol edilen her HAL çağrısı hata dönerse Error_Handler() çalışmalı, kullanıcı başlatma kodu çalışmamalı
  * @retval None
  */
void test_main_halInitFailure_everyCheckedCall_haltsBeforeUserInit(void) {
// -- Test için hazırlık adımları ------------------------------
    uint32_t total;
// -------------------------------------------------------------

    // Hatasız çalıştırma ile kontrol edilen çağrı sayısı bulunur
    runMain();
    total = gHalCheckedCalls;
    TEST_ASSERT_TRUE(total > 0U);

    for (uint32_t n = 1U; n <= total; n++) {

        volatile bool isReturned = false;

        gHalFailOn = n;
        gHalCheckedCalls = 0U;
        gIrqDisabled = false;
        gpAdcDmaBuf = NULL;
        DAC->CR = 0U;

        // Hata nedeniyle yalnızca HAL_Init() çağrılır
        HAL_Init_ExpectAndReturn(HAL_OK);

        if (0 == setjmp(gJmpBuf)) {

            (void)appMain();
            isReturned = true;
        }

        (void)snprintf(gMsg, sizeof(gMsg), "hal call %u", (unsigned int)n);

        TEST_ASSERT_FALSE_MESSAGE(isReturned, gMsg);
        TEST_ASSERT_TRUE_MESSAGE(gIrqDisabled, gMsg);
        TEST_ASSERT_EQUAL_UINT32_MESSAGE(n, gHalCheckedCalls, gMsg);    // sonraki başlatma adımları çalışmadı
        TEST_ASSERT_BITS_LOW_MESSAGE(DAC_CR_EN1, DAC->CR, gMsg);
        TEST_ASSERT_NULL_MESSAGE(gpAdcDmaBuf, gMsg);
    }
}
