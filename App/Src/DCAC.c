
/*
 * 单相逆变实现（App 层）：开环 SPWM、电压环、电流环三条路径。
 *
 * 数据流（三条路径一致）：
 *   adc_1[0] = 电感电流采样，adc_1[1] = 输出电压采样
 *   → 控制器算出一个调制比 m（-1 ~ 1）
 *   → 单极性倍频换算成两路 CCR（half_arr ± m·half_arr）
 *   → 写 PWM1 / PWM2 的 CMPA。
 *
 * ⚠ 四条必须记住的约定：
 *   1. 控制器是**全局实例**（_PI / _UPR / _IPR），一处定义、全工程共用；
 *      所以同一时刻只能跑一条路径，混着调会互相覆盖中间量。
 *   2. 三处采样换算都是手写的（adc/4095*3-1.65 …），不是用 DCAC.h 里的标定宏；
 *      改硬件参数时要两边一起改，否则电流/电压显示与闭环都会偏。
 *   3. 调制比必须按 ±DCAC_M_MAX(0.98) 钳位，留出死区与最小脉宽；
 *      CCR 再钳一次 [0, arr]，防止极端值把比较值写穿。
 *   4. 全部函数都在 PWM 中断里按拍调用：只做浮点运算和寄存器写，
 *      不要在这里加延时、OLED、printf。
 */

#include "DCAC.h"
PI_t DCAC_Single_Phase_PI;
QPR_t DCAC_Single_Phase_UPR;
QPR_t DCAC_Single_Phase_IPR;
RMS_Block_Auto_t DCAC_Single_RMS;

/**
 * @brief  单相逆变初始化：装正弦发生器、PI、两个 QPR、RMS，并读 TBPRD 算 half_arr。
 * @note   参数全部写死在本函数里，工作点就是这几行：
 *         正弦 10 kHz 生成节拍、PI(0.1, 1, 1/10e3, 输出 0~100)、
 *         电压 QPR(0.01, 80, 314.16, 5)、电流 QPR(0.1, 80, 314.16, 6.28)，
 *         两个 QPR 都限幅 ±40。改环就改这里。
 * @note   必须在 Timer_Init() 之后调用：arr 是从 TBPRD 读的，
 *         读早了 arr / half_arr 都是 0，之后所有 CCR 都会是 0（等于恒低）。
 * @note   vdc 写死 30 V —— 母线电压变了要同步改，否则前馈量算错。
 * @param  DCAC  单相逆变句柄指针。
 * @return 无。
 */
void DCAC_Single_Init(DCAC_Handle_t *DCAC)
{
   /*算法初始化*/
   SinGen_Init(10e3);   
   
   PI_Init(&DCAC_Single_Phase_PI,0.1f,1,1/10e3,0,100);

   QPR_Init(&DCAC_Single_Phase_UPR,0.01f,80.0f,314.16f,5,1/10e3);
   QPR_LimitIsSet(&DCAC_Single_Phase_UPR,-40,40);

   QPR_Init(&DCAC_Single_Phase_IPR,0.1f,80.0f,314.16f,6.28,1/10e3);
   QPR_LimitIsSet(&DCAC_Single_Phase_IPR,-40,40);

   RMS_Block_Auto_Init(&DCAC_Single_RMS,10e3,50);
   /*参数初始化*/
   DCAC->vdc =  30.0f;
   DCAC->arr = Timer_Get_ARR(&g_pwm[1]);
   DCAC->half_arr = (float)DCAC->arr / 2.0f;
}

/*====================================单相逆变======================================================*/
#define DCAC_SPWM_UNIPOLAR       0U    /* 单相：单极性倍频，两桥臂互补（默认） */
#define DCAC_SPWM_BIPOLAR        1U    /* 单相：双极性，两桥臂反相 */

