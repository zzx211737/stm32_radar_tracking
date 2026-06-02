#ifndef __LCD_FONTS_H
#define __LCD_FONTS_H

#include <stdint.h>

/* 字体结构体定义 */
typedef struct _tFont {    
  const uint8_t *table; /* 指向字模数组的指针 */
  uint16_t Width;       /* 字符宽度 */
  uint16_t Height;      /* 字符高度 */
} sFONT;

/* 声明外部字体变量，供 lcd_spi.c 调用 */

extern sFONT ASCII_Font1608;

#endif /* __LCD_FONTS_H */