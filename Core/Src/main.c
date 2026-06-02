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
#include "dma.h"
#include "i2c.h"
#include "spi.h"
#include "tim.h"
#include "usart.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "lcd_spi.h"
#include "mlx90614.h"
#include "ld2452.h"
#include "servo.h"
#include <stdio.h>
#include "esp8266.h"

extern volatile uint32_t debug_rx_cnt;
extern volatile uint32_t debug_frame_cnt;

#define ALARM_CTRL_PORT   GPIOE
#define ALARM_CTRL_PIN    GPIO_PIN_5

#define ALARM_ON()        HAL_GPIO_WritePin(ALARM_CTRL_PORT, ALARM_CTRL_PIN, GPIO_PIN_SET)
#define ALARM_OFF()       HAL_GPIO_WritePin(ALARM_CTRL_PORT, ALARM_CTRL_PIN, GPIO_PIN_RESET)
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */
/* USER CODE BEGIN 0 */

// =========================================================
// ??? 终极武器：红外测温动态距离补偿表 (LUT)
// =========================================================
// 格式：{ 目标距离(mm) , 需要补偿加上的温度(℃) }
typedef struct {
    int16_t distance_mm;
    float comp_temp;
} TempCompMap_t;

TempCompMap_t Temp_Comp_Map[] = {
    {300,   0.0f},  // 0.3米以内：极近，认为探头测得很准，不补偿
    {500,   0.8f},  // 0.5米：红外开始衰减，补偿 0.8度
    {800,   1.8f},  // 0.8米：距离拉开，补偿 1.8度
    {1200,  3.5f},  // 1.2米：红外衰减严重，强力补偿 3.5度
    {1800,  5.5f},  // 1.8米：激进补偿 5.5度
    {3000,  7.0f}   // 3.0米及以上：最高补偿封顶 7.0度 (防止补偿出 100度这种离谱数据)
};
#define TEMP_MAP_SIZE (sizeof(Temp_Comp_Map) / sizeof(Temp_Comp_Map[0]))

// 根据雷达测到的 Y 轴距离，动态计算出当前需要的补偿温度
static float Get_Dynamic_Temp_Compensation(int16_t y_dist) {
    if (y_dist <= Temp_Comp_Map[0].distance_mm) return Temp_Comp_Map[0].comp_temp;
    if (y_dist >= Temp_Comp_Map[TEMP_MAP_SIZE-1].distance_mm) return Temp_Comp_Map[TEMP_MAP_SIZE-1].comp_temp;

    for (int i = 0; i < TEMP_MAP_SIZE - 1; i++) {
        if (y_dist >= Temp_Comp_Map[i].distance_mm && y_dist <= Temp_Comp_Map[i+1].distance_mm) {
            float ratio = (float)(y_dist - Temp_Comp_Map[i].distance_mm) / (Temp_Comp_Map[i+1].distance_mm - Temp_Comp_Map[i].distance_mm);
            float diff_temp = Temp_Comp_Map[i+1].comp_temp - Temp_Comp_Map[i].comp_temp;
            return Temp_Comp_Map[i].comp_temp + (ratio * diff_temp);
        }
    }
    return 0.0f;
}
/* USER CODE END 0 */
/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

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
  MX_I2C1_Init();
  MX_TIM4_Init();
  MX_USART1_UART_Init();
  MX_USART6_UART_Init();
  MX_SPI3_Init();
  /* USER CODE BEGIN 2 */
	ALARM_OFF();
// 1. 初始化屏幕硬件
	SPI_LCD_Init();
// 2. 清除上一次烧录或断电残留的画面 (这步是关键！)
	LCD_Clear(BLACK);
 	LD2452_Init();
	Servo_Init();
	ESP8266_Init();
	
	uint32_t last_update_time = 0;   
  uint32_t last_wifi_time = 0;     
  uint32_t last_servo_time = 0; 

	ESP8266_Start_Rx();
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
 /* Infinite loop */
  while (1)
  {
     LD2452_Poll();

      // ==========================================
      // ? 1. 最高优先级：雷达原生 10Hz 追踪大脑！
      // 只要解析完一帧（约100ms），立刻下发新目标！
      // 彻底摆脱 250ms 屏幕定时器的束缚！
      // ==========================================
      if (RadarData.is_updated) {
          RadarData.is_updated = false; // 清除标志
          // 直接将雷达原生数据塞给云台
          Servo_Set_Target(RadarData.target[0].is_valid, 
                           RadarData.target[0].x, 
                           RadarData.target[0].y);
      }

      // ==========================================
      // ? 2. 极速 20ms 舵机物理平滑循环
      // ==========================================
      if (HAL_GetTick() - last_servo_time >= 20) {
          last_servo_time = HAL_GetTick();
          Servo_Tick(); 
      }

// ==========================================
      // 3. 慢速 250ms 屏幕与业务循环
      // ==========================================
      if (HAL_GetTick() - last_update_time >= 250) 
      {
          last_update_time = HAL_GetTick(); 

          // 1. 获取传感器的原始物理温度
          float raw_temp = MLX90614_Read_ObjectTemp();
          float final_temp = raw_temp; // 准备一个最终温度变量
          
          int display_x = 0;
          int display_y = 0;
          uint8_t current_alarm_status = 0; 
          
          // 2. 核心：如果雷达锁定了人，就根据人的距离进行【暴力温度补偿】！
          if (RadarData.target[0].is_valid) {
              display_x = RadarData.target[0].x;
              display_y = RadarData.target[0].y;
              
              // ? 调用算法，获取当前距离对应的补偿值
              float comp_val = Get_Dynamic_Temp_Compensation(display_y);
              
              // ? 将补偿值叠加到原始温度上！
              // 如果你觉得环境比较冷，甚至可以再加 0.5 的底数： final_temp = raw_temp + comp_val + 0.5f;
              final_temp = raw_temp + comp_val; 
          }

          // 3. 屏幕显示业务数据与报警逻辑 (注意：这里要用最终补偿后的 final_temp)
          if (final_temp > -50.0f) { // 防治 I2C 错误读出 -273 度的离谱值
              // 显示给屏幕，传的是加过料的 final_temp
              LCD_Display_Center_AppInfo(final_temp, display_x, display_y);
              
              // 报警逻辑同样使用补偿后的温度
              if (final_temp > 37.5f) {
                  HAL_GPIO_TogglePin(ALARM_CTRL_PORT, ALARM_CTRL_PIN);
                  current_alarm_status = 1; 
              } else {
                  ALARM_OFF(); 
                  current_alarm_status = 0;
              }
          }

          // 4. WiFi 定时上报业务 (独立 1000ms 刷新率)
          if (HAL_GetTick() - last_wifi_time >= 1000) 
          {
              last_wifi_time = HAL_GetTick();
              // ? 发送给手机的也是经过补偿的精准温度
              ESP8266_Send_Telemetry(final_temp, display_x, display_y, current_alarm_status);
          }
      }
  }
      
}
  /* USER CODE END 3 */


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
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSI;
  RCC_OscInitStruct.PLL.PLLM = 8;
  RCC_OscInitStruct.PLL.PLLN = 168;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
  RCC_OscInitStruct.PLL.PLLQ = 4;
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
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV2;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_5) != HAL_OK)
  {
    Error_Handler();
  }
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
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}

#ifdef  USE_FULL_ASSERT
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
