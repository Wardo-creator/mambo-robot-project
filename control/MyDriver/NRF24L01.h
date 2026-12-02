#ifndef MAMBO_NRF24L01_H
#define MAMBO_NRF24L01_H

#include "main.h"

/* 发送端须采用相同的频道、地址、速率、负载宽度和 CRC。
   地址数组按 SPI 寄存器的写入顺序排列。 */
#define NRF24_CHANNEL          40U
#define NRF24_ADDRESS_SIZE     5U
#define NRF24_ADDRESS_BYTES    {0xD3, 0xA7, 0xB6, 0xC9, 0x35}
/* USB 无线串口固定发送 32 字节，第 0 字节是有效长度。
   机器狗每包只接收一条动作命令，命令位于第 1 字节。 */
#define NRF24_PAYLOAD_SIZE     32U
#define NRF24_COMMAND_SIZE     1U
#define NRF24_RF_SETUP         0x06U  /* 1 Mbps，0 dBm */
#define NRF24_RETRY_SETUP      0x15U  /* 500 微秒，最多重发 5 次 */
#define NRF24_PIPE0            0x01U
#define NRF24_CRC_CONFIG       0x0CU  /* 使能两字节 CRC */

extern volatile HAL_StatusTypeDef NRF24_InitResult;
extern volatile uint32_t NRF24_RxCount;
extern volatile uint32_t NRF24_RxBadLength;
extern volatile uint8_t NRF24_LastRx;
extern volatile uint8_t NRF24_Online;

HAL_StatusTypeDef NRF24_Init(void);
HAL_StatusTypeDef NRF24_ReadRegister(uint8_t reg, uint8_t *value);
HAL_StatusTypeDef NRF24_WriteRegister(uint8_t reg, uint8_t value);
/* 主循环调用。空 FIFO 返回 HAL_BUSY，非单命令包被丢弃并返回 HAL_ERROR。 */
HAL_StatusTypeDef NRF24_Receive(uint8_t *value);
HAL_StatusTypeDef NRF24_StartTransmit(uint8_t value);
/* 轮询发送结果。完成、重发耗尽或超时后自动回到接收模式。 */
HAL_StatusTypeDef NRF24_PollTransmit(void);

/* 回显测试接口，完整读写长度前缀和负载共 32 字节。 */
HAL_StatusTypeDef NRF24_ReceiveFrame(uint8_t payload[NRF24_PAYLOAD_SIZE]);
HAL_StatusTypeDef NRF24_StartTransmitFrame(const uint8_t payload[NRF24_PAYLOAD_SIZE]);

#endif