#ifndef DCAC_SPWM_MODE
#define DCAC_SPWM_MODE           DCAC_SPWM_UNIPOLAR
#endif
/**
 * @brief  单相 DCAC 开环（SPWM）
 * @param  Modulation_Ratio  调制度 M，范围 0.0 ~ 1.0
 * @return 无。
 */
 void DCAC_Single_Phase_Open(DCAC_Handle_t *DCAC,float Modulation_Ratio)
 {
   RMS_Block_Auto_UpdateISR(&DCAC_Single_RMS, adc_1[0]);
   /* 设置调制比 */
   SinGen_SetAmp(&Sin_Num[0], clamp_f32(Modulation_Ratio, 0.0f, 1.0f));
   DCAC->sin_val  = SinGen_Generate(&Sin_Num[0]);
   DCAC->QPR_Error = ((float)adc_1[1]/4095.0f * 3.0f -1.65f) * 34.91f - 10 * (3.0f * adc_1[0]/4095.0f - 1.65f) * 1000 / (41.67f*2);
   MyDAC_SetValue(DAC1_BASE, adc_1[0]);
   MyDAC_SetValue(DAC2_BASE,(DCAC->QPR_Error * 100+2048));
   if (DCAC_SPWM_MODE == DCAC_SPWM_BIPOLAR)
   {
       /* 双极性：两桥臂反相，CCR = (1 ± sin)/2 × ARR */
       DCAC->ccr1 = (uint16_t)((1.0f + DCAC->sin_val) / 2.0f * (float)DCAC->arr);
       DCAC->ccr2 = DCAC->arr - DCAC->ccr1;
   }
   else
   {
       /* 单极性倍频（默认）：两桥臂互补，CCR = ARR/2 ± sin × ARR/2 */
       DCAC->ccr1 = (uint16_t)(DCAC->half_arr + DCAC->sin_val * DCAC->half_arr);
       DCAC->ccr2 = (uint16_t)(DCAC->half_arr - DCAC->sin_val * DCAC->half_arr);
   }

   /* 边界保护 */
   DCAC->ccr1 = clamp_u32(DCAC->ccr1, 0U, DCAC->arr);
   DCAC->ccr2 = clamp_u32(DCAC->ccr2, 0U, DCAC->arr);

   Timer_Set_CCR(&g_pwm[1],EPWM_COUNTER_COMPARE_A,DCAC->ccr1);
   Timer_Set_CCR(&g_pwm[2],EPWM_COUNTER_COMPARE_A,DCAC->ccr2);
}

/*==================================================================主从控制==============================================================*/
#define DCAC_M_MAX       0.98f
/**
 * @brief  单相"主机"（电压环）：正弦参考 + 输出前馈 + QPR 修残差，得到调制比。
 * @note   为什么这么算：m = sin·U/udc 是开环工作点（前馈），QPR 只负责修误差，
 *         这样谐振控制器不用扛整条调制波，启动冲击小很多。
 * @note   ⚠ 形参 V_target 目前**没有参与任何计算** —— 幅值被写死成 20
 *         （`20 * SinGen_Generate()`），改输出电压应改那个 20 或改成用 V_target；
 *         这一步没接上之前，调 V_target 不会有任何反应。
 * @note   中间有两处把 m 算出又覆盖（m_raw 被重新赋值），以**最后一次赋值**为准；
 *         这也说明这段是调参过程中留下的，读代码时不要按前半段的公式理解。
 * @param  DCAC      单相逆变句柄指针。
 * @param  V_target  目标输出电压，单位 V（当前未使用）。
 * @return 无。
 */
void DCAC_Single_Phase_Principal(DCAC_Handle_t *DCAC, float V_target)
{
   float m, m_raw,Iac;

   /* 1. 参考：幅值系数必须是 1，别被开环的 SetAmp 污染 */
   SinGen_SetAmp(&Sin_Num[0], 1.0f);
   DCAC->sin_val = 20 * SinGen_Generate(&Sin_Num[0]);
   /* 2. 反馈 */
   //使用差分采集公式有所变化
   DCAC->QPR_Error = DCAC->sin_val + ((float)adc_1[1]/4095.0f * 3.0f -1.65f) * 34.91f;
   /* 3. 前馈 + 谐振校正（前馈给工作点，QPR 只修误差） */
   DCAC->QPR_Out = QPR_Update(&DCAC_Single_Phase_UPR, DCAC->QPR_Error);
   Iac = (3.0f * adc_1[0]/4095.0f - 1.65f)* 1000 / (41.67f*2);
   m_raw = (1.0f/DCAC->vdc) * (DCAC->QPR_Out - Iac);
   m = clamp_f32(m_raw, -DCAC_M_MAX, DCAC_M_MAX);
   MyDAC_SetValue(DAC1_BASE, adc_1[0]);
   MyDAC_SetValue(DAC2_BASE, adc_1[1]);
   // MyDAC_SetValue(DAC2_BASE,  (   * 1000+2048);
   m_raw = (DCAC->sin_val / DCAC->vdc + DCAC->QPR_Out); //- (3.0f * adc_1[0]/4095.0f - 1.65f)* 1000 / (41.67f*2));
  
  
   /* 4. 浮点域限幅 + 抗饱和 */
   m = clamp_f32(m_raw, -DCAC_M_MAX, DCAC_M_MAX);
   /* 5. 单极性倍频 */
   DCAC->ccr1 = (uint16_t)(DCAC->half_arr + m * DCAC->half_arr);
   DCAC->ccr2 = (uint16_t)(DCAC->half_arr - m * DCAC->half_arr);

   Timer_Set_CCR(&g_pwm[1], EPWM_COUNTER_COMPARE_A, DCAC->ccr1);
   Timer_Set_CCR(&g_pwm[2], EPWM_COUNTER_COMPARE_A, DCAC->ccr2);
}

