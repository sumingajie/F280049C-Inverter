#include "Qpr.h"

/**
 * @brief  内部函数：由参数计算 QPR 控制器的离散化系数（双线性变换）。
 * @note   分母 = 4/ts² + 4·wc/ts + wo²；与普通 PR 的差别是**没有 wc² 项**，
 *         而且分子上 kr 与 wc 是耦合的（b0 含 +kr·wc、b2 含 −kr·wc）——
 *         这两点就是 QPR 与 PR 的全部公式差异，调参时不要照抄 PR 的经验值。
 * @note   入参一律做保护：ts ≤ 0 兜底成 1e-6，wo/wc 为负时按 0 处理，
 *         分母绝对值小于 1e-9 时按 1e-9 处理 —— 保证不会出现除零。
 * @param  qpr  QPR 控制器对象指针（内部读参数、写系数）。
 * @return 无。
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
 * @brief  初始化 QPR 控制器：取参数绝对值 → 算离散系数 → 清历史状态。
 * @note   先把 kp/kr/wo/wc/ts 全部 fabsf() 再算系数，所以传负数不会报错，
 *         而是被悄悄变成正数；要"关掉"某一路增益只能传 0。
 * @note   重复调用是安全的（先算系数再 Reset），可以在线改谐振频率：
 *         改完 wo/wc 后必须再调一次本函数，直接改字段不会重算系数。
 * @param  qpr  QPR 控制器对象指针。
 * @param  kp   比例增益：增大加快响应，过大会震荡。
 * @param  kr   谐振增益：增大提高 wo 处的精度，过大会引发谐振（比 PR 更敏感）。
 * @param  wo   谐振角频率，单位 rad/s：对准目标频率（50 Hz 对应 314.16）。
 * @param  wc   截止角频率，单位 rad/s：增大拓宽带宽（QPR 的带宽几乎由它单独决定）。
 * @param  ts   采样周期，单位 s：建议 1e-4 ~ 5e-4。
 * @return 无。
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
 * @brief  设置 QPR 控制器输出限幅上下限。
 * @note   自动纠正上下限参数反序；限幅参数存入控制器句柄，在 QPR_Update() 里生效。
 *         当 out_min、out_max 同时为 0 时判定为"未开启限幅"，返回 0；否则返回 1。
 * @note   注意 QPR_Update() 每次都会用句柄里的 out_min/out_max 调一遍本函数，
 *         所以设定值不会被那次调用改坏，但也意味着"改限幅"必须显式调本函数。
 * @param  qpr      QPR 控制器句柄指针；为 NULL 时返回 0。
 * @param  out_min  输出下限。
 * @param  out_max  输出上限。
 * @return 0 = 限幅未设置；1 = 限幅已设置。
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
 * @brief  QPR 控制器单拍计算：按二阶差分方程求输出，并按设定限幅。
 * @note   差分方程：y[k] = −a1·y[k−1] − a2·y[k−2] + b0·e[k] + b1·e[k−1] + b2·e[k−2]，
 *         与 PR 形式完全一致，差别只在系数怎么来（见 QPR_CalcCoeffs）。
 * @note   历史状态在返回前更新，所以本函数必须"每拍恰好调一次"；
 *         限幅是否生效取决于句柄里的 out_min/out_max，两者都为 0 时表示不限幅。
 * @param  qpr    QPR 控制器句柄。
 * @param  error  当前误差信号（目标值 − 反馈值）。
 * @return 本拍控制器输出（限幅后）。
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
 * @brief  重置 QPR 控制器状态：清历史误差与历史输出，系数与限幅不变。
 * @note   用于系统启动或故障恢复。不清的话上一次的残值会直接进第一拍，
 *         表现为开机瞬间输出有个冲击。
 * @param  qpr  QPR 控制器句柄。
 * @return 无。
 */
void QPR_Reset(QPR_t* qpr) {
    qpr->output_1 = 0.0f;
    qpr->output_2 = 0.0f;
    qpr->error_1 = 0.0f;
    qpr->error_2 = 0.0f;
}

