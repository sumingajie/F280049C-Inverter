/*
 * DAC 驱动（Bsp 层）：把 12 bit 数字量写到片上 DAC1 / DAC2，用来观测内部变量。
 *
 * 定位：纯"示波器通道"——只做限幅后写影子寄存器，不参与任何控制；
 *       本工程在 DCAC 的中断里把 sin_val / QPR_Out 等中间量送给 DAC 便于上示波器。
 *
 * ⚠ 一条使用约定：
 *   写的是 12 bit 满量程（0 ~ 4095），不是电压；DAC 输出范围由板上的参考电压决定，
 *   想按电压思考时自己乘 Vref/4096 换算。
 */

#ifndef __MYDAC_H__
#define __MYDAC_H__

#include "board.h"

/**
 * @brief  向指定 DAC 写入 12 bit 数字量。
 * @note   内部钳位到 4095，超过就按满量程输出；写的是影子寄存器，下一 SYSCLK 生效。
 * @param  MyDAC_Base  DAC 模块基地址，DAC1_BASE / DAC2_BASE。
 * @param  value       数字量，0 ~ 4095，超界按 4095 处理。
 * @return 无。
 */
void MyDAC_SetValue(uint32_t MyDAC_Base, uint16_t value);

/**
 * @brief  DAC 自检：两路各写一个固定中点值（1500 / 2500）。
 * @note   仅用于上电后确认"示波器通道通了"，正常运行时不要调，会把观测值覆盖掉。
 * @return 无。
 */
void MyDAC_Test(void);

#endif