/**
 * @brief  单相"从机"（电流环）：RMS 有效值闭环 → PI 给幅值 → QPR 给调制比。
 * @note   链路顺序固定：先喂 RMS（UpdateISR），再取上一窗的有效值换算成 A，
 *         与 I_target 相减进 PI，PI 输出乘输出电压得到正弦幅值，QPR 跟踪后当调制比。
 * @note   RMS 是"中断喂、后台算"，这里读到的 rms_adc_ac 是**上一窗**的结果，
 *         滞后一个基波周期（20 ms）—— 设计如此，调 PI 时要把它算进带宽里。
 * @note   DAC 输出的两个观测点是 adc_1[1]（输出电压）和 QPR_Out，
 *         示波器上截图时记得 DAC 是 12 bit（2048 = 中点）。
 * @param  DCAC      单相逆变句柄指针。
 * @param  I_target  目标输出电流（有效值），单位 A。
 * @return 无。
 */
void DCAC_Single_Phase_Subordinate(DCAC_Handle_t *DCAC, float I_target)
{
   float m, m_raw,I_RMS;

   RMS_Block_Auto_UpdateISR(&DCAC_Single_RMS, adc_1[0]);
   /* 同样的漏乘：这里原来只换算到伏特就当成电流去跟 I_target 比，差 12 倍。
      走完整标定链后 I_RMS 才是真正的 A 有效值。 */
   I_RMS = ADC_CNT_AC_TO_A(DCAC_Single_RMS.rms_adc_ac);
   DCAC->PI_Error = I_target - I_RMS;
   DCAC->PI_Out = PI_Update(&DCAC_Single_Phase_PI, DCAC->PI_Error, 100, 0);
   DCAC->sin_val = DCAC->PI_Out * ((float)adc_1[1]/4095.0f * 3.0f -1.65f) * 34.91f / 15;
   /* 2. 反馈 */
   DCAC->QPR_Error = (DCAC->sin_val - (3.0f * adc_1[0]/4095.0f - 1.65f) * 1000 / (41.67f*2));
   /* 3. 前馈 + 谐振校正（前馈给工作点，QPR 只修误差） */
   DCAC->QPR_Out = QPR_Update(&DCAC_Single_Phase_IPR, DCAC->QPR_Error);                         

   MyDAC_SetValue(DAC1_BASE, adc_1[1]);                
   MyDAC_SetValue(DAC2_BASE,(DCAC->QPR_Out * 500 + 2048));
   m_raw = DCAC->QPR_Out;

   /* 4. 浮点域限幅 + 抗饱和 */
   m = clamp_f32(m_raw, -DCAC_M_MAX, DCAC_M_MAX);

   /* 5. 单极性倍频 */
   DCAC->ccr1 = (uint16_t)(DCAC->half_arr + m * DCAC->half_arr);
   DCAC->ccr2 = (uint16_t)(DCAC->half_arr - m * DCAC->half_arr);
   
   Timer_Set_CCR(&g_pwm[1], EPWM_COUNTER_COMPARE_A, DCAC->ccr1);
   Timer_Set_CCR(&g_pwm[2], EPWM_COUNTER_COMPARE_A, DCAC->ccr2);
}



