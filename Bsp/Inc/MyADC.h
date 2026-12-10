/*
 * ADC 驱动头文件（Bsp 层）：模块掩码 + SOC 通道掩码 + 批量读写接口。
 *
 * 提供什么：MyADC_Start()（软件触发）、MyADC_ReadAllSoc()（批量取 6 路结果）、
 *           MyADC_WaitEOC()（阻塞等 INT1）、MyADC_TestTriggerAll()（自检全流程）。
 * extern 数据：adc_1 / adc_2 / adc_3，分别对应 ADC0 / ADC1 / ADC2 的 SOC0~SOC5，
 *           由 INT_ADC0_1_ISR() 每拍刷新，供控制环直接取用。
 *
 * ⚠ 两条使用要点：
 *   1. 掩码是"按位或"，可以一次触发多个模块/多个 SOC；但 MyADC_ReadAllSoc()
 *      只支持单选，因为三组结果基址不同，一次只能定位一个。
 *   2. MyADC_WaitEOC() 没有超时，仅用于上电自检；主流程请依赖 INT1 中断。
 */

#ifndef __MY_ADC_H__
#define __MY_ADC_H__

#include "driverlib.h"
#include "board.h"
/**
 * @brief  ADC 模块选择掩码，支持单选或多选（按位或）。
 * @note   ADC_Rank_ALL = 三个模块一起触发；实际转换时间会按路数累积。
 */
typedef enum
{
    ADC_Rank_NONE  = 0U,
    ADC_Rank_0     = (1U << 0),
    ADC_Rank_1     = (1U << 1),
    ADC_Rank_2     = (1U << 2),
    ADC_Rank_ALL   = (ADC_Rank_0 | ADC_Rank_1 | ADC_Rank_2)
} ADC_Rank_t;

/**
 * @brief  ADC 的 SOC 通道掩码，支持单选或多选（按位或）。
 * @note   每个模块有 SOC0~SOC5 共 6 个通道，ADC_CHANNEL_ALL 一次触发全部。
 */
typedef enum
{
    ADC_Channel_NONE = 0U,
    ADC_Channel_0    = ADC_FORCE_SOC0,
    ADC_Channel_1    = ADC_FORCE_SOC1,
    ADC_Channel_2    = ADC_FORCE_SOC2,
    ADC_Channel_3    = ADC_FORCE_SOC3,
    ADC_Channel_4    = ADC_FORCE_SOC4,
    ADC_Channel_5    = ADC_FORCE_SOC5,
    ADC_CHANNEL_ALL  =(ADC_Channel_0 | ADC_Channel_1 | ADC_Channel_2 | ADC_Channel_3 | ADC_Channel_4 | ADC_Channel_5)
} ADC_Channel_t;


extern uint16_t adc_1[6],adc_2[6],adc_3[6];
/***********************************************************软件触发**********************************************************************/
/**
 * @brief 触发指定ADC模块的指定SOC通道转换
 * @param ADC_Rank  : ADC模块选择掩码，ADC_Rank_0 / ADC_Rank_1 / ADC_Rank_2，支持位或多选
 * @param ADC_Channel : SOC通道掩码，支持位或多选
 * @return 无。
 */
void MyADC_Start(ADC_Rank_t ADC_Rank, ADC_Channel_t ADC_Channel);

/**
 * @brief 批量读取指定ADC模块SOC0~SOC5共6路采样结果到缓存数组
 * @param ADC_Rank  : ADC模块选择掩码，仅支持单选 ADC_Rank_0 / ADC_Rank_1 / ADC_Rank_2
 * @param pBuf      : 结果缓存指针，数组长度必须≥6
 * @return 无。
 * @note  pBuf[0]对应SOC0，pBuf[1]对应SOC1 ... pBuf[5]对应SOC5
 */
void MyADC_ReadAllSoc(ADC_Rank_t ADC_Rank, uint16_t *pBuf);

/**
 * @brief 阻塞等待指定ADC模块INT1转换完成，并自动清除INT1中断标志
 * @param ADC_Rank  : ADC模块选择掩码，支持位或多选
 * @return 无。
 * @note  该函数为阻塞等待，依赖ADC_INT_NUMBER1作为转换结束标志
 */
void MyADC_WaitEOC(ADC_Rank_t ADC_Rank);

/**
 * @brief ADC软件触发全流程测试函数
 * @note  测试流程：软件触发全部ADC、全部SOC转换 -> 阻塞等待INT1 EOC完成 ->
 *        批量读取ADC0/ADC1/ADC2的SOC0~SOC5结果，存入三组缓存
 * @param adc1Buf : ADC0(ADCA)结果缓存，长度≥6，[0]~[5]对应SOC0~SOC5
 * @param adc2Buf : ADC1(ADCB)结果缓存，长度≥6，[0]~[5]对应SOC0~SOC5
 * @param adc3Buf : ADC2(ADCC)结果缓存，长度≥6，[0]~[5]对应SOC0~SOC5
 * @return 无。
 */
 void MyADC_TestTriggerAll(uint16_t *adc1Buf, uint16_t *adc2Buf, uint16_t *adc3Buf);



#endif
