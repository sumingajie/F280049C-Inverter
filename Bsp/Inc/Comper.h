#ifndef __COMPER_H__
#define __COMPER_H__

#include <stdint.h>
#include <stdbool.h>
#include "driverlib.h"
#include "board.h"


// DAC 通道选择：高比较器DAC / 低比较器DAC
typedef enum
{
    COMPER_DAC_HIGH = 0U,
    COMPER_DAC_LOW
} Comper_DACChannel;

/**
 * @brief  单路 CMPSS 初始化：清除残留锁存与标志
 * @param  CMPSS_Base  CMPSS 模块基地址
 * @param  EPWM_Base   对应 ePWM 模块基地址
 */
void Comper_Inits(uint32_t CMPSS_Base, uint32_t EPWM_Base);

/**
 * @brief  批量初始化所有 CMPSS 保护链路（统一上电延时 + 循环装配）
 * @note   必须在 SysConfig 外设初始化之后调用
 */
void Comper_Init(void);

/**
 * @brief  设置单路 CMPSS 内部 DAC 阈值电压（立即生效，参考固定 3.3V）
 */
void Comper_SetDACVoltage(uint32_t CMPSS_Base, Comper_DACChannel DAC_Channel,
                          float32_t ThresholdVoltage);

/**
 * @brief  清除单路所有跳闸标志 + 比较器滤波锁存
 * @note   调用前请确认故障信号已消失，否则会立刻重新置位
 */
void Comper_ClearTripFlags(uint32_t CMPSS_Base, uint32_t EPWM_Base);

#endif // __COMPER_H__
