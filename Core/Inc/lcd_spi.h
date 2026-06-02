#ifndef __LCD_SPI_H
#define __LCD_SPI_H

#include "stm32f4xx_hal.h"
#include "lcd_fonts.h" // 假设包含字体结构体 sFONT 和 CH_Font24 等字模

/* ---------------- 屏幕参数定义 ---------------- */
// 假设屏幕分辨率为 240x240，请根据实际屏幕修改
#define LCD_WIDTH  240
#define LCD_HEIGHT 240

/* ---------------- 引脚宏定义 ---------------- */
// CS: PD11, DC: PD12, BL: PD13
#define LCD_CS_PORT    GPIOD
#define LCD_CS_PIN     GPIO_PIN_11

#define LCD_DC_PORT    GPIOD
#define LCD_DC_PIN     GPIO_PIN_12

#define LCD_BL_PORT    GPIOD
#define LCD_BL_PIN     GPIO_PIN_13

/* ---------------- 引脚操作宏 ---------------- */
#define LCD_CS_LOW()   HAL_GPIO_WritePin(LCD_CS_PORT, LCD_CS_PIN, GPIO_PIN_RESET)
#define LCD_CS_HIGH()  HAL_GPIO_WritePin(LCD_CS_PORT, LCD_CS_PIN, GPIO_PIN_SET)

#define LCD_DC_CMD()   HAL_GPIO_WritePin(LCD_DC_PORT, LCD_DC_PIN, GPIO_PIN_RESET)
#define LCD_DC_DATA()  HAL_GPIO_WritePin(LCD_DC_PORT, LCD_DC_PIN, GPIO_PIN_SET)

#define LCD_BL_OFF()   HAL_GPIO_WritePin(LCD_BL_PORT, LCD_BL_PIN, GPIO_PIN_RESET)
#define LCD_BL_ON()    HAL_GPIO_WritePin(LCD_BL_PORT, LCD_BL_PIN, GPIO_PIN_SET)
/* ---------------- 常用颜色定义 (RGB565格式) ---------------- */
#define WHITE         0xFFFF
#define BLACK         0x0000
#define BLUE          0x001F  
#define RED           0xF800
#define GREEN         0x07E0
#define YELLOW        0xFFE0

/* ---------------- 函数声明 ---------------- */
void SPI_LCD_Init(void);
void LCD_Clear(uint16_t color); // 添加清屏函数
void LCD_SetTextFont(sFONT *font);
void LCD_DisplayString(uint16_t x, uint16_t y, char *p);
void LCD_Display_Center_AppInfo(float temperature, int val_x, int val_y);
/* ---------------- 函数声明 ---------------- */
void SPI_LCD_Init(void);
void LCD_SetTextFont(sFONT *font);
void LCD_DisplayString(uint16_t x, uint16_t y, char *p);

// 业务需求函数：在屏幕正中间显示温度及状态
void LCD_Display_Center_AppInfo(float temperature, int val_x, int val_y);

#endif /* __LCD_SPI_H */