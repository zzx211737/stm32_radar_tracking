#include "lcd_spi.h"
#include "spi.h"       
#include <string.h>
#include <stdio.h>

extern SPI_HandleTypeDef hspi3;

/* 常用颜色宏定义 */
#define WHITE 0xFFFF
#define BLACK 0x0000
#define RED   0xF800  // 添加红色宏定义

/* 新增：用于记忆当前屏幕背景色的变量 */
static uint16_t CurrentBackColor = BLACK;

/* 底层指令函数 */
static void SPI_LCD_WriteCmd(uint8_t cmd) {
    LCD_CS_LOW();
    LCD_DC_CMD();
    HAL_SPI_Transmit(&hspi3, &cmd, 1, 100);
    LCD_CS_HIGH();
}

static void SPI_LCD_WriteData(uint8_t data) {
    LCD_CS_LOW();
    LCD_DC_DATA();
    HAL_SPI_Transmit(&hspi3, &data, 1, 100);
    LCD_CS_HIGH();
}

/* 假设你的屏幕是 240x240，ST7789 驱动常见偏移量是 X=0, Y=80 或 X=0, Y=0 */
/* 如果你的画面不在正中间，或者边缘有噪点，修改这两个值 */
#define X_OFFSET 0
#define Y_OFFSET 0  // <--- 这里的 80 是消除 240x240 屏幕底部噪点的关键！

static void LCD_SetWindow(uint16_t xStart, uint16_t yStart, uint16_t xEnd, uint16_t yEnd) {
    // 加上偏移量
    xStart += X_OFFSET;
    xEnd   += X_OFFSET;
    yStart += Y_OFFSET;
    yEnd   += Y_OFFSET;

    SPI_LCD_WriteCmd(0x2A);
    SPI_LCD_WriteData(xStart >> 8);  SPI_LCD_WriteData(xStart & 0xFF);
    SPI_LCD_WriteData(xEnd >> 8);    SPI_LCD_WriteData(xEnd & 0xFF);

    SPI_LCD_WriteCmd(0x2B);
    SPI_LCD_WriteData(yStart >> 8);  SPI_LCD_WriteData(yStart & 0xFF);
    SPI_LCD_WriteData(yEnd >> 8);    SPI_LCD_WriteData(yEnd & 0xFF);

    SPI_LCD_WriteCmd(0x2C);
}

void SPI_LCD_Init(void) {
    LCD_BL_ON();
    
    SPI_LCD_WriteCmd(0x11); // 退出睡眠模式
    HAL_Delay(120);
    
    // 1. 设置扫描方向 (解决镜像)
    SPI_LCD_WriteCmd(0x36); 
    SPI_LCD_WriteData(0x00); // 如果之前你改成了 0x40 解决了镜像，这里保留你的 0x40
    
    // ==========================================
    // 2. 新增：强制设置屏幕为 16位 RGB565 颜色格式！(解决彩色噪点)
    // ==========================================
    SPI_LCD_WriteCmd(0x3A); 
    SPI_LCD_WriteData(0x55); 
    
    // 3. 颜色反转设定
    SPI_LCD_WriteCmd(0x21); // 如果加上这句背景是黑的，字是白的，就用 0x21。如果反了，改成 0x20
    
    SPI_LCD_WriteCmd(0x29); // 开启显示
}

void LCD_Clear(uint16_t color) {
    uint16_t i, j;
    LCD_SetWindow(0, 0, LCD_WIDTH - 1, LCD_HEIGHT - 1);
    
    LCD_CS_LOW();
    LCD_DC_DATA();
    
    uint8_t data[2] = {color >> 8, color & 0xFF};
    for(i = 0; i < LCD_HEIGHT; i++) {
        for(j = 0; j < LCD_WIDTH; j++) {
            HAL_SPI_Transmit(&hspi3, data, 2, 10); 
        }
    }
    LCD_CS_HIGH();
}

static void LCD_DrawChar(uint16_t x, uint16_t y, char c) {
    if(c < ' ' || c > '~') return; 
    
    uint32_t offset = (c - ' ') * 16; 
    const uint8_t *ptr = &ASCII_Font1608.table[offset];
    
    uint8_t color_data[2];
    uint16_t PointColor = WHITE; // 字还是白色的
    // 这里不再固定使用 BLACK，而是使用全局变量
    
    LCD_SetWindow(x, y, x + 8 - 1, y + 16 - 1);
    LCD_CS_LOW();
    LCD_DC_DATA();
    
    for (int i = 0; i < 16; i++) {
        uint8_t temp = ptr[i]; 
        for (int j = 0; j < 8; j++) {
            if (temp & (0x01<<j)) { // 注意：如果之前你改成了0x01<<j解决了镜像，请保留你的改法！
                color_data[0] = PointColor >> 8;
                color_data[1] = PointColor & 0xFF;
            } else {
                // 重点：背景像素使用 CurrentBackColor
                color_data[0] = CurrentBackColor >> 8;
                color_data[1] = CurrentBackColor & 0xFF;
            }
            HAL_SPI_Transmit(&hspi3, color_data, 2, 10);
        }
    }
    LCD_CS_HIGH();
}

/* 显示字符串 (直接调用1608字体的参数) */
void LCD_DisplayString(uint16_t x, uint16_t y, char *p) {
    uint16_t ref_x = x;
    while (*p != '\0') {
        if ((ref_x + 8) > LCD_WIDTH) { // 宽固定8
            ref_x = x;
            y += 16; // 高固定16
        }
        LCD_DrawChar(ref_x, y, *p);
        ref_x += 8;
        p++;
    }
}

void LCD_Display_Center_AppInfo(float temperature, int val_x, int val_y) {
    char buffer[64];
    uint16_t start_x, start_y;
    
    // ==========================================
    // 报警核心逻辑：判断目标背景色
    // ==========================================
    uint16_t target_bg = (temperature > 37.5f) ? RED : BLACK;
    
    // 如果目标背景色和当前屏幕实际颜色不一样，说明状态发生切换
    if (target_bg != CurrentBackColor) {
        CurrentBackColor = target_bg; // 更新记忆状态
        LCD_Clear(CurrentBackColor);  // 执行一次全屏清屏（刷成红色或黑色）
    }
    // ==========================================

    start_y = (LCD_HEIGHT - 64) / 2;

    /* 第一行 */
    sprintf(buffer, "temperature:%.1f", temperature);
    start_x = (LCD_WIDTH - (strlen(buffer) * 8)) / 2;
    LCD_DisplayString(start_x, start_y, buffer);
    
    /* 第二行 */
    if (temperature > 37.5f) {
        sprintf(buffer, "state:abnormal");
    } else {
        sprintf(buffer, "state:normal");
    }
    start_x = (LCD_WIDTH - (strlen(buffer) * 8)) / 2;
    LCD_DisplayString(start_x, start_y + 16, buffer); 
    
    /* 第三行 */
    sprintf(buffer, "x:%d", val_x);
    start_x = (LCD_WIDTH - (strlen(buffer) * 8)) / 2;
    LCD_DisplayString(start_x, start_y + 32, buffer); 
    
    /* 第四行 */
    sprintf(buffer, "y:%d", val_y);
    start_x = (LCD_WIDTH - (strlen(buffer) * 8)) / 2;
    LCD_DisplayString(start_x, start_y + 48, buffer); 
}