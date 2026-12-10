/*
 * I2C 驱动（Bsp 层）：句柄 + 函数指针的"面向对象"写法，专供 OLED 等寄存器型从机。
 *
 * 定位：只做"基地址 + 从机地址"的封装与读写流程，不含具体器件协议；
 *       OLED 的 0x00/0x40 控制字由调用方自己传进来。
 * 提供什么：MyI2C_Init() 装配句柄，句柄里的 Write / Read 两个函数指针
 *           分别指向 I2C_WriteMulti() / I2C_ReadMulti()，上层只认句柄。
 *
 * ⚠ 两条必须记住的约定：
 *   1. 从机地址是 **7 位、未左移**（如 OLED 的 0x3C），R/W 位由 driverlib 自己补；
 *      传成 0x78 会直接 NACK。
 *   2. 每字节 8 bit 是必须显式设的（I2C_setBitCount），SysConfig 默认给的是 1 bit，
 *      漏设会表现为"能发但数据全错"。
 */

#ifndef __MYI2C_H__
#define __MYI2C_H__

#include "board.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include "string.h"

typedef struct Object_I2C MyI2C;                        /* 前向声明 */

/* 方法类型：每个方法第一个参数是"自己"（self） */
typedef void (*I2C_Write)(MyI2C *self,uint8_t RegAddr, uint8_t *Data, uint8_t Count);
typedef void (*I2C_Read )(MyI2C *self,uint8_t RegAddr, uint8_t *Buffer, uint8_t Count);

/**
 * @brief  I2C 对象：一个实例对应一条总线上的一个从机。
 * @note   base + slaveAddr 决定"往哪发"，Write / Read 决定"怎么发"；
 *         两个函数指针在 MyI2C_Init() 里绑定，之后上层只传句柄，不再关心实现。
 */
struct Object_I2C
{
   uint32_t base;       /* I2C 模块基地址，如 I2CA_BASE */
   uint16_t slaveAddr;  /* 7 位从机地址（未左移），如 OLED 0x3C */
   /* 函数指针：第一个参数是自身对象指针 self */
   I2C_Write   Write;
   I2C_Read    Read;
};

/**
 * @brief  装配一个 I2C 句柄：绑定模块基址与从机地址，并挂上读写方法。
 * @note   本工程外设由 SysConfig 初始化，所以这里**不碰硬件**；
 *         如果要自己做底层初始化，把实现里注释掉的那几行放开即可。
 * @param  self     MyI2C 句柄指针；为 NULL 时直接返回。
 * @param  handle   I2C 模块基地址（I2CA_BASE 等）。
 * @param  DevAddr  7 位从机地址，未左移（如 0x3C）。
 * @return 无。
 */
void MyI2C_Init(MyI2C *self, uint32_t handle, uint8_t DevAddr);

/**
 * @brief  向从机的指定寄存器连续写多个字节（寄存器地址 + 数据一次发完）。
 * @note   走"主发送 + 非 REPEAT"，数据计满后由硬件自动发 STOP；
 *         函数返回时 STOP 已经发完，总线可被下一次事务直接使用。
 * @param  self     MyI2C 句柄指针。
 * @param  RegAddr  寄存器地址 / 控制字（OLED 命令 0x00、数据 0x40）。
 * @param  Data     待写数据缓冲区。
 * @param  Count    字节数，1 ~ 15（本函数一次最多 15 字节）。
 * @return 0 = 成功；1 = 参数非法（句柄/数据为空、Count 为 0 或 > 15）。
 */
uint16_t I2C_WriteMulti(MyI2C *self, uint8_t RegAddr, uint8_t *Data, uint8_t Count);

/**
 * @brief  从从机的指定寄存器连续读多个字节（先写控制字，再用重复起始读回）。
 * @note   读流程照 C2000Ware 官方 i2cLib_FIFO_polling.c：发送段不开 STOP，
 *         用重复起始切到接收；接收靠"RX FIFO 够不够数"判断，收够了由软件发 STOP。
 * @note   所有等待都带超时（约 20~40 ms 必返回），总线异常时 Buffer 内容无效，
 *         但函数一定返回，不会把主循环卡死。
 * @param  self     MyI2C 句柄指针。
 * @param  RegAddr  要读的寄存器地址 / 控制字（OLED 命令 0x00、数据 0x40）。
 * @param  Buffer   读出的数据缓冲区，长度必须 ≥ Count。
 * @param  Count    要读的字节数，1 ~ 255，超过 16 字节自动按 16 字节分块搬运。
 * @return 无。
 */
void I2C_ReadMulti(MyI2C *self, uint8_t RegAddr, uint8_t *Buffer, uint8_t Count);

#endif
