/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "bipolar.h"
#include "dbglog.h"
#include "genx.h"
#include "nextion.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define LOG_TAG "main"
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
ADC_HandleTypeDef hadc1;
DMA_HandleTypeDef hdma_adc1;

DAC_HandleTypeDef hdac;

TIM_HandleTypeDef htim2;
TIM_HandleTypeDef htim4;
TIM_HandleTypeDef htim5;
TIM_HandleTypeDef htim9;
TIM_HandleTypeDef htim13;
TIM_HandleTypeDef htim14;

UART_HandleTypeDef huart1;

/* USER CODE BEGIN PV */
static Nextion_Config_t nextion;
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_DMA_Init(void);
static void MX_ADC1_Init(void);
static void MX_TIM9_Init(void);
static void MX_DAC_Init(void);
static void MX_TIM4_Init(void);
static void MX_TIM2_Init(void);
static void MX_TIM13_Init(void);
static void MX_TIM14_Init(void);
static void MX_TIM5_Init(void);

#if defined(DEBUG)
static void MX_USART1_UART_Init(void);
#endif
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

 
#if defined(DEBUG)
static char gNextionLastErrCmd[NEXTION_CMD_MAX_LEN + 1U];
static uint32_t gNextionErrRepeat = 0U;

static const char *nextionDbg_respName(uint8_t code) {

    const char *pName = "unknown";

    switch (code) {

        case NEXTION_RESP_INVALID_INSTR: { 
            pName = "Invalid Instruction";
            break;
        }
            
        case NEXTION_RESP_INVALID_CMP_ID: { 
            pName = "Invalid Component ID";
            break;
        }
            
        case NEXTION_RESP_INVALID_PAGE_ID: { 
            pName = "Invalid Page ID";
            break;
        }
            
        case NEXTION_RESP_INVALID_PIC_ID: { 
            pName = "Invalid Picture ID";
            break;
        }
            
        case NEXTION_RESP_INVALID_FONT_ID: { 
            pName = "Invalid Font ID";
            break;
        }
            
        case NEXTION_RESP_INVALID_VAR: { 
            pName = "Invalid Variable name or attribute";
            break;
        }
            
        case NEXTION_RESP_INVALID_VAR_OP: { 
            pName = "Invalid Variable Operation";
            break;
        }
            
        case NEXTION_RESP_ASSIGN_FAIL: { 
            pName = "Assignment failed to assign";
            break;
        }
            
        case NEXTION_RESP_PARAM_CNT_INVALID: { 
            pName = "Invalid Quantity of Parameters";
            break;
        }
            
        case NEXTION_RESP_VAR_TOO_LONG: { 
            pName = "Variable name too long";
            break;
        }
            
        case NEXTION_RESP_SERIAL_BUF_OVF: {
            pName = "Serial Buffer Overflow";
            break;
        }

        default: {
            break;
        }
    }

    return pName;
}

static void cbNextion_error(Nextion_Status_e status, uint8_t respCode, const char *pCmd) {

    if (0 == strncmp(pCmd, gNextionLastErrCmd, sizeof(gNextionLastErrCmd))) {
        gNextionErrRepeat++;
    } else {
        (void)strncpy(gNextionLastErrCmd, pCmd, sizeof(gNextionLastErrCmd) - 1U);
        gNextionLastErrCmd[sizeof(gNextionLastErrCmd) - 1U] = '\0';
        gNextionErrRepeat = 0U;
    }

    if ((0U == gNextionErrRepeat) || (0U == (gNextionErrRepeat % 200U))) {

        if (NEXTION_STATUS_TIMEOUT == status) {
            LOG_WRN("\x1b[1;33mekran: '%s' için ACK gelmedi (%lu tekrar)\x1b[0m", pCmd, (unsigned long)gNextionErrRepeat);
        } else {
            LOG_ERR("\x1b[1;30mekran: '%s' için NACK 0x%02X (%s) (%lu tekrar)\x1b[0m", pCmd, (unsigned)respCode, nextionDbg_respName(respCode), 
                (unsigned long)gNextionErrRepeat);
        }
    }
}
#endif /* DEBUG */

/**
  * @brief NEXTION İlklendirme Fonksiyonu
  * @param None
  * @retval None
  */
static void NEXTION_Init(void) {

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
    nextion.ack_timeout_ms = NEXTION_TIMEOUT_MS;
    (void)nextion_init(&nextion);
}

