#include "RMS.h"

/**
 * @brief  自动整周期块RMS初始化。
 * @note   传入开关频率、基波频率自动计算采样窗口点数；优先保证整周期采样，非整数倍时向上取整并标记。
 * @param  RMS_s 当前RMS算法实例。
 * @param  fsw   开关/控制中断频率，单位Hz。
 * @param  fsig  被测正弦基波频率，单位Hz。
 * @return 无。
 */
void RMS_Block_Auto_Init(RMS_Block_Auto_t *RMS_s, float fsw, float fsig)
{
    RMS_s->sum_sq = 0ULL;
    RMS_s->cnt    = 0U;
    RMS_s->ready  = 0U;
    RMS_s->rms_adc_ac  = 0.0f;

    float N_float = fsw / fsig;
    float diff = N_float - roundf(N_float);
    if(fabsf(diff) < 1e-3f)
    {
        RMS_s->block_len = (uint16_t)roundf(N_float);
        RMS_s->is_integer = 1U;
    }
    else
    {
        RMS_s->block_len = (uint16_t)ceilf(N_float);
        RMS_s->is_integer = 0U;
    }
}

/**
 * @brief  自动整周期块RMS中断内单点更新。
 * @note   每个控制周期调用一次，输入原始ADC整数采样值；仅执行整数乘加，无浮点运算。
 * @param  RMS_s 当前RMS算法实例。
 * @param  adc_val 当前ADC原始采样值。
 * @return 无。
 */
 void RMS_Block_Auto_UpdateISR(RMS_Block_Auto_t *RMS_s, uint16_t adc_val)
 {
     RMS_s->sum_sq += (uint64_t)adc_val * adc_val;
     RMS_s->sum_x  += (uint64_t)adc_val;
     RMS_s->cnt++;
 
     if(RMS_s->cnt >= RMS_s->block_len)
     {
         RMS_s->ready = 1U;
     }
 }
 

/**
 * @brief  自动整周期块RMS后台浮点计算。
 * @note   在主循环调用，检测ready标志为1时执行；完成开方，计算完成后自动重置窗口。
 * @param  RMS_s 当前RMS算法实例。
 * @return 无。
 */
 void RMS_Block_Auto_CalcBack(RMS_Block_Auto_t *RMS_s)
 {
     if(RMS_s->ready == 0U)
         return;
 
     float N = (float)RMS_s->block_len;
     float mean_x = (float)RMS_s->sum_x / N;
     float var_sum = (float)RMS_s->sum_sq - mean_x * (float)RMS_s->sum_x;
     RMS_s->rms_adc_ac = sqrtf( var_sum / N );
 
     RMS_s->sum_sq = 0ULL;
     RMS_s->sum_x  = 0ULL;
     RMS_s->cnt    = 0U;
     RMS_s->ready  = 0U;
 }
 
