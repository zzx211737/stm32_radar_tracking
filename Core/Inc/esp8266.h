#ifndef __ESP8266_H
#define __ESP8266_H

#include "stm32f4xx_hal.h"

/* º¯ÊýÉùÃ÷ */
void ESP8266_Init(void);
void ESP8266_Send_Telemetry(float temp, int16_t x, int16_t y, uint8_t is_alarm);
void ESP8266_Start_Rx(void);

#endif /* __ESP8266_H */