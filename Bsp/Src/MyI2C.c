/*
 * I2C 驱动实现（Bsp 层）：轮询式主收发，全部等待都带超时。
 *
 * 为什么不用中断/DMA：OLED 刷屏的数据量很小（每帧几百字节），
 * 轮询实现足够快，而且不会因为中断优先级和 20 kHz 控制环打架。
 *
 * ⚠ 三条必须记住的约定：
 *   1. 每字节必须显式 I2C_setBitCount(I2C_BITCOUNT_8)，SysConfig 默认是 1 bit；
 *      漏设的现象是"能通信但内容全错"。
 *   2. 任何一次事务开始前都要等总线真正空闲（MyI2C_WaitBusIdle），
 *      否则新的 START 会被硬件直接忽略 —— 表现为偶发丢帧。
 *   3. 所有 while 等待都有 I2C_TIMEOUT_LOOPS 上限，最坏 20~40 ms 返回，
 *      保证从机掉线时不会死在驱动里。
 */

#include "MyI2C.h"

/* 轮询等待的超时上限(轮询次数，每次约 1us，即最坏约 20~40ms 返回，防止总线异常时死等) */
#define I2C_TIMEOUT_LOOPS   20000U

/* I2C 收发 FIFO 的深度，一"块"最多 16 字节 */
#define I2C_FIFO_DEPTH      16U


/**
 * @brief  初始化 MyI2C 句柄，绑定 I2C 基址与从机地址。
 * @note   只装配句柄，不做硬件初始化（外设由 SysConfig 生成）；
 *         底部注释掉的那几行是"完全手配"时的等价写法，放开即可脱离 SysConfig。
 * @param  self     MyI2C 句柄指针；为 NULL 时直接返回。
 * @param  handle   I2C 实例基址，如 I2CA_BASE。
 * @param  DevAddr  7 位从机地址（未左移，如 OLED 0x3C）。
 * @return 无。
 */
 void MyI2C_Init(MyI2C *self, uint32_t handle, uint8_t DevAddr)
 {
     if (self == NULL) { return; }
 
     /* 绑定 I2C 实例基址 */
     self->base = handle;
 
     /* 保存 7 位从机地址(driverlib 内部自动补 R/W 位) */
     self->slaveAddr = (uint16_t)DevAddr;
 
     
     /* ---- 可选：若不在 SysConfig 配置硬件，在此调用底层初始化 ----
     I2C_initMaster(self->base, DEVICE_SYSCLK_FREQ, 400000, I2C_DUTYCYCLE_33);
     I2C_setBitCount(self->base, I2C_BITCOUNT_8);//特别注意该项不要选成1bit了
     I2C_enableModule(self->base);
     ---------------------------------------------------------- */
 }
 
/**
 * @brief  向从机连续写多个字节：控制字（寄存器地址）在前，数据在后。
 * @note   走"主发送 + 非 REPEAT"，数据计数设为 Count + 1（把控制字也算进去），
 *         计满后硬件自动发 STOP；本函数返回时已等 STOP 发完，总线可直接复用。
 * @note   先 I2C_putData 再 I2C_sendStartCondition：FIFO 里先备好数据，
 *         启动后硬件自己搬，不会出现"START 之后 FIFO 还空着"的空拍。
 * @param  self     MyI2C 句柄指针。
 * @param  RegAddr  控制字 / 寄存器地址（OLED 命令 0x00、数据 0x40）。
 * @param  Data     待写数据缓冲区。
 * @param  Count    字节数，1 ~ 15（FIFO 只有 16 深，控制字占 1 个）。
 * @return 0 = 成功；1 = 参数非法（句柄/数据为空、Count 为 0 或 > 15）。
 */
