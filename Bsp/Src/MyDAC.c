/*
 * DAC 驱动实现（Bsp 层）：12 bit 限幅 + 影子寄存器写入。
 *
 * 为什么不用 DAC_setShadowValue 的返回值：driverlib 这条接口是 void，
 * 能出错的地方只有"数字量超界"，所以在进入库函数之前就钳好。
 */

#include "MyDAC.h"


/**
 * @brief  向指定 DAC 写入 12 bit 数字量。
 * @note   先钳到 4095 再写，避免超过满量程后在输出端被硬件截断、看不出是软件给大了。
 *         可以在控制中断里调用：只有一次比较和一次寄存器写。
 * @param  DAC_Base  DAC 模块基地址，DAC1_BASE / DAC2_BASE。
 * @param  value     数字量，0 ~ 4095，超界按 4095 处理。
 * @return 无。
 */
void MyDAC_SetValue(uint32_t DAC_Base, uint16_t value)
{
    if(value > 4095U)
    {
      value = 4095U;
    }
    DAC_setShadowValue(DAC_Base, value);
}

/**
 * @brief  DAC 自检：DAC1 写 1500、DAC2 写 2500。
 * @note   两个值都落在中点附近，示波器上应看到两条稳定的直流电平；
 *         看不到就先查 DAC 模块有没有使能、引脚有没有配成 DAC 功能。
 * @return 无。
 */
void MyDAC_Test(void)
{
   MyDAC_SetValue(DAC1_BASE,1500);
   MyDAC_SetValue(DAC2_BASE,2500);
}
