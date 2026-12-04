/**
 * ╔═══════════════════════════════════════════════════════════════════════╗
 * ║                                TRQ-2026                               ║
 * ╚═══════════════════════════════════════════════════════════════════════╝
 * 
 * @file            bootloader.c
 * @brief           16 KB'lık alana sığacak şekilde tasarlanmış, donanıma doğrudan 
 *                  erişim sağlayan önyükleyici.
 * 
 * @author          destrocore
 * @date            2026
 * 
 * @details
 * Sistem ilklendirme, CRC32 kullanarak firmware imajı doğrulama ve cihaz 
 * uygulama imajına güvenli geçiş işlemlerini gerçekleştirir.
 */

#include "main.h"

/* ============================================================
 * Özel tip tanımlamaları
 * ============================================================*/
typedef enum {
    BL_BOOTTARGET_NONE      = 0U,
    // BL_BOOTTARGET_UPDATER   = 1U,
    BL_BOOTTARGET_APP       = 2U
} bl_bootTarget_e;

/** @addtogroup Exported_macro
  * @{
  */
#define SET_BIT(REG, BIT)     ((REG) |= (BIT))

#define CLEAR_BIT(REG, BIT)   ((REG) &= ~(BIT))

#define READ_BIT(REG, BIT)    ((REG) & (BIT))

#define CLEAR_REG(REG)        ((REG) = (0x0))

#define WRITE_REG(REG, VAL)   ((REG) = (VAL))

/* ============================================================
 * Özel fonksiyon prototipleri
 * ============================================================*/
static void rcc_init(void);
static void NEXTION_Init(void);
static bool bl_waitRefCodeOk(void);
static void bl_initializeFirmware(void);
bool bl_isImageInitialized(uint32_t imageAddr);
bool bl_isImageValid(uint32_t imageAddr, uint32_t imageMagic);
static bl_bootTarget_e bl_getBootTarget(void);
static void deinit_system(void);
static __attribute__((noreturn)) void boot_to_image(uint32_t vectorAddr);
void HardFault_Handler(void);

/**
 * @brief This function handles System tick timer.
 */
void SysTick_Handler(void) {

  HAL_IncTick();
}

void USART3_IRQHandler(void) {
    
	nextion_irqHandler();
}

/**
 * @brief  Önyükleyicinin ana giriş noktası
 * @retval int Normal çalışmada asla geri dönmez
 */
int main(void) {

    HAL_Init();
    rcc_init();
    NEXTION_Init();

    const bl_bootTarget_e target = bl_getBootTarget();

    switch(target) {
        case BL_BOOTTARGET_APP: {
            bl_initializeFirmware();
            deinit_system();
            boot_to_image(APP_ADDR + IMAGE_HDR_SIZE);
            break;
        }

        // case BL_BOOTTARGET_UPDATER: {
        //     deinit_system();
        //     boot_to_image(UPDATER_ADDR + IMAGE_HDR_SIZE);
        //     break;
        // }

        default: {
            break;
        }
    }

    while (1) {
        __NOP();
    }
}

/**
 * @brief  RCC saat sistemini HSI olarak başlat
 * @retval None
 */
static void rcc_init(void) {
    
    RCC->CR |= RCC_CR_HSION;
    while (0U == (RCC->CR & RCC_CR_HSIRDY)) {
        // HSI'nin hazır olmasını bekle
    }

    // SYSCLK'u HSI'ye değiştirin
    RCC->CFGR = (RCC->CFGR & ~RCC_CFGR_SW) | RCC_CFGR_SW_HSI;
    while (RCC_CFGR_SWS_HSI != (RCC->CFGR & RCC_CFGR_SWS)) {
        // HSI bitinin ayarlanmasını bekle
    }

    RCC->CFGR &= ~(RCC_CFGR_HPRE | RCC_CFGR_PPRE1 | RCC_CFGR_PPRE2);

    // Çevre birimlerinin saatlerini etkinleştirin
    RCC->AHB1ENR |= RCC_AHB1ENR_CRCEN | RCC_AHB1ENR_GPIODEN;
    RCC->APB2ENR |= RCC_APB2ENR_SYSCFGEN;

    (void)RCC->AHB1ENR;
    (void)RCC->APB2ENR;
}

/**
 * @brief NEXTION İlklendirme Fonksiyonu
 * @param None
 * @retval None
 */
