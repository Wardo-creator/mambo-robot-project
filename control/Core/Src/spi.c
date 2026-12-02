#include "spi.h"

void MX_SPI1_Init(void)
{
    GPIO_InitTypeDef gpio = {0};

    __HAL_RCC_AFIO_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_SPI1_CLK_ENABLE();

    /* MAPR 的调试位读回不可靠。显式保留 SWD、关闭 JTAG，
       同时保留 TIM2 已配置的部分重映射。 */
    MODIFY_REG(AFIO->MAPR, AFIO_MAPR_SPI1_REMAP_Msk | AFIO_MAPR_SWJ_CFG_Msk,
               AFIO_MAPR_SPI1_REMAP | AFIO_MAPR_SWJ_CFG_JTAGDISABLE);

    gpio.Pin = GPIO_PIN_3 | GPIO_PIN_5;
    gpio.Mode = GPIO_MODE_AF_PP;
    gpio.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(GPIOB, &gpio);
    gpio.Pin = GPIO_PIN_4;
    gpio.Mode = GPIO_MODE_INPUT;
    gpio.Pull = GPIO_PULLUP;
    HAL_GPIO_Init(GPIOB, &gpio);

    /* 默认位值为双线全双工、8 位、MSB 优先、模式 0。
       SSM/SSI 让内部 NSS 保持高电平，外部 CSN 由 GPIO 控制。
       BR=011 表示 APB2 除以 16，当前输出 4.5 MHz。 */
    SPI1->CR2 = 0;
    SPI1->CR1 = SPI_CR1_MSTR | SPI_CR1_SSM | SPI_CR1_SSI |
                SPI_CR1_BR_1 | SPI_CR1_BR_0;
    SET_BIT(SPI1->CR1, SPI_CR1_SPE);
}

static HAL_StatusTypeDef WaitFlag(uint32_t mask, uint32_t value, uint32_t start)
{
    while ((SPI1->SR & mask) != value)
    {
        if ((uint32_t)(HAL_GetTick() - start) >= 2U)
            return HAL_TIMEOUT;
    }
    return HAL_OK;
}

HAL_StatusTypeDef SPI1_Exchange(const uint8_t *tx, uint8_t *rx, uint8_t length)
{
    uint32_t start = HAL_GetTick();

    for (uint8_t i = 0; i < length; ++i)
    {
        if (WaitFlag(SPI_SR_TXE, SPI_SR_TXE, start) != HAL_OK)
            return HAL_TIMEOUT;
        SPI1->DR = tx[i];
        if (WaitFlag(SPI_SR_RXNE, SPI_SR_RXNE, start) != HAL_OK)
            return HAL_TIMEOUT;
        rx[i] = (uint8_t)SPI1->DR;
    }

    /* 最后一位离开总线后，上层才可释放 CSN。 */
    return WaitFlag(SPI_SR_BSY, 0U, start);
}
