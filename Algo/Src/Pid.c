
#include "Pid.h"

/**
 * @brief  PI控制器初始化
 * @note   初始化PI控制器参数，积分项与输出清零；目标值取绝对值
 * @param  PI_s  PI控制器对象指针
 * @param  kp    比例系数
 * @param  ki    积分系数
 * @param  Target 控制目标值
 * @param  Ts    控制器采样周期，单位s
 * @return 无。
 */
void PI_Init(PI_t *PI_s,float kp, float ki, float Target ,float Ts,float Out_Min,float Out_Max)
{
    PI_s->Kp = kp;
    PI_s->Ki = ki;
	PI_s->Ts = Ts;
    PI_s->I_Out =0;
    PI_s->Out=0;
	PI_s->Target  = fabsf(Target);
	PI_s->Out_Min = Out_Min;
	PI_s->Out_Max = Out_Max;
}
/**
 * @brief  PI控制器计算更新
 * @note   位置式PI算法，先对积分项限幅，再计算输出并对输出二次限幅
 * @param  PI_s  PI控制器对象指针
 * @param  error 当前控制偏差 = 目标值 - 反馈值
 * @param  Max   输出积分上限
 * @param  Min   输出积分下限
 * @return PI控制器本次计算输出值。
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