/**
  * @brief Genel TIM süresi dolduğunda çağrılan fonksiyon
  * @param pHtim Kesmeyi üreten zamanlayıcı
  * @retval None
  */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *pHtim) {

    if ((pHtim->Instance == TIM5) && gBeepAktif) {
        
        gBeepTick++;

        if (gBeepTick >= ALARM_BEEP_TOTAL_TICKS) {
            gBeepTick = 0U;
        }

        if (gBeepTick < 25U) {
            HAL_GPIO_WritePin(ALARM_PWM_S_GPIO_Port, ALARM_PWM_S_Pin, GPIO_PIN_SET);
        }

        else {
            HAL_GPIO_WritePin( ALARM_PWM_S_GPIO_Port, ALARM_PWM_S_Pin, GPIO_PIN_RESET);
        }
    }
		
    if ((TIM5 == pHtim->Instance) && (true == genx_endoEtkinMi())) {

        Monopolar_Handle_t *pH = gEndoMutex;

        if ((NULL != pH) && (1U == pH->runtime.op.start)) {

          float cutWatt = gEndoCutWattPol;
          float coagWatt = gEndoCoagWattPol;
          uint32_t cutTicks = gEndoCutTicks;
          uint8_t say = gEndoCutSay;
          float dacVal;

          say++;
          if (say <= cutTicks) {

              dacVal = ((0.000022f * cutWatt * cutWatt * cutWatt) - (0.0205f * cutWatt * cutWatt) + (10.25f * cutWatt) + 287.0f);
              dacVal /= 10.0f;

              genx_dacUygula(dacVal);
          }

          if (say > cutTicks) {
              __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_1, 108U);
              HAL_TIM_PWM_Start(&htim2, TIM_CHANNEL_1);

              dacVal = ((0.000075f * coagWatt * coagWatt * coagWatt) - (0.0212f * coagWatt * coagWatt) + (3.2617f * coagWatt) + 34.4f);

              genx_dacUygula(dacVal);
          }

          if (say >= (gEndoCoagTimer + cutTicks)) {
            
              say = 0U;
              HAL_TIM_PWM_Stop(&htim2, TIM_CHANNEL_1);
          }

          gEndoCutSay = say;
      }
    }
}
/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
    HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
    SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
    MX_GPIO_Init();
    MX_DMA_Init();
    MX_ADC1_Init();
    MX_TIM9_Init();
    MX_DAC_Init();
    MX_TIM4_Init();
    MX_TIM2_Init();
    MX_TIM13_Init();
    MX_TIM14_Init();
    MX_TIM5_Init();
#if defined(DEBUG)
    MX_USART1_UART_Init();
    dbg_init();
    dbg_printBanner();
#endif
  /* USER CODE BEGIN 2 */

    if (true == genx_initConfig()) {
        LOG_OK("GENX%u: Ref %u.%u", (unsigned)gSeri, (unsigned)gSeri, (unsigned)gRefNo);
    } else {
        LOG_ERR("\x1b[1;30mMODEL GEÇERSİZ\x1b[0m");
    }

    HAL_TIM_PWM_Stop(&htim13, TIM_CHANNEL_1);
    __HAL_TIM_SET_COMPARE(&htim13, TIM_CHANNEL_1,5U);    // 400Khz
    //
    HAL_TIM_PWM_Stop(&htim2, TIM_CHANNEL_1);
    __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_1,127U);   // 33Khz
    //
    HAL_TIM_PWM_Stop(&htim4, TIM_CHANNEL_1);
    __HAL_TIM_SET_COMPARE(&htim4, TIM_CHANNEL_1,4U);     // 500
    //
    HAL_TIM_PWM_Stop(&htim9, TIM_CHANNEL_2);
    __HAL_TIM_SET_COMPARE(&htim9, TIM_CHANNEL_2,300U);  // 600Hz
    //
    HAL_TIM_PWM_Stop(&htim14, TIM_CHANNEL_1);
    __HAL_TIM_SET_COMPARE(&htim14, TIM_CHANNEL_1,50U);  // 40Khz RF
    //

    // TIM5 kesme (endocut)
    HAL_TIM_Base_Stop_IT(&htim5);

    // LEDler
    HAL_GPIO_WritePin(BIPOLAR_LED_BEYAZ_GPIO_Port, BIPOLAR_LED_BEYAZ_Pin, GPIO_PIN_SET);
    HAL_GPIO_WritePin(MONO1_LED_BEYAZ_GPIO_Port, MONO1_LED_BEYAZ_Pin, GPIO_PIN_SET);
    HAL_GPIO_WritePin(MONO2_LED_BEYAZ_GPIO_Port, MONO2_LED_BEYAZ_Pin, GPIO_PIN_SET);
    
    // Açılış ses kapama
    HAL_GPIO_WritePin(VOLUME_1_GPIO_Port, VOLUME_1_Pin, GPIO_PIN_SET);
    HAL_GPIO_WritePin(VOLUME_2_GPIO_Port, VOLUME_2_Pin, GPIO_PIN_SET);
    HAL_GPIO_WritePin(VOLUME_3_GPIO_Port, VOLUME_3_Pin, GPIO_PIN_SET);
    HAL_GPIO_WritePin(VOLUME_4_GPIO_Port, VOLUME_4_Pin, GPIO_PIN_SET);

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
    HAL_DAC_Start(&hdac, DAC_CHANNEL_1);
    genx_dacUygula(10.0f);

    // NEXTION ilklendirme
