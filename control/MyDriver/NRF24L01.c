#include "NRF24L01.h"
#include "spi.h"
#include <string.h>

enum {
    REG_CONFIG = 0x00, REG_EN_AA, REG_EN_RXADDR, REG_SETUP_AW,
    REG_SETUP_RETR, REG_RF_CH, REG_RF_SETUP, REG_STATUS,
    REG_RX_ADDR_P0 = 0x0A, REG_TX_ADDR = 0x10, REG_RX_PW_P0,
    REG_FIFO_STATUS = 0x17, REG_DYNPD = 0x1C, REG_FEATURE,
    CMD_WRITE_REG = 0x20, CMD_READ_PAYLOAD = 0x61,
    CMD_WRITE_PAYLOAD = 0xA0, CMD_FLUSH_TX = 0xE1, CMD_FLUSH_RX = 0xE2,
    FLAG_RX_DR = 0x40, FLAG_TX_DS = 0x20, FLAG_MAX_RT = 0x10,
    FLAG_RX_EMPTY = 0x01, CONFIG_PWR_UP = 0x02, CONFIG_PRX = 0x01
};

volatile HAL_StatusTypeDef NRF24_InitResult = HAL_BUSY;
volatile uint32_t NRF24_RxCount;
volatile uint32_t NRF24_RxBadLength;
volatile uint8_t NRF24_LastRx;
volatile uint8_t NRF24_Online;
static uint8_t txPending;
static uint32_t txStartedAt;

static void SetCE(GPIO_PinState state)
{
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_7, state);
}

/* 命令与数据在同一片选周期内发出。任何 SPI 超时都释放片选并关闭射频，
   使后续主循环跳过故障模块，语音接收仍可运行。 */
static HAL_StatusTypeDef Transfer(uint8_t command, const uint8_t *out,
                                  uint8_t *in, uint8_t size)
{
    uint8_t tx[1U + NRF24_PAYLOAD_SIZE] = {command};
    uint8_t rx[sizeof(tx)];
    HAL_StatusTypeDef result;

    if (out != NULL)
        memcpy(&tx[1], out, size);
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_6, GPIO_PIN_RESET);
    result = SPI1_Exchange(tx, rx, (uint8_t)(size + 1U));
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_6, GPIO_PIN_SET);
    if (result != HAL_OK)
    {
        SetCE(GPIO_PIN_RESET);
        NRF24_Online = 0U;
        txPending = 0U;
        return result;
    }
    if (in != NULL)
        memcpy(in, &rx[1], size);
    return HAL_OK;
}

HAL_StatusTypeDef NRF24_ReadRegister(uint8_t reg, uint8_t *value)
{
    return Transfer(reg & 0x1FU, NULL, value, 1U);
}

HAL_StatusTypeDef NRF24_WriteRegister(uint8_t reg, uint8_t value)
{
    return Transfer(CMD_WRITE_REG | (reg & 0x1FU), &value, NULL, 1U);
}

static HAL_StatusTypeDef SetMode(uint8_t receive)
{
    HAL_StatusTypeDef result;

    SetCE(GPIO_PIN_RESET);
    result = NRF24_WriteRegister(REG_CONFIG, NRF24_CRC_CONFIG | CONFIG_PWR_UP |
                                             (receive ? CONFIG_PRX : 0U));
    if (result == HAL_OK && receive)
        SetCE(GPIO_PIN_SET);
    return result;
}

HAL_StatusTypeDef NRF24_Init(void)
{
    static const uint8_t address[] = NRF24_ADDRESS_BYTES;
    static const uint8_t settings[][2] = {
        {REG_CONFIG, NRF24_CRC_CONFIG}, {REG_EN_AA, NRF24_PIPE0},
        {REG_EN_RXADDR, NRF24_PIPE0}, {REG_SETUP_AW, NRF24_ADDRESS_SIZE - 2U},
        {REG_SETUP_RETR, NRF24_RETRY_SETUP}, {REG_RF_CH, NRF24_CHANNEL},
        {REG_RF_SETUP, NRF24_RF_SETUP}, {REG_RX_PW_P0, NRF24_PAYLOAD_SIZE},
        {REG_DYNPD, 0U}, {REG_FEATURE, 0U},
        {REG_STATUS, FLAG_RX_DR | FLAG_TX_DS | FLAG_MAX_RT}
    };
    uint8_t readback[NRF24_ADDRESS_SIZE];

    /* 启动时在开机画面之后调用，模块的上电复位时间已经过。 */
    NRF24_Online = 0U;
    NRF24_InitResult = HAL_ERROR;
    txPending = 0U;
    SetCE(GPIO_PIN_RESET);
    for (uint8_t i = 0; i < sizeof(settings) / sizeof(settings[0]); ++i)
    {
        if (NRF24_WriteRegister(settings[i][0], settings[i][1]) != HAL_OK)
            return NRF24_InitResult;
    }

    /* 写入并读回五字节地址检测模块，浮空 MISO 的全 0 或全 1 均不能通过。
       两个地址一致，使本机将来作为发送端时也能在 Pipe 0 接收自动应答。 */
    if (Transfer(CMD_WRITE_REG | REG_RX_ADDR_P0, address, NULL, sizeof(address)) != HAL_OK ||
        Transfer(REG_RX_ADDR_P0, NULL, readback, sizeof(readback)) != HAL_OK ||
        memcmp(address, readback, sizeof(address)) != 0 ||
        Transfer(CMD_WRITE_REG | REG_TX_ADDR, address, NULL, sizeof(address)) != HAL_OK ||
        Transfer(CMD_FLUSH_RX, NULL, NULL, 0U) != HAL_OK ||
        Transfer(CMD_FLUSH_TX, NULL, NULL, 0U) != HAL_OK ||
        SetMode(0U) != HAL_OK)
        return NRF24_InitResult;

    /* 仅在初始化时等待晶振从掉电进入待机，循环收发不调用 HAL_Delay。 */
    HAL_Delay(5);
    if (SetMode(1U) != HAL_OK)
        return NRF24_InitResult;
    NRF24_Online = 1U;
    NRF24_InitResult = HAL_OK;
    return HAL_OK;
}