static void NEXTION_Init(void) {

    static Nextion_Config_t nextion;
	nextion.pUsart = USART3;
    nextion.pGpio_port = GPIOB;
    nextion.rx_pin_num = 11U;
    nextion.tx_pin_num = 10U;
    nextion.gpio_af = GPIO_AF7_USART3;
    nextion.gpio_ahb1_bits = RCC_AHB1ENR_GPIOBEN;
    nextion.apbx_bit = RCC_APB1ENR_USART3EN;
    nextion.is_apb2 = 0U;
    nextion.apb_freq_hz = HAL_RCC_GetPCLK1Freq();
    nextion.baud_rate = 115200U;
    nextion.irqn = USART3_IRQn;
    nextion.nvic_priority = 8U;
    nextion.ack_timeout_ms = NEXTION_TIMEOUT_MS/2;
    (void)nextion_init(&nextion);
}

/**
 * @brief Sayfa 34'teki OK butonun basılıp basılmadığını döndürür
 * @retval Eğer buton basıldıysa true, aksi halde false
 */
static bool bl_waitRefCodeOk(void) {

    Nextion_Frame_t frame;
    const uint32_t startTick = HAL_GetTick();

    while (1) {
        nextion_process();

        // Sahte okumayla alakası olmayan paketler aradan çıkarılır
        while (NEXTION_STATUS_OK == nextion_readFrame(&frame)) {
            
            if ((NEXTION_FRAME_TOUCH == frame.type) && (0x65U == frame.code) && (3U <= frame.length) &&
                (0x22U == frame.data[0U]) && (0x0FU == frame.data[1U]) && (0x01U == frame.data[2U])) {
                
                return true;
            }
        }

        if (((HAL_GetTick() - startTick) >= NEXTION_TIMEOUT_MS/10)) {
            return false;
        }
    }
}

/**
 * @brief İlkendirilmemiş firmware'i ilklendirir
 * @retval None
 */
static void bl_initializeFirmware(void) {
    
    Nextion_Status_e status = NEXTION_STATUS_TIMEOUT;
    uint32_t val = 0;

    if (true != bl_isImageInitialized(APP_ADDR)) {
        
        do {
            status = nextion_sendCmdBlocking("page 34", NEXTION_TIMEOUT_MS);
        } while (NEXTION_STATUS_TIMEOUT == status);

        status = NEXTION_STATUS_TIMEOUT;

        do {
            status = nextion_sendCmdBlocking("wepo 0,450", NEXTION_TIMEOUT_MS);
        } while (NEXTION_STATUS_TIMEOUT == status);

        uint16_t model[2];
        memset(&model, 0x00U, sizeof(model));

        while (true != bl_waitRefCodeOk()) {
            // OK'ye tıklanmasını bekler
        }
        
        status = NEXTION_STATUS_TIMEOUT;

        // series
        do {
            status = nextion_getVarBlocking(&val, "get S34_model_ref.series.val", sizeof(val));
        } while (NEXTION_STATUS_TIMEOUT == status);

        model[0] = (uint16_t)(val & 0xFFFFU);
        status = NEXTION_STATUS_TIMEOUT;
        val = 0U;

        // submodel
        do {
            status = nextion_getVarBlocking(&val, "get S34_model_ref.submodel.val", sizeof(val));
        } while (NEXTION_STATUS_TIMEOUT == status);

        model[1] = (uint16_t)(val & 0xFFFFU);

        (void)flash_write((uint32_t)(APP_ADDR + offsetof(Image_Hdr_t, series)), (uint8_t *)model, sizeof(model));
    }

    // ekrandaki model ref doğru mu
    do {
        status = nextion_getVarBlocking(&val, "get S0_acilma.modelRef.val", sizeof(val));
    } while (NEXTION_STATUS_TIMEOUT == status);

    uint32_t modelRef = (*(const Image_Hdr_t *)APP_ADDR).series * 1000U + (*(const Image_Hdr_t *)APP_ADDR).submodel;

    char numBuff[48];

    while (modelRef != val) {

        memset(&numBuff, 0x00U, sizeof(numBuff));
        uint32_t tempRef = modelRef;
        val = 0U;
        char tmp[10];
        uint32_t n = 0U;
        uint32_t p = (uint32_t)strlen("sys0=");

        do { 
            tmp[n++] = (char)('0' + (tempRef % 10U));
            tempRef /= 10U; 
        } while (0U != tempRef);

        memcpy(numBuff, "sys0=", p);
        while (0U != n) { 
            numBuff[p++] = tmp[--n]; 
        }
        numBuff[p] = '\0';

        status = nextion_sendCmdBlocking(numBuff, NEXTION_TIMEOUT_MS);

        if (NEXTION_STATUS_OK == status) {
            status = nextion_sendCmdBlocking("wepo sys0,450", NEXTION_TIMEOUT_MS);
        }

        do {
            status = nextion_getVarBlocking(&val, "get sys0", sizeof(val));
        } while (NEXTION_STATUS_TIMEOUT == status);
    }

    // version major
    do {
        status = nextion_getVarBlocking(&val, "get S0_acilma.ver_major.val", sizeof(val));
    } while (NEXTION_STATUS_TIMEOUT == status);

    if (val != (*(const Image_Hdr_t *)APP_ADDR).version_major) {
        
        memset(&numBuff, 0x00U, sizeof(numBuff));

        do {
            status = nextion_sendNum(numBuff, sizeof(numBuff), "S0_acilma.ver_major.val=", (*(const Image_Hdr_t *)APP_ADDR).version_major);
        } while (NEXTION_STATUS_TIMEOUT == status);
    }

    val = 0U;

    // version minor
    do {
        status = nextion_getVarBlocking(&val, "get S0_acilma.ver_minor.val", sizeof(val));
    } while (NEXTION_STATUS_TIMEOUT == status);

    if (val != (*(const Image_Hdr_t *)APP_ADDR).version_minor) {
        
        memset(&numBuff, 0x00U, sizeof(numBuff));

        do {
            status = nextion_sendNum(numBuff, sizeof(numBuff), "S0_acilma.ver_minor.val=", (*(const Image_Hdr_t *)APP_ADDR).version_minor);
        } while (NEXTION_STATUS_TIMEOUT == status);
    }

    do {
        status = nextion_sendCmdBlocking("page 0", NEXTION_TIMEOUT_MS);
    } while (NEXTION_STATUS_TIMEOUT == status);
}

