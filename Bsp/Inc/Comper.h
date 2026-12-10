/*
 * CMPSS 比较器保护（Bsp 层）：片上比较器 + 内部 DAC 阈值 → ePWM TripZone 封波。
 *
 * 提供什么：阈值下发（Comper_SetDACVoltage）、跳闸清理（Comper_ClearTripFlags）、
 *           软件强制锁停（Comper_ForceOSTTrip）、CBC 计数与升级停机
 *           （Comper_CheckCBCTrip / Comper_GetCBCCount / Comper_SetCBCOverLimit）。
 * 谁在用：App_Start_Init() 做上电初始化，按键 4 的清故障动作也走这里。
 *
 * ⚠ 两条使用要点：
 *   1. CBC = 本周期封波、下周期自恢复；OSHT = 锁存停机，必须清标志才能恢复。
 *      两者的区别直接决定故障后"自己恢复"还是"等人工确认"。
 *   2. 本模块用"基地址配对表"工作，只认识 CMPSS1~CMPSS3 这三路；
 *      新增通道时要同时改 Comper.c 里的 s_cmpssBase[] / s_pwmBase[]。
 */

#ifndef __COMPER_H__
#define __COMPER_H__

#include <stdint.h>
#include <stdbool.h>
#include "driverlib.h"
#include "board.h"

/**
 * @brief  DAC 阈值通道选择：高比较器 DAC / 低比较器 DAC。
 * @note   高低两个 DAC 各自独立，可以给"过流"和"过压"分别设阈值。
 */
typedef enum
{
    COMPER_DAC_HIGH = 0U,
    COMPER_DAC_LOW
} Comper_DACChannel;

/**
 * @brief  单路 CMPSS 初始化：清除残留锁存与标志。
 * @note   内部调用 Comper_ClearTripFlags()，本身不做阈值配置。
 * @param  CMPSS_Base  CMPSS 模块基地址。
 * @param  EPWM_Base   对应 ePWM 模块基地址。
 * @return 无。
 */
void Comper_Inits(uint32_t CMPSS_Base, uint32_t EPWM_Base);

/**
 * @brief  批量初始化所有已配置的 CMPSS 保护链路。
 * @note   统一上电延时 1 ms，并自动跳过未启用（基址为 0）的通道。
 * @return 无。
 */
void Comper_Init(void);

/**
 * @brief  设置单路 CMPSS 内部 DAC 阈值电压（参考固定 3.3 V）。
 * @note   内部按 3.3 V 满量程换算成 12 bit code 并钳位，写入后下一 SYSCLK 生效。
 * @param  CMPSS_Base         CMPSS 模块基地址。
 * @param  DAC_Channel        阈值通道，COMPER_DAC_HIGH / COMPER_DAC_LOW。
 * @param  ThresholdVoltage   阈值电压，单位 V，超界按 [0, 3.3] 处理。
 * @return 无。
 */
void Comper_SetDACVoltage(uint32_t CMPSS_Base, Comper_DACChannel DAC_Channel,
                          float32_t ThresholdVoltage);

/**
 * @brief  清除单路所有跳闸标志 + 比较器滤波锁存。
 * @note   调用前请确认故障信号已消失，否则会立刻重新置位。
 * @param  CMPSS_Base  CMPSS 模块基地址。
 * @param  EPWM_Base   对应 ePWM 模块基地址。
 * @return 无。
 */
void Comper_ClearTripFlags(uint32_t CMPSS_Base, uint32_t EPWM_Base);

/**
 * @brief  手动锁定 OSHT（软件强制 one-shot 跳闸，锁存停机）。
 * @note   该操作为锁存停机，需调用 Comper_ClearTripFlags() 才能解除。
 * @param  CMPSS_Base  CMPSS 模块基地址（用它查表定位配对的 ePWM）。
 * @return 无。
 */
void Comper_ForceOSTTrip(uint32_t CMPSS_Base);

/**
 * @brief  周期性检查所有通道的 CBC 跳闸并计数（按上升沿计数）。
 * @note   主循环每圈调一次即可；达到设定阈值时自动补 OSHT 锁存停机。
 * @return 无。
 */
void Comper_CheckCBCTrip(void);

/**
 * @brief  读指定通道累计的 CBC 跳闸次数。
 * @param  CMPSS_Base  CMPSS 模块基地址。
 * @return 累计跳闸次数；基址未收录时返回 0。
 */
uint32_t Comper_GetCBCCount(uint32_t CMPSS_Base);

/**
 * @brief  清零指定通道的 CBC 跳闸计数。
 * @note   同时清掉用于边沿检测的上次标志，避免下一拍漏计一次。
 * @param  CMPSS_Base  CMPSS 模块基地址。
 * @return 无。
 */
void Comper_ResetCBCCount(uint32_t CMPSS_Base);

/**
 * @brief  设置 CBC 超限阈值，达到阈值后自动触发 OSHT 锁存停机。
 * @param  CMPSS_Base  CMPSS 模块基地址。
 * @param  Threshold   跳闸次数阈值，0 表示禁用自动停机（仍会计数）。
 * @return 无。
 */
void Comper_SetCBCOverLimit(uint32_t CMPSS_Base, uint32_t Threshold);

#endif // __COMPER_H__