HAL_StatusTypeDef NRF24_ReceiveFrame(uint8_t payload[NRF24_PAYLOAD_SIZE])
{
    uint8_t fifo;
    if (!NRF24_Online)
        return HAL_ERROR;
    if (txPending)
        return HAL_BUSY;
    if (NRF24_ReadRegister(REG_FIFO_STATUS, &fifo) != HAL_OK)
        return HAL_TIMEOUT;
    if (fifo & FLAG_RX_EMPTY)
        return HAL_BUSY;

    /* 以 FIFO 是否有数据为准，避免清 RX_DR 与新包到达同时发生时漏读。
       每次只弹出一个负载，主循环限制每轮处理的包数。 */
    if (NRF24_WriteRegister(REG_STATUS, FLAG_RX_DR) != HAL_OK ||
        Transfer(CMD_READ_PAYLOAD, NULL, payload, NRF24_PAYLOAD_SIZE) != HAL_OK)
        return HAL_TIMEOUT;
    return HAL_OK;
}

HAL_StatusTypeDef NRF24_Receive(uint8_t *value)
{
    uint8_t payload[NRF24_PAYLOAD_SIZE];
    HAL_StatusTypeDef result = NRF24_ReceiveFrame(payload);
    if (result != HAL_OK)
        return result;

    /* 无线串口模块把串口字节装入定长包。只接受长度为 1 的包，
       避免把长度字段、填充字节或追加的换行当成动作。 */
    if (payload[0] != NRF24_COMMAND_SIZE)
    {
        ++NRF24_RxBadLength;
        return HAL_ERROR;
    }
    *value = payload[1];
    NRF24_LastRx = *value;
    NRF24_RxCount++;
    return HAL_OK;
}

HAL_StatusTypeDef NRF24_StartTransmit(uint8_t value)
{
    /* 发送也使用相同的透传格式，剩余字节补零。 */
    const uint8_t payload[NRF24_PAYLOAD_SIZE] = {NRF24_COMMAND_SIZE, value};
    return NRF24_StartTransmitFrame(payload);
}

HAL_StatusTypeDef NRF24_StartTransmitFrame(const uint8_t payload[NRF24_PAYLOAD_SIZE])
{
    if (!NRF24_Online)
        return HAL_ERROR;
    if (txPending)
        return HAL_BUSY;

    if (SetMode(0U) != HAL_OK ||
        NRF24_WriteRegister(REG_STATUS, FLAG_TX_DS | FLAG_MAX_RT) != HAL_OK ||
        Transfer(CMD_FLUSH_TX, NULL, NULL, 0U) != HAL_OK ||
        Transfer(CMD_WRITE_PAYLOAD, payload, NULL, NRF24_PAYLOAD_SIZE) != HAL_OK)
        return HAL_TIMEOUT;

    /* 提交单包后抬高 CE，下一次应在至少 1 ms 后由轮询函数拉低。
       发送与自动重发由芯片完成，主循环不等待射频结果。 */
    SetCE(GPIO_PIN_SET);
    txStartedAt = HAL_GetTick();
    txPending = 1U;
    return HAL_OK;
}

HAL_StatusTypeDef NRF24_PollTransmit(void)
{
    uint8_t status;
    HAL_StatusTypeDef result;
    uint32_t elapsed = HAL_GetTick() - txStartedAt;

    if (!txPending)
        return HAL_ERROR;
    if (elapsed < 2U)
        return HAL_BUSY;

    SetCE(GPIO_PIN_RESET);
    if (NRF24_ReadRegister(REG_STATUS, &status) != HAL_OK)
        return HAL_TIMEOUT;
    if (status & FLAG_TX_DS)
        result = HAL_OK;
    else if (status & FLAG_MAX_RT)
        result = HAL_ERROR;
    else if (elapsed >= 20U)
        result = HAL_TIMEOUT;
    else
        return HAL_BUSY;

    txPending = 0U;
    if (NRF24_WriteRegister(REG_STATUS, FLAG_TX_DS | FLAG_MAX_RT) != HAL_OK ||
        (result != HAL_OK && Transfer(CMD_FLUSH_TX, NULL, NULL, 0U) != HAL_OK) ||
        SetMode(1U) != HAL_OK)
        return HAL_TIMEOUT;
    return result;
}
