#ifndef __RMS_H
#define __RMS_H

#include <stdint.h>
#include <math.h>

/**
 * @brief 自动整周期块RMS结构体
 * @note  中断内仅整数累加，浮点开方放到后台执行；输出ADC域RMS，电压换算由外部完成。
 */
typedef struct
{
    uint64_t sum_sq;
    uint64_t sum_x;        // 新增：采样值累加，用来求直流均值
    uint16_t cnt;
    uint16_t block_len;
    uint16_t ready;
    uint16_t is_integer;
    float rms_adc_ac;      // 扣除直流后的交流ADC域RMS
} RMS_Block_Auto_t;


/**
 * @brief 初始化，传入开关频率、基波频率自动计算窗口点数
 * @param RMS_s 当前RMS算法实例。
 * @param fsw   开关/控制中断频率 Hz。
 * @param fsig  被测正弦基波频率 Hz。
 * @return 无。
 */
void RMS_Block_Auto_Init(RMS_Block_Auto_t *RMS_s, float fsw, float fsig);

/**
 * @brief 中断内调用，输入原始ADC uint16采样值
 * @param RMS_s 当前RMS算法实例。
 * @param adc_val 当前ADC原始采样值。
 * @return 无。
 */
void RMS_Block_Auto_UpdateISR(RMS_Block_Auto_t *RMS_s, uint16_t adc_val);

/**
 * @brief 后台主循环调用，ready标志置1时执行浮点运算
 * @param RMS_s 当前RMS算法实例。
 * @return 无。
 */
void RMS_Block_Auto_CalcBack(RMS_Block_Auto_t *RMS_s);

#endif