uint16_t I2C_WriteMulti(MyI2C *self, uint8_t RegAddr, uint8_t *Data, uint8_t Count)
{
       uint16_t i;
        if (self == NULL || Data == NULL || Count == 0U || Count > 15U) return 1;
    
        while (I2C_isBusBusy(self->base)) { }                 /* 1. 等总线空闲 */
        I2C_setConfig(self->base, I2C_MASTER_SEND_MODE);      /* 2. 主发送，不开 REPEAT */
        I2C_setSlaveAddress(self->base, self->slaveAddr);
        I2C_setBitCount(self->base, I2C_BITCOUNT_8);          /*    ★ 8 bit/字节 */
        I2C_setDataCount(self->base, (uint16_t)(Count + 1U)); /* 3. 控制字 + 数据 */
    
        I2C_putData(self->base, RegAddr);                     /* 4. 先填 FIFO */
        for (i = 0U; i < Count; i++) I2C_putData(self->base, Data[i]);
    
        I2C_sendStartCondition(self->base);                   /* 5. 启动，计满自动 STOP */
        I2C_sendStopCondition(self->base);
        while (I2C_getStopConditionStatus(self->base)) { }     /* 6. 等 STOP 真正发完 */
        return 0;
}

/*==================== 读操作的内部等待函数(全部带超时) ====================*/

/**
 * @brief  等总线空闲（STP 真正发完、总线被释放）。
 * @note   每次事务开始前必须过一遍，否则新的 START 会被硬件忽略。
 * @param  base  I2C 模块基地址。
 * @return 0 = 总线已空闲；1 = 超时（约 20~40 ms）。
 */
static uint16_t MyI2C_WaitBusIdle(uint32_t base)
{
    uint16_t guard = 0U;

    while (I2C_isBusBusy(base))
    {
        if (++guard > I2C_TIMEOUT_LOOPS) { return 1U; }
        DEVICE_DELAY_US(1);
    }
    return 0U;
}

/**
 * @brief  等发送 FIFO 被硬件取空（地址字节已搬到移位寄存器发出去）。
 * @note   取空只能说明"发出去了"，从机是否应答还要另外查 I2C_STS_NO_ACK。
 * @param  base  I2C 模块基地址。
 * @return 0 = FIFO 已空；1 = 超时。
 */
static uint16_t MyI2C_WaitTxEmpty(uint32_t base)
{
    uint16_t guard = 0U;

    while (I2C_getTxFIFOStatus(base) != I2C_FIFO_TXEMPTY)
    {
        if (++guard > I2C_TIMEOUT_LOOPS) { return 1U; }
        DEVICE_DELAY_US(1);
    }
    return 0U;
}

/**
 * @brief  等接收 FIFO 里攒够 level 个字节。
 * @note   RX FIFO 只有 16 深，所以 level 最大取 16；
 *         读数据前必须先等够数，否则会把旧字节当成新数据取走。
 * @param  base   I2C 模块基地址。
 * @param  level  期望攒到的字节数，1 ~ 16。
 * @return 0 = 已够数；1 = 超时。
 */
static uint16_t MyI2C_WaitRxLevel(uint32_t base, uint16_t level)
{
    uint16_t guard = 0U;

    while ((uint16_t)I2C_getRxFIFOStatus(base) < level)
    {
        if (++guard > I2C_TIMEOUT_LOOPS) { return 1U; }
        DEVICE_DELAY_US(1);
    }
    return 0U;
}

/**
 * @brief  等 STOP 发完并且总线释放。
 * @note   是 MyI2C_WaitBusIdle() 的超时版组合：先等 STP 位落下，再等总线空闲，
 *         两段各自计时，任一段超时都返回 1。
 * @param  base  I2C 模块基地址。
 * @return 0 = 传输真正结束；1 = 超时。
 */
static uint16_t MyI2C_WaitTransferDone(uint32_t base)
{
    uint16_t guard = 0U;

    while (I2C_getStopConditionStatus(base))
    {
        if (++guard > I2C_TIMEOUT_LOOPS) { return 1U; }
        DEVICE_DELAY_US(1);
    }
    return MyI2C_WaitBusIdle(base);
}

/*==================== 读操作 ====================*/