/**
 * @brief Hangi bileşenin başlatılacağını belirler
 * @retval `bl_bootTarget_e` Başlatılacak hedef veya her 
 * ikisi de başarısız olursa `BL_BOOTTARGET_NONE`
 */
static bl_bootTarget_e bl_getBootTarget(void) {

    if (true == bl_isImageValid(APP_ADDR, IMAGE_MAGIC_APP)) {
        return BL_BOOTTARGET_APP;
    }
    
    // if (true == bl_isImageValid(UPDATER_ADDR, IMAGE_MAGIC_UPDATER)) {
    //     return BL_BOOTTARGET_UPDATER;
    // }

    return BL_BOOTTARGET_NONE;
}

/**
 * @brief Firmware İn ilklendirilip ilklendirilmemiş olduğunu döndürür
 * @retval ilklendirildi ise true, aksi halde false
 */
bool bl_isImageInitialized(uint32_t imageAddr) {

    const Image_Hdr_t *pHdr = (const Image_Hdr_t *)imageAddr;

    bool res = ((0xFFFFU != pHdr->series) && (0xFFFFU != pHdr->submodel)) ? true : false;

    return res;
}

/**
 * @brief Bir firmware imajını doğrular
 * @param imageAddr İmajının Image_Hdr_t'li flash adresi
 * @param imageMagic Image_Hdr_t.image_magic'te beklenen magic değer
 * @retval İmaj başlığı geçerliyse - `true`
 */
bool bl_isImageValid(uint32_t imageAddr, uint32_t imageMagic) {

    const Image_Hdr_t *pHdr = (const Image_Hdr_t *)imageAddr;
    
    if (imageMagic != pHdr->image_magic) {
        
        return false;
    }

    if (0U == pHdr->data_size) {
        return false;
    }

    if (IMAGE_HDR_VERSION != pHdr->image_hdr_version) {
        return false;
    }

    return true;

}

/**
 * @brief  Önyükleyici tarafından kullanılan çevre birimlerini devretme öncesinde devre dışı bırakır.
 * @retval None
 */
