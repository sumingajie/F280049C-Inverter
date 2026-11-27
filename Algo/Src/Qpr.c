#include "Qpr.h"

/**
 * @brief 内部函数：计算QPR控制器离散化系数（双线性变换）
 * @note  基于QPR传递函数推导，核心差异：分母无ωc2项，分子Kr与ωc耦合
 * @param qpr QPR控制器句柄
 */
static void QPR_CalcCoeffs(QPR_t* qpr)
{
    // 参数保护：与PR一致，避免非法值
    if (qpr->ts <= 0) qpr->ts = 1e-6;  // 防止除零
    if (qpr->wo < 0)  qpr->wo = 0;     // 谐振频率非负
    if (qpr->wc < 0)  qpr->wc = 0;     // 截止频率非负
    
    float ts = qpr->ts;
    float wo = qpr->wo;
    float wc = qpr->wc;
    float kp = qpr->kp;
    float kr = qpr->kr;
    
    // QPR分母：4 + 4*wc*ts + ts2*wo2（对比PR：ts2*(wo2 + wc2)）
    float denominator = 4 / ts / ts + 4 * wc / ts + wo * wo;
    
    // 分母保护：避免除零
    if (fabsf(denominator) < 1e-9) {
        denominator = 1e-9;
    }
    
    // 分子系数计算：QPR核心差异点（kr与wc耦合，无wo项）
    qpr->b0 =(4 * kp / ts / ts + 4 *wc * (kp+ kr) / ts + kp * wo * wo) / denominator;  // 含kr*wc
    qpr->b1 = (-8 * kp / ts / ts + 2 *kp * wo * wo)/ denominator;              // 与PR一致（无kr项）
    qpr->b2 = (4 * kp / ts /ts - 4 * wc / ts * (kp + kr)+ kp * wo * wo)/ denominator;  // 含kr*wc（符号相反）
    
    // 分母系数计算：QPR核心差异点（无wc2项）
    qpr->a1 = (-8 / ts/ ts + 2 * wo * wo) / denominator;                    // 对比PR：2*ts2*(wo2 + wc2)
    qpr->a2 =  (4 / ts / ts - 4 * wc / ts + wo * wo)  / denominator;            // 对比PR：ts2*(wo2 + wc2)
}


/**
 * @brief 初始化QPR控制器
 * @param qpr         QPR控制器句柄
 * @param kp          比例增益：增大加快响应，过大会震荡
 * @param kr          谐振增益：增大提高wo处精度，过大会引发谐振（QPR对kr更敏感）
 * @param wo          谐振角频率(rad/s)：对准目标频率（50Hz对应314.16rad/s）
 * @param wc          截止角频率(rad/s)：增大拓宽带宽（QPR带宽由wc直接决定）
 * @param ts          采样时间(s)：建议1e-4~5e-4s（10~2kHz采样）
 * @param out_min     输出下限：保护硬件（如IGBT过流）
 * @param out_max     输出上限：防止过驱动（如电机过压）
 */
void QPR_Init(QPR_t* qpr, float kp, float kr, float wo, float wc, float ts) 
{
    // 参数范围校验：与PR一致，取绝对值避免负增益
    qpr->kp = fabsf(kp);    
    qpr->kr = fabsf(kr);    // QPR的kr建议比PR小（如5~15，避免谐振过强）
    qpr->wo = fabsf(wo);    
    qpr->wc = fabsf(wc);    // QPR的wc建议比PR大（如15~30，拓宽频率容忍度）
    qpr->ts = fabsf(ts);    

    // 计算QPR离散化系数（替换原PR_CalcCoeffs）
    QPR_CalcCoeffs(qpr);
    
    // 初始化历史状态：与PR一致，确保启动平稳
    QPR_Reset(qpr);
}

/**
 * @brief  设置QPR控制器输出限幅上下限
 * @note   自动纠正上下限参数反序；限幅参数存入控制器句柄，在QPR更新计算时生效。
 *         当out_min、out_max同时为0时判定为未开启限幅，返回0；否则返回1。
 * @param  qpr      QPR控制器句柄指针
 * @param  out_min  输出下限
 * @param  out_max  输出上限
 * @return uint8_t  0：限幅未设置；1：限幅已设置
 */
 uint16_t QPR_LimitIsSet(QPR_t* qpr, float out_min, float out_max)
 {
     if (qpr == NULL) {
         return 0U;
     }
 
     /* 纠正上下限反接 */
     if (out_min > out_max) {
         float t = out_min;
         out_min = out_max;
         out_max = t;
     }
 
     /* 把形参值写入句柄，供 Update 里限幅使用 */
     qpr->out_min = out_min;
     qpr->out_max = out_max;
 
     /* 两者都为 0 视为“未设置”，返回 0；否则返回 1 */
     return (out_min != 0.0f || out_max != 0.0f) ? 1U : 0U;
 }

/**
 * @brief 更新QPR控制器输出
 * @note  差分方程形式与PR完全一致（因均为二阶离散系统），无需修改
 * @param qpr     QPR控制器句柄
 * @param error  当前误差信号（目标值 - 反馈值）
 * @return 经过限幅的控制器输出
 */
float QPR_Update(QPR_t* qpr, float error) {

	float output = - qpr->a1  *  qpr->output_1 
					   - qpr->a2  *  qpr->output_2 
					   + qpr->b0  *  error 
					   + qpr->b1  *  qpr->error_1
					   + qpr->b2  *  qpr->error_2;

    qpr->output_2 = qpr->output_1;
    qpr->output_1 = output;
    qpr->error_2  = qpr->error_1;
    qpr->error_1  = error;
    //限幅已经在最终传入CCR做了处理

   // 输出限幅：与PR一致，保护硬件
    if (QPR_LimitIsSet(qpr, qpr->out_min, qpr->out_max)) {
    if (output > qpr->out_max)      output = qpr->out_max;
    else if (output < qpr->out_min) output = qpr->out_min;
    }
    
    // 更新历史状态：顺序与PR一致（先存旧值，再覆盖新值）
    return output;
}

/**
 * @brief 重置QPR控制器状态
 * @param qpr QPR控制器句柄
 * @note  清除历史误差和输出，用于系统启动或故障恢复（与PR一致）
 */
void QPR_Reset(QPR_t* qpr) {
    qpr->output_1 = 0.0f;
    qpr->output_2 = 0.0f;
    qpr->error_1 = 0.0f;
    qpr->error_2 = 0.0f;
}

