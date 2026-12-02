#ifndef MAMBO_SPI_H
#define MAMBO_SPI_H

#include "main.h"

void MX_SPI1_Init(void);
/* 主循环专用。一次全双工交换共享 2 ms 超时，调用方负责片选。 */
HAL_StatusTypeDef SPI1_Exchange(const uint8_t *tx, uint8_t *rx, uint8_t length);

#endif