static void deinit_system(void) {
    // Kullanılan CRC çevre birimini sıfırla
    RCC->AHB1RSTR |= RCC_AHB1RSTR_CRCRST;
    RCC->AHB1RSTR &= ~RCC_AHB1RSTR_CRCRST;

    // Kullanılan APB çevre birimlerini sıfırla
    RCC->APB1RSTR |= RCC_APB1RSTR_PWRRST;
    RCC->APB1RSTR &= ~RCC_APB1RSTR_PWRRST;

    RCC->APB2RSTR |= RCC_APB2RSTR_SYSCFGRST;
    RCC->APB2RSTR &= ~RCC_APB2RSTR_SYSCFGRST;

    // Çevre birimlerinin saatlerini kapat
    RCC->AHB1ENR &= ~RCC_AHB1ENR_CRCEN;
    RCC->APB1ENR &= ~RCC_APB1ENR_PWREN;
    RCC->APB2ENR &= ~RCC_APB2ENR_SYSCFGEN;

    // Tüm NVIC'leri ve bekleme bitlerini temizle
    for (uint8_t i = 0U; i < 8U; i++) {
        NVIC->ICER[i] = 0xFFFFFFFFU;
        NVIC->ICPR[i] = 0xFFFFFFFFU;
    }

    // HSION bitini setle
    SET_BIT(RCC->CR, RCC_CR_HSION | RCC_CR_HSITRIM_4); 

    // CFGR kaydını sıfırla
    CLEAR_REG(RCC->CFGR);

    // HSEON, CSSON, PLLON, PLLI2S'yi sıfırla
    CLEAR_BIT(RCC->CR, RCC_CR_HSEON | RCC_CR_CSSON | RCC_CR_PLLON| RCC_CR_PLLI2SON); 

    // PLLCFGR kaydını sıfırla 
    CLEAR_REG(RCC->PLLCFGR);
    SET_BIT(RCC->PLLCFGR, RCC_PLLCFGR_PLLM_4 | RCC_PLLCFGR_PLLN_6 | RCC_PLLCFGR_PLLN_7 | RCC_PLLCFGR_PLLQ_2); 
    
    // PLLI2SCFGR kaydını sıfırla 
    CLEAR_REG(RCC->PLLI2SCFGR);
    SET_BIT(RCC->PLLI2SCFGR,  RCC_PLLI2SCFGR_PLLI2SN_6 | RCC_PLLI2SCFGR_PLLI2SN_7 | RCC_PLLI2SCFGR_PLLI2SR_1);
    
    // HSEBYP bitini sıfırla
    CLEAR_BIT(RCC->CR, RCC_CR_HSEBYP);
    
    // Tüm kesmeleri devre dışı bırak
    CLEAR_REG(RCC->CIR); 

    SysTick->CTRL = 0U;
    SysTick->LOAD = 0U;
    SysTick->VAL  = 0U;
}

/**
 * @brief  Vektör tablosu `vectorAddr` adresinde başlayan imajına kontrolü devreder
 * @param  vectorAddr Hedef imajın vektör tablosunun adresi
 * @retval None
 * @note Hiçbir zaman geri dönmez
 */
static __attribute__((noreturn)) void boot_to_image(uint32_t vectorAddr) {

    const uint32_t appMsp = *(const uint32_t *)(vectorAddr);
    const uint32_t appResetHandler = *(const uint32_t *)(vectorAddr + 4);

    // PendSV temizle
    SCB->ICSR |= SCB_ICSR_PENDSTCLR_Msk;
    
    // Hata işleyicilerini devre dışı bırak
    SCB->SHCSR &= ~( SCB_SHCSR_USGFAULTENA_Msk | SCB_SHCSR_BUSFAULTENA_Msk \ 
                    | SCB_SHCSR_MEMFAULTENA_Msk ) ;

    SCB->VTOR = (uint32_t)vectorAddr;

    __set_MSP(appMsp);
	__set_PSP(appMsp);

    void (*pReset)(void) = (void (*)(void))appResetHandler;
    pReset();

    while (1) {
        __NOP();
    }
}

/* --------------------------------------------------------------------------
 * Hata / arıza işleyicileri
 * -------------------------------------------------------------------------*/

/**
 * @brief HardFault işleyicisi
 * @note Volatile okuma işlemleri, derleyicinin register değerlerini optimize ederek kaldırmasını engeller; 
 * böylece bu değerler debugger üzerinde görülebilir hale gelir
 */
void HardFault_Handler(void) {

    volatile uint32_t cfsr = SCB->CFSR;     // Yapılandırılabilir Hata Durumu
    volatile uint32_t hfsr = SCB->HFSR;     // HardFault durumu
    volatile uint32_t bfar = SCB->BFAR;     // Bus Fault adresi
    volatile uint32_t mmar = SCB->MMFAR;    // MemManage Fault adresi
    (void)cfsr; (void)hfsr; (void)bfar; (void)mmar;
    while (1) {
        __NOP();
    }
}