#if defined(DEBUG)
    	nextion_setErrorCallback(cbNextion_error);
#endif

    LOG_INF("Ekran: @ USART3, bkcmd yanıtı bekleniyor...");
    NEXTION_Init();
    LOG_OK("Ekran: hazır");

    if (HAL_OK == HAL_ADC_Start_DMA(&hadc1, (uint32_t *)gAdc1DmaBuff, ADC_CH_COUNT)) {
        LOG_OK("ADC: DMA başlatıldı (%u kanal)", (unsigned)ADC_CH_COUNT);
    } else {
        LOG_ERR("\x1b[1;30mADC: DMA başlatılamadı\x1b[0m");
    }

	  selftest();

    monopolar_init();
    bipolar_init();
	  LOG_OK("İlklendirme tamamlandı, ana döngüye giriliyor");

    while (1)
    {
#if defined(DEBUG)
		    // dbg_loopMonitor();
        dbgShell_process();
#endif /* DEBUG */
        alarm_yonet();
        nextion_process();
        plate_yonet();
        error_yonet();
        touch_yonet();
        input_yonet();
        genx_pwrDegeriniOku();
        monopolar_yonet();
        bipolar_yonet();
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
    }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Configure the main internal regulator output voltage
  */
  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLM = 8;
  RCC_OscInitStruct.PLL.PLLN = 336;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
  RCC_OscInitStruct.PLL.PLLQ = 7;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV4;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV4;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_5) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief ADC1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_ADC1_Init(void)
{

  /* USER CODE BEGIN ADC1_Init 0 */

  /* USER CODE END ADC1_Init 0 */

  ADC_ChannelConfTypeDef sConfig = {0};

  /* USER CODE BEGIN ADC1_Init 1 */

  /* USER CODE END ADC1_Init 1 */

  /** Configure the global features of the ADC (Clock, Resolution, Data Alignment and number of conversion)
  */
  hadc1.Instance = ADC1;
  hadc1.Init.ClockPrescaler = ADC_CLOCK_SYNC_PCLK_DIV8;
  hadc1.Init.Resolution = ADC_RESOLUTION_12B;
  hadc1.Init.ScanConvMode = ENABLE;
  hadc1.Init.ContinuousConvMode = ENABLE;
  hadc1.Init.DiscontinuousConvMode = DISABLE;
  hadc1.Init.ExternalTrigConvEdge = ADC_EXTERNALTRIGCONVEDGE_NONE;
  hadc1.Init.ExternalTrigConv = ADC_SOFTWARE_START;
  hadc1.Init.DataAlign = ADC_DATAALIGN_RIGHT;
  hadc1.Init.NbrOfConversion = 5;
  hadc1.Init.DMAContinuousRequests = ENABLE;
  hadc1.Init.EOCSelection = ADC_EOC_SEQ_CONV;
  if (HAL_ADC_Init(&hadc1) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure for the selected ADC regular channel its corresponding rank in the sequencer and its sample time.
  */
  sConfig.Channel = ADC_CHANNEL_0;
  sConfig.Rank = 1;
  sConfig.SamplingTime = ADC_SAMPLETIME_84CYCLES;
  if (HAL_ADC_ConfigChannel(&hadc1, &sConfig) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure for the selected ADC regular channel its corresponding rank in the sequencer and its sample time.
  */
  sConfig.Channel = ADC_CHANNEL_1;
  sConfig.Rank = 2;
  if (HAL_ADC_ConfigChannel(&hadc1, &sConfig) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure for the selected ADC regular channel its corresponding rank in the sequencer and its sample time.
  */
  sConfig.Channel = ADC_CHANNEL_2;
  sConfig.Rank = 3;
  if (HAL_ADC_ConfigChannel(&hadc1, &sConfig) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure for the selected ADC regular channel its corresponding rank in the sequencer and its sample time.
  */
  sConfig.Channel = ADC_CHANNEL_3;
  sConfig.Rank = 4;
  if (HAL_ADC_ConfigChannel(&hadc1, &sConfig) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure for the selected ADC regular channel its corresponding rank in the sequencer and its sample time.
  */
  sConfig.Channel = ADC_CHANNEL_8;
  sConfig.Rank = 5;
  if (HAL_ADC_ConfigChannel(&hadc1, &sConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN ADC1_Init 2 */

  /* USER CODE END ADC1_Init 2 */

}

/**
  * @brief DAC Initialization Function
  * @param None
  * @retval None
  */
static void MX_DAC_Init(void)
{

  /* USER CODE BEGIN DAC_Init 0 */

  /* USER CODE END DAC_Init 0 */

  DAC_ChannelConfTypeDef sConfig = {0};

  /* USER CODE BEGIN DAC_Init 1 */

  /* USER CODE END DAC_Init 1 */

  /** DAC Initialization
  */
  hdac.Instance = DAC;
  if (HAL_DAC_Init(&hdac) != HAL_OK)
  {
    Error_Handler();
  }

  /** DAC channel OUT1 config
  */
  sConfig.DAC_Trigger = DAC_TRIGGER_NONE;
  sConfig.DAC_OutputBuffer = DAC_OUTPUTBUFFER_ENABLE;
  if (HAL_DAC_ConfigChannel(&hdac, &sConfig, DAC_CHANNEL_1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN DAC_Init 2 */

  /* USER CODE END DAC_Init 2 */

}

/**
  * @brief TIM2 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM2_Init(void)
{

  /* USER CODE BEGIN TIM2_Init 0 */

  /* USER CODE END TIM2_Init 0 */

  TIM_MasterConfigTypeDef sMasterConfig = {0};
  TIM_OC_InitTypeDef sConfigOC = {0};

  /* USER CODE BEGIN TIM2_Init 1 */

  /* USER CODE END TIM2_Init 1 */
  htim2.Instance = TIM2;
  htim2.Init.Prescaler = 10-1;
  htim2.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim2.Init.Period = 254-1;
  htim2.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim2.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_PWM_Init(&htim2) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim2, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sConfigOC.OCMode = TIM_OCMODE_PWM1;
  sConfigOC.Pulse = 0;
  sConfigOC.OCPolarity = TIM_OCPOLARITY_HIGH;
  sConfigOC.OCFastMode = TIM_OCFAST_DISABLE;
  if (HAL_TIM_PWM_ConfigChannel(&htim2, &sConfigOC, TIM_CHANNEL_1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM2_Init 2 */

  /* USER CODE END TIM2_Init 2 */
  HAL_TIM_MspPostInit(&htim2);

}

/**
  * @brief TIM4 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM4_Init(void)
{

  /* USER CODE BEGIN TIM4_Init 0 */

  /* USER CODE END TIM4_Init 0 */

  TIM_MasterConfigTypeDef sMasterConfig = {0};
  TIM_OC_InitTypeDef sConfigOC = {0};

  /* USER CODE BEGIN TIM4_Init 1 */

  /* USER CODE END TIM4_Init 1 */
  htim4.Instance = TIM4;
  htim4.Init.Prescaler = 21-1;
  htim4.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim4.Init.Period = 8-1;
  htim4.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim4.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_PWM_Init(&htim4) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim4, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sConfigOC.OCMode = TIM_OCMODE_PWM1;
  sConfigOC.Pulse = 0;
  sConfigOC.OCPolarity = TIM_OCPOLARITY_HIGH;
  sConfigOC.OCFastMode = TIM_OCFAST_DISABLE;
  if (HAL_TIM_PWM_ConfigChannel(&htim4, &sConfigOC, TIM_CHANNEL_1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM4_Init 2 */

  /* USER CODE END TIM4_Init 2 */
  HAL_TIM_MspPostInit(&htim4);

}

/**
  * @brief TIM5 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM5_Init(void)
{

  /* USER CODE BEGIN TIM5_Init 0 */

  /* USER CODE END TIM5_Init 0 */

  TIM_ClockConfigTypeDef sClockSourceConfig = {0};
  TIM_MasterConfigTypeDef sMasterConfig = {0};

  /* USER CODE BEGIN TIM5_Init 1 */

  /* USER CODE END TIM5_Init 1 */
  htim5.Instance = TIM5;
  htim5.Init.Prescaler = 24000-1;
  htim5.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim5.Init.Period = 35-1;
  htim5.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim5.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_ENABLE;
  if (HAL_TIM_Base_Init(&htim5) != HAL_OK)
  {
    Error_Handler();
  }
  sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
  if (HAL_TIM_ConfigClockSource(&htim5, &sClockSourceConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim5, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM5_Init 2 */

  /* USER CODE END TIM5_Init 2 */

}

/**
  * @brief TIM9 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM9_Init(void)
{

  /* USER CODE BEGIN TIM9_Init 0 */

  /* USER CODE END TIM9_Init 0 */

  TIM_OC_InitTypeDef sConfigOC = {0};

  /* USER CODE BEGIN TIM9_Init 1 */

  /* USER CODE END TIM9_Init 1 */
  htim9.Instance = TIM9;
  htim9.Init.Prescaler = 210-1;
  htim9.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim9.Init.Period = 600-1;
  htim9.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim9.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_PWM_Init(&htim9) != HAL_OK)
  {
    Error_Handler();
  }
  sConfigOC.OCMode = TIM_OCMODE_PWM1;
  sConfigOC.Pulse = 0;
  sConfigOC.OCPolarity = TIM_OCPOLARITY_HIGH;
  sConfigOC.OCFastMode = TIM_OCFAST_DISABLE;
  if (HAL_TIM_PWM_ConfigChannel(&htim9, &sConfigOC, TIM_CHANNEL_2) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM9_Init 2 */

  /* USER CODE END TIM9_Init 2 */
  HAL_TIM_MspPostInit(&htim9);

}

/**
  * @brief TIM13 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM13_Init(void)
{

  /* USER CODE BEGIN TIM13_Init 0 */

  /* USER CODE END TIM13_Init 0 */

  TIM_OC_InitTypeDef sConfigOC = {0};

  /* USER CODE BEGIN TIM13_Init 1 */

  /* USER CODE END TIM13_Init 1 */
  htim13.Instance = TIM13;
  htim13.Init.Prescaler = 21-1;
  htim13.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim13.Init.Period = 10-1;
  htim13.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim13.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_Base_Init(&htim13) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_TIM_PWM_Init(&htim13) != HAL_OK)
  {
    Error_Handler();
  }
  sConfigOC.OCMode = TIM_OCMODE_PWM1;
  sConfigOC.Pulse = 0;
  sConfigOC.OCPolarity = TIM_OCPOLARITY_HIGH;
  sConfigOC.OCFastMode = TIM_OCFAST_DISABLE;
  if (HAL_TIM_PWM_ConfigChannel(&htim13, &sConfigOC, TIM_CHANNEL_1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM13_Init 2 */

  /* USER CODE END TIM13_Init 2 */
  HAL_TIM_MspPostInit(&htim13);

}

/**
  * @brief TIM14 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM14_Init(void)
{

  /* USER CODE BEGIN TIM14_Init 0 */

  /* USER CODE END TIM14_Init 0 */

  TIM_OC_InitTypeDef sConfigOC = {0};

  /* USER CODE BEGIN TIM14_Init 1 */

  /* USER CODE END TIM14_Init 1 */
  htim14.Instance = TIM14;
  htim14.Init.Prescaler = 21-1;
  htim14.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim14.Init.Period = 100-1;
  htim14.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim14.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_Base_Init(&htim14) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_TIM_PWM_Init(&htim14) != HAL_OK)
  {
    Error_Handler();
  }
  sConfigOC.OCMode = TIM_OCMODE_PWM1;
  sConfigOC.Pulse = 0;
  sConfigOC.OCPolarity = TIM_OCPOLARITY_HIGH;
  sConfigOC.OCFastMode = TIM_OCFAST_DISABLE;
  if (HAL_TIM_PWM_ConfigChannel(&htim14, &sConfigOC, TIM_CHANNEL_1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM14_Init 2 */

  /* USER CODE END TIM14_Init 2 */
  HAL_TIM_MspPostInit(&htim14);

}

#if defined(DEBUG)
/**
  * @brief USART1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_USART1_UART_Init(void)
{

  /* USER CODE BEGIN USART1_Init 0 */

  /* USER CODE END USART1_Init 0 */

  /* USER CODE BEGIN USART1_Init 1 */

  /* USER CODE END USART1_Init 1 */
  huart1.Instance = USART1;
  huart1.Init.BaudRate = 230400;
  huart1.Init.WordLength = UART_WORDLENGTH_8B;
  huart1.Init.StopBits = UART_STOPBITS_1;
  huart1.Init.Parity = UART_PARITY_NONE;
  huart1.Init.Mode = UART_MODE_TX_RX;
  huart1.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart1.Init.OverSampling = UART_OVERSAMPLING_16;
  if (HAL_UART_Init(&huart1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN USART1_Init 2 */

  /* USER CODE END USART1_Init 2 */

}
#endif

/**
  * Enable DMA controller clock
  */
static void MX_DMA_Init(void)
{

  /* DMA controller clock enable */
  __HAL_RCC_DMA2_CLK_ENABLE();

  /* DMA interrupt init */
  /* DMA2_Stream0_IRQn interrupt configuration */
  HAL_NVIC_SetPriority(DMA2_Stream0_IRQn, 0, 0);
  HAL_NVIC_EnableIRQ(DMA2_Stream0_IRQn);

}

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};
  /* USER CODE BEGIN MX_GPIO_Init_1 */

  /* USER CODE END MX_GPIO_Init_1 */

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOE_CLK_ENABLE();
  __HAL_RCC_GPIOC_CLK_ENABLE();
  __HAL_RCC_GPIOH_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();
  __HAL_RCC_GPIOD_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOE, SOUND_RELAY_Pin|VOLUME_1_Pin|VOLUME_3_Pin|VOLUME_4_Pin
                          |PLATE_LED_YESIL_Pin|PLATE_LED_KIRMIZI_Pin|BIPOLAR_LED_MAVI_Pin|BIPOLAR_LED_BEYAZ_Pin
                          |BIPOLAR_LED_SARI_Pin|RF_MONO_X_FAN_Pin|RF_MONO_RELAY_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOC, BIPOLAR_CUT_R_Pin|ALARM_SOUND_R_Pin|MONO_KORUMA_Pin|MAIN_BOARD_PWM_R_Pin
                          |ALARM_PWM_S_Pin|MONO1_LED_BEYAZ_Pin|RF_BIPOLAR_R2_Pin|SPRAY_RELAY_Pin
                          |PLATE_RELAY_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOB, VOLUME_2_Pin|MONO2_LED_MAVI_Pin|MONO1_LED_MAVI_Pin|_74LS_R1_Pin
                          |MONO2_LED_SARI_Pin|MULTIPLEXER_S_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOD, PWR_ON_R_Pin|FAN_R_Pin|_74LS_R2_Pin|BIPOLAR_ON_R_Pin
                          |MONO2_LED_BEYAZ_Pin|MONO1_LED_SARI_Pin|RF_GND_EARTH_R_Pin|HAND_RELAY_Pin
                          |MONO1_RELAY_Pin|LIGASURE_R1_Pin|MONO2_RELAY_Pin|RF_PWR_RELAY_Pin
                          |RF_BIPOLAR_R_Pin|LIGASURE_R2_Pin|LIGASURE_R3_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOA, CD4051_A_Pin|CD4051_B_Pin|CD4051_C_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pins : SOUND_RELAY_Pin VOLUME_1_Pin VOLUME_3_Pin VOLUME_4_Pin
                           PLATE_LED_YESIL_Pin PLATE_LED_KIRMIZI_Pin BIPOLAR_LED_MAVI_Pin BIPOLAR_LED_BEYAZ_Pin
                           BIPOLAR_LED_SARI_Pin RF_MONO_X_FAN_Pin RF_MONO_RELAY_Pin */
  GPIO_InitStruct.Pin = SOUND_RELAY_Pin|VOLUME_1_Pin|VOLUME_3_Pin|VOLUME_4_Pin
                          |PLATE_LED_YESIL_Pin|PLATE_LED_KIRMIZI_Pin|BIPOLAR_LED_MAVI_Pin|BIPOLAR_LED_BEYAZ_Pin
                          |BIPOLAR_LED_SARI_Pin|RF_MONO_X_FAN_Pin|RF_MONO_RELAY_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOE, &GPIO_InitStruct);

  /*Configure GPIO pins : BIPOLAR_CUT_R_Pin ALARM_SOUND_R_Pin MONO_KORUMA_Pin MAIN_BOARD_PWM_R_Pin
                           ALARM_PWM_S_Pin MONO1_LED_BEYAZ_Pin RF_BIPOLAR_R2_Pin SPRAY_RELAY_Pin
                           PLATE_RELAY_Pin */
  GPIO_InitStruct.Pin = BIPOLAR_CUT_R_Pin|ALARM_SOUND_R_Pin|MONO_KORUMA_Pin|MAIN_BOARD_PWM_R_Pin
                          |ALARM_PWM_S_Pin|MONO1_LED_BEYAZ_Pin|RF_BIPOLAR_R2_Pin|SPRAY_RELAY_Pin
                          |PLATE_RELAY_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);

  /*Configure GPIO pins : BIPOLAR_TEK_PEDAL_Pin RF_KALEM_Pin */
  GPIO_InitStruct.Pin = BIPOLAR_TEK_PEDAL_Pin|RF_KALEM_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);

  /*Configure GPIO pins : VOLUME_2_Pin MONO2_LED_MAVI_Pin MONO1_LED_MAVI_Pin _74LS_R1_Pin
                           MONO2_LED_SARI_Pin MULTIPLEXER_S_Pin */
  GPIO_InitStruct.Pin = VOLUME_2_Pin|MONO2_LED_MAVI_Pin|MONO1_LED_MAVI_Pin|_74LS_R1_Pin
                          |MONO2_LED_SARI_Pin|MULTIPLEXER_S_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  /*Configure GPIO pins : CIFT_PEDAL_CUT_Pin CIFT_PEDAL_COAG_Pin */
  GPIO_InitStruct.Pin = CIFT_PEDAL_CUT_Pin|CIFT_PEDAL_COAG_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(GPIOE, &GPIO_InitStruct);

  /*Configure GPIO pins : PWR_ON_R_Pin FAN_R_Pin _74LS_R2_Pin BIPOLAR_ON_R_Pin
                           MONO2_LED_BEYAZ_Pin MONO1_LED_SARI_Pin RF_GND_EARTH_R_Pin HAND_RELAY_Pin
                           MONO1_RELAY_Pin LIGASURE_R1_Pin MONO2_RELAY_Pin RF_PWR_RELAY_Pin
                           RF_BIPOLAR_R_Pin LIGASURE_R2_Pin LIGASURE_R3_Pin */
  GPIO_InitStruct.Pin = PWR_ON_R_Pin|FAN_R_Pin|_74LS_R2_Pin|BIPOLAR_ON_R_Pin
                          |MONO2_LED_BEYAZ_Pin|MONO1_LED_SARI_Pin|RF_GND_EARTH_R_Pin|HAND_RELAY_Pin
                          |MONO1_RELAY_Pin|LIGASURE_R1_Pin|MONO2_RELAY_Pin|RF_PWR_RELAY_Pin
                          |RF_BIPOLAR_R_Pin|LIGASURE_R2_Pin|LIGASURE_R3_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOD, &GPIO_InitStruct);

  /*Configure GPIO pins : CD4051_A_Pin CD4051_B_Pin CD4051_C_Pin */
  GPIO_InitStruct.Pin = CD4051_A_Pin|CD4051_B_Pin|CD4051_C_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /*Configure GPIO pins : MONO2_KALEM_COAG_Pin MONO1_KALEM_COAG_Pin MONO2_KALEM_CUT_Pin MONO1_KALEM_CUT_Pin */
  GPIO_InitStruct.Pin = MONO2_KALEM_COAG_Pin|MONO1_KALEM_COAG_Pin|MONO2_KALEM_CUT_Pin|MONO1_KALEM_CUT_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  /* USER CODE BEGIN MX_GPIO_Init_2 */

  /* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */

/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  // GCOVR_EXCL_START
  __disable_irq();
  while (1)
  {
  }
  // GCOVR_EXCL_STOP
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