/**
 * @brief  从 I2C 从机读一串数据：先写"寄存器地址/控制字"，再用重复起始把数据读回来
 * @param  self     MyI2C 句柄指针
 * @param  RegAddr  要读的寄存器地址/控制字(OLED 命令为 0x00，数据为 0x40)
 * @param  Buffer   读出的数据缓冲区
 * @param  Count    要读的字节数(1~255，超过 16 字节自动分块搬运)
 * @return 无(失败时 Buffer 内容无效，函数最坏约 20~40ms 内一定返回，不会死等)
 *
 * 时序照 C2000Ware 官方 i2cLib_FIFO_polling.c：
 *   I2C_TransmitSlaveAddress_ControlBytes() + I2C_MasterReceiver()，
 * 也就是：
 *   ① 等总线空闲，清掉接收 FIFO 里的残留字节；
 *   ② 主发送 + REPEAT 模式，先把寄存器地址塞进 FIFO 再 START，本段不发 STOP；
 *   ③ 等这个字节真的发完(并检查从机有没有应答)；
 *   ④ 切成主接收 + REPEAT，再发一次 START(重复起始)；
 *   ⑤ 边收边取：RX FIFO 只有 16 深，按 16 字节一块搬，剩下的等够数再搬；
 *   ⑥ 收够了发 STOP，等 STOP 发完、总线释放，最后清一次 NACK 标志。
 * 注意：接收段不像发送段那样设 dataCount，这是官方库的做法——
 *       接收靠"FIFO 里够不够数"来判断，收够了由软件发 STOP。
 */
void I2C_ReadMulti(MyI2C *self, uint8_t RegAddr, uint8_t *Buffer, uint8_t Count)
{
    uint16_t i, pos = 0U, left;
    uint16_t err = 0U;

    if ((self == NULL) || (Buffer == NULL) || (Count == 0U)) { return; }

    /* ---- ① 上一次事务必须真正结束，否则新的 START 会被硬件忽略 ---- */
    if (MyI2C_WaitBusIdle(self->base) != 0U) { return; }

    /* 清掉接收 FIFO 里可能残留的旧字节(上次异常中断时留下的) */
    while (I2C_getRxFIFOStatus(self->base) != I2C_FIFO_RXEMPTY)
    {
        (void)I2C_getData(self->base);
    }

    /* 每字节 8 bit —— 和写函数同一个坑，SysConfig 的 Bit Count 默认是 1 bit */
    I2C_setBitCount(self->base, I2C_BITCOUNT_8);
    I2C_setSlaveAddress(self->base, self->slaveAddr);

    /* ---- ② 阶段一：主发送，只把"寄存器地址/控制字"发出去 ----
       REPEAT 模式下这一段不发 STOP，紧接着用重复起始转成接收 */
    I2C_setConfig(self->base, I2C_MASTER_SEND_MODE | I2C_REPEAT_MODE);
    I2C_putData(self->base, RegAddr);          /* 先入 FIFO，再启动 */
    I2C_sendStartCondition(self->base);

    /* ---- ③ 等地址字节发完，顺便看从机有没有应答 ---- */
    if ((MyI2C_WaitTxEmpty(self->base) != 0U) ||
        ((I2C_getStatus(self->base) & I2C_STS_NO_ACK) != 0U))
    {
        /* 从机不应答/超时：补一个 STOP 收场，别把总线挂在半路 */
        I2C_sendStopCondition(self->base);
        (void)MyI2C_WaitTransferDone(self->base);
        I2C_clearStatus(self->base, I2C_STS_NO_ACK);
        return;
    }

    /* ---- ④ 阶段二：重复起始，转主接收 ---- */
    I2C_setConfig(self->base, I2C_MASTER_RECEIVE_MODE | I2C_REPEAT_MODE);
    I2C_sendStartCondition(self->base);

    /* ---- ⑤ 阶段三：先按 16 字节一整块搬，剩下的等够数再搬 ---- */
    while ((uint16_t)(Count - pos) >= I2C_FIFO_DEPTH)
    {
        if (MyI2C_WaitRxLevel(self->base, I2C_FIFO_DEPTH) != 0U) { err = 1U; break; }

        for (i = 0U; i < I2C_FIFO_DEPTH; i++)
        {
            Buffer[pos++] = (uint8_t)I2C_getData(self->base);
        }
    }

    left = (uint16_t)(Count - pos);
    if ((err == 0U) && (left > 0U))
    {
        if (MyI2C_WaitRxLevel(self->base, left) != 0U) { err = 1U; }
    }

    /* ---- ⑥ 收够了就发 STOP(剩下的字节已经在 FIFO 里，STOP 之后再取不会丢) ---- */
    I2C_sendStopCondition(self->base);

    if (err == 0U)
    {
        while (pos < Count)
        {
            Buffer[pos++] = (uint8_t)I2C_getData(self->base);
        }
    }

    (void)MyI2C_WaitTransferDone(self->base);
    I2C_clearStatus(self->base, I2C_STS_NO_ACK);
}
