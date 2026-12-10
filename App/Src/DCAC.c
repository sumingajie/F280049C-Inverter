
#include "DCAC.h"
PI_t DCAC_Single_Phase_PI;
QPR_t DCAC_Single_Phase_UPR;
QPR_t DCAC_Single_Phase_IPR;
RMS_Block_Auto_t DCAC_Single_RMS;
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
 * @return 无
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



