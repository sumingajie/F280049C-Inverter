/*
 * SCI 串口驱动（Bsp 层）：句柄 + 函数指针，一轮对话式收发。
 *
 * 定位：只做"发一串、收一串"和错误自恢复，不含任何帧解析；
 *       帧头/校验由上层（或 ISR 里的判断）自己处理。
 * 工作模式：MYSCI_MODE_HW_BLOCK（纯轮询）/ HW_IT（中断收、阻塞发，本工程默认）/
 *           HW_FIFO（FIFO 达阈值中断收、阻塞发）。改 MYSCI_MODE_SEL 三选一。
 *
 * ⚠ 三条必须记住的约定：
 *   1. rx_buf 是中断写、主循环读的共享缓冲，长度固定 MYSCI_RX_BUF_LEN，
 *      所以 Count 必须保证不越界，否则会直接踩到后面的函数指针。
 *   2. 接收中断里是"按 Count 个字节直接读 FIFO"，不做超时，
 *      波特率调高或中断被长阻塞时可能读到无效值 —— 现在的用法是靠帧头 0x55 过滤。
 *   3. handle 存的是 SCI 模块基地址（uint32_t 强转），不是指针目标；
 *      传给 driverlib 时要再转回 uint32_t。
 */

#ifndef __MYSCI_H
#define __MYSCI_H

#include "board.h"
#include "string.h"
/*==================== SCI 工作模式宏定义 ====================*/
#define MYSCI_MODE_HW_BLOCK        0U      //硬件阻塞收发（轮询，不开中断不开DMA）
#define MYSCI_MODE_HW_IT           1U      //硬件中断接收，阻塞发送
#define MYSCI_MODE_HW_FIFO         2U      //硬件FIFO中断接收，阻塞发送
/* 模式选择，改这里三选一即可 */
#define MYSCI_MODE_SEL             MYSCI_MODE_HW_IT

/* DMA/中断接收缓冲区长度，建议 2 的幂次（16/32/64/128...）方便环形操作 */
#define MYSCI_RX_BUF_LEN           128U

/* 前向声明 */
typedef struct Object_SCI MySCI;

/* 方法类型：每个方法第一个参数是"自己"（self） */
typedef void (*SCI_Write)(MySCI *self, uint8_t *Data, uint16_t Count);
typedef void (*SCI_Read )(MySCI *self, uint16_t Count);

/**
 * @brief  SCI 对象：一个实例对应一个串口。
 * @note   handle 里存的是 SCI 模块基地址（SCIA_BASE 一类）；
 *         Write / Read 在 MySCI_Init() 里绑定，上层只传句柄。
 */
struct Object_SCI
{
    void        *handle;        /* SCI 模块基地址（以 void* 存放，用前转回 uint32_t） */
    volatile uint8_t  rx_buf[MYSCI_RX_BUF_LEN];   /* 接收缓冲：中断写、主循环读 */
    /* 函数指针 */
    SCI_Write   Write;
    SCI_Read    Read;
};

/**
 * @brief  装配并启动一个 SCI 句柄。
 * @note   内部清空 rx_buf、开 RXRDY/BRKDT 中断，并绑定读写方法；
 *         外设本身（波特率、引脚）由 SysConfig 配好，本函数不碰。
 * @param  self     MySCI 句柄指针，通常传 &SCI0。
 * @param  handle   SCI 模块基地址（SCIA_BASE 等）。
 * @return 无。
 */
void MySCI_Init(MySCI *self, void *handle);

/**
 * @brief  检查接收状态寄存器，出现奇偶/溢出/帧错误/一般错误时软件复位 SCI。
 * @note   复位会重同步收发器，错误计数与状态一起清掉；
 *         建议在主循环里周期调用（例如 10~100 ms 一次），不要放进高速中断。
 * @param  self  MySCI 句柄指针。
 * @return 无。
 */
void MySCI_Check_Error(MySCI *self);

extern MySCI SCI0;
#endif
