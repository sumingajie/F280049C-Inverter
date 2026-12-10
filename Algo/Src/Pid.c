
#include "Pid.h"

/**
 * @brief  PI 控制器初始化：装入系数与输出限幅，积分项与输出清零。
 * @note   只写结构体、不碰硬件，可以在任何上下文里调；
 *         但要保证"初始化完成之后"才允许中断里开始调 PI_Update()，否则第一拍积分是脏的。
 * @note   Ts 单位是**秒**（20 kHz 环填 1/10e3 或 1/20e3，视开关频率而定）。
 * @param  PI_s     PI 控制器对象指针。
 * @param  kp       比例系数。
 * @param  ki       积分系数。
 * @param  Ts       采样周期，单位 s。
 * @param  Out_Min  输出下限（最终输出的钳位边界）。
 * @param  Out_Max  输出上限。
 * @return 无。
 */
void PI_Init(PI_t *PI_s,float kp, float ki,float Ts,float Out_Min,float Out_Max)
{
   PI_s->Kp = kp;
   PI_s->Ki = ki;
	PI_s->Ts = Ts;
   PI_s->I_Out =0;
   PI_s->Out=0;
	PI_s->Out_Min = Out_Min;
	PI_s->Out_Max = Out_Max;
}
/**
 * @brief  PI 控制器单拍计算（位置式）：先积分并限幅，再算输出并二次限幅。
 * @note   1. I_Out += Ki·Ts·error 是离散积分，所以 Ts 写错等于积分增益错；
 *         2. 积分项先按 Max/Min 钳位（抗饱和），再与 Kp·error 相加，
 *            最后由 clamp_f32 按 Out_Min/Out_Max 钳位 —— 两层边界别只改一处；
 *         3. 每个控制周期恰好调一次，漏调/多调都会改变积分量。
 * @param  PI_s   PI 控制器对象指针。
 * @param  error  当前偏差 = 目标值 − 反馈值。
 * @param  Max    积分项上限。
 * @param  Min    积分项下限。
 * @return 限幅后的控制器输出，范围 [Out_Min, Out_Max]。
 */
float PI_Update(PI_t *PI_s,float error,float Max,float Min)
{
	PI_s->I_Out += PI_s->Ki * PI_s->Ts * error;
	if(PI_s->I_Out>Max)
	{
	PI_s->I_Out=Max;
	}
	else if(PI_s->I_Out<Min)
	{
	PI_s->I_Out=Min;
	}

	PI_s->Out=PI_s->Kp * error + PI_s->I_Out;
	
	return clamp_f32(PI_s->Out,PI_s->Out_Min,PI_s->Out_Max);
}

