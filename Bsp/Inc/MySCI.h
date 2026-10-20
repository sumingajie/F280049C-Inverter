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

/* SCI 对象结构体 */
struct Object_SCI
{
    void        *handle;        /* SCI句柄：SCI_HandleTypeDef* */
    volatile uint8_t  rx_buf[MYSCI_RX_BUF_LEN];
    /* 函数指针 */
    SCI_Write   Write;
    SCI_Read    Read;
};
void MySCI_Init(MySCI *self, void *handle);
void MySCI_Check_Error(MySCI *self);

extern MySCI SCI0;
#endif
