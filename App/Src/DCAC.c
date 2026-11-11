
#include "DCAC.h"

QPR_t DCAC_Single_Phase;
void DCAC_Single_Init(DCAC_Handle_t *DCAC)
{
   /*算法初始化*/
   SinGen_Init(10e3);
   QPR_Init(&DCAC_Single_Phase,0.00f,4.0f,314.16f,5,1/10e3);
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

   /* 设置调制比 */
   SinGen_SetAmp(&Sin_Num[0], clamp_f32(Modulation_Ratio, 0.0f, 1.0f));
   DCAC->sin_val  = SinGen_Generate(&Sin_Num[0]);
   MyDAC_SetValue(DAC1_BASE, adc_1[1]);
   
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


/* ---- 一次性标定：三个常量必须和硬件对得上 ---- */
#define DCAC_M_MAX       0.98f
void DCAC_Single_Phase_V(DCAC_Handle_t *DCAC, float V_target)
{
    float m, m_raw,sin_target;

    /* 1. 参考：幅值系数必须是 1，别被开环的 SetAmp 污染 */
    SinGen_SetAmp(&Sin_Num[0], 1.0f);
    sin_target = 20 * SinGen_Generate(&Sin_Num[0]);
    DCAC->sin_val = V_target * sin_target;

    /* 2. 反馈 */
    DCAC->QPR_Error = sin_target + ((float)adc_1[1]/4095.0f * 3.0f -1.65f) * 34.91f;
    
    /* 3. 前馈 + 谐振校正（前馈给工作点，QPR 只修误差） */
    DCAC->QPR_Out = QPR_Update(&DCAC_Single_Phase, DCAC->QPR_Error);
   //  MyDAC_SetValue(DAC1_BASE, adc_1[1]);
   // MyDAC_SetValue(DAC2_BASE, DCAC->QPR_Out * 10+2000);

    m_raw = (DCAC->sin_val / DCAC->vdc + DCAC->QPR_Out);  //- ((float)adc_1[0]/4095.0f * 3.0f - 1.65f)* 1000 / (41.67f*2));//

    /* 4. 浮点域限幅 + 抗饱和 */
    m = clamp_f32(m_raw, -DCAC_M_MAX, DCAC_M_MAX);

    /* 5. 单极性倍频 */
    DCAC->ccr1 = (uint16_t)(DCAC->half_arr + m * DCAC->half_arr);
    DCAC->ccr2 = (uint16_t)(DCAC->half_arr - m * DCAC->half_arr);

    Timer_Set_CCR(&g_pwm[1], EPWM_COUNTER_COMPARE_A, DCAC->ccr1);
    Timer_Set_CCR(&g_pwm[2], EPWM_COUNTER_COMPARE_A, DCAC->ccr2);
}

