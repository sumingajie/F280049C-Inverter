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
 * @brief  批量初始化所有已配置的 CMPSS 保护链路
 * @note   统一上电延时 + 自动跳过未启用通道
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

/**
* @brief  手动锁定 OSHT（软件强制 one-shot 跳闸，锁存停机）
* @note   该操作为锁存停机，需调用 Comper_ClearTripFlags() 才能解除
*/
void Comper_ForceOSTTrip(uint32_t CMPSS_Base);

/**
 * @brief  周期性检查所有通道 CBC 跳闸并计数（边沿检测）
 */
void Comper_CheckCBCTrip(void);

/**
 * @brief  获取指定通道 CBC 累计跳闸次数
 */
uint32_t Comper_GetCBCCount(uint32_t CMPSS_Base);

/**
 * @brief  清零指定通道 CBC 跳闸计数
 */
void Comper_ResetCBCCount(uint32_t CMPSS_Base);

/**
 * @brief  设置 CBC 超限阈值，达到阈值后自动触发 OSHT 锁存停机
 * @param  Threshold  跳闸次数阈值，0 表示禁用自动停机
 */
void Comper_SetCBCOverLimit(uint32_t CMPSS_Base, uint32_t Threshold);

#endif // __COMPER_H__
