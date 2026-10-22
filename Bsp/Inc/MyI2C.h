#ifndef __MYI2C_H__
#define __MYI2C_H__
#include "board.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include "string.h"

typedef struct Object_I2C MyI2C;                        // 前向声明
/* 方法类型：每个方法第一个参数是"自己"（self） */
typedef void (*I2C_Write)(MyI2C *self,uint8_t RegAddr, uint8_t *Data, uint8_t Count);
typedef void (*I2C_Read )(MyI2C *self,uint8_t RegAddr, uint8_t *Buffer, uint8_t Count);
// 按键对象结构体
struct Object_I2C
{
   uint32_t base;       // I2CA_BASE
   uint16_t slaveAddr;  // 7 位地址，如 OLED 0x3C
   // 函数指针：返回Key_State，参数是自身对象指针self
   I2C_Write   Write;
   I2C_Read    Read;
};

void MyI2C_Init(MyI2C *self, uint32_t handle, uint8_t DevAddr);
uint16_t I2C_WriteMulti(MyI2C *self, uint8_t RegAddr, uint8_t *Data, uint8_t Count);
void I2C_ReadMulti(MyI2C *self, uint8_t RegAddr, uint8_t *Buffer, uint8_t Count);

#endif
