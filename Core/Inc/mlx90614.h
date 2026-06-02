#ifndef __MLX90614_H
#define __MLX90614_H

#include "stm32f4xx_hal.h"

/* 
 * MLX90614 默认 I2C 地址是 0x5A。
 * 在 HAL 库中，I2C 地址必须包含最低位的读写位，
 * 所以需要将 0x5A 左移 1 位，变成 0xB4。
 */
#define MLX90614_I2C_ADDR   (0x5A << 1)

/* 常用寄存器地址 */
#define MLX90614_TA         0x06  // 环境温度 (Ta)
#define MLX90614_TOBJ1      0x07  // 目标物体温度 (To1)

/* 函数声明 */
float MLX90614_Read_ObjectTemp(void);

#endif /* __MLX90614_H */