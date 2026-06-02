#include "mlx90614.h"
#include "i2c.h"  // 包含 CubeMX 生成的 I2C 头文件

extern I2C_HandleTypeDef hi2c1; // 引入全局 I2C1 句柄

/**
 * @brief  读取 MLX90614 目标温度
 * @return 温度值 (摄氏度)，若读取失败返回 -99.9
 */
float MLX90614_Read_ObjectTemp(void) {
    uint8_t buffer[3]; 
    uint16_t temp_raw;
    float temp_celsius;

    /*
     * HAL_I2C_Mem_Read 非常适合读取这种带寄存器地址的器件。
     * buffer[0] 为数据的低 8 位 (LSB)
     * buffer[1] 为数据的高 8 位 (MSB)
     * buffer[2] 为 PEC 校验码 (这里我们只读取，暂不严格校验)
     */
    HAL_StatusTypeDef status = HAL_I2C_Mem_Read(&hi2c1, MLX90614_I2C_ADDR, MLX90614_TOBJ1, I2C_MEMADD_SIZE_8BIT, buffer, 3, 100);

    if (status == HAL_OK) {
        // 组合 16 位原始数据
        temp_raw = (buffer[1] << 8) | buffer[0];
        
        // 官方数据手册公式：Kelvin = RAW * 0.02
        // 转换为摄氏度公式：Celsius = Kelvin - 273.15
        temp_celsius = (temp_raw * 0.02f) - 273.15f;
        
        return temp_celsius;
    }

    // 通信失败时的错误代码
    return -99.9f; 
}