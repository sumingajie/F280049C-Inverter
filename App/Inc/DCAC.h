/*
 * DC/AC 逆变业务模块（App 层）：四种拓扑（三线 SVPWM / 四线 SVPWM / DPWM / 单相）。
 *
 * 定位：App 层拓扑实现；周期值（ARR）、采样（adc_1[]）、正弦（Sin_Num[]）、
 *       控制器（PI / QPR）全部在这里面接线，函数只负责"算 m → 写 CCR"。
 * 提供什么：DCAC_Handle_t 句柄 + 4 个入口（Init / Open / Principal / Subordinate），
 *           以及 DCAC.c 里那个 RMS 实例（DCAC_Single_RMS）。
 * 谁在用：APP_Deps.c —— APP_Start_Init() 装配句柄，TI_PWM1_Callback() 每拍调用。
 *
 * ⚠ 四条使用要点（本 TI 工程只实现了单相 SPWM 这一路，三线/四线/DPWM 的
 *    loop_mode 分发是 STM32 那版的，这里没有对应代码）：
 *   1. 三条运行入口的定位：
 *      DCAC_Single_Phase_Open()        —— 开环，传调制比 M(0~1)，只用来看波形；
 *      DCAC_Single_Phase_Principal()   —— 电压外环（"主机"），传目标电压 V；
 *      DCAC_Single_Phase_Subordinate() —— 电流内环（"从机"），传目标电流 A。
 *      同一时刻只应该跑其中一条，混着调会互相覆盖 CCR。
 *   2. 控制器是全局实例（DCAC.c 里的 PI_t / QPR_t），句柄里只存中间量，
 *      所以**不能同时挂两个 DCAC_Handle_t 跑两套环**。
 *   3. 目标量单位是 **V / A**（按标定链换算过），开环入口传的是调制比（0~1 量级），
 *      两者别混。
 *   4. 三个函数都在控制中断里按拍调用，内部直接读 My_ADC 并写 CCR，
 *      不要在中断外调，也不要和 Timer_Set_CCR() 抢同一路。
 */

 #ifndef __DCAC_H__
 #define __DCAC_H__
 /* 跨层依赖统一由 App_Deps.h 登记（Timer/MyADC/Sin/Qpr/Pid/数学后端都在里面） */
#include "App_Deps.h"

/* ===================== 采样标定链（只在这里定义，别在业务代码里重复写死数字）=====================
 * ADC    ：12bit，满量程 3.0V ↔ 4095 counts，1.65V 为零点偏置（约 2252 counts）
 * 电流   ：传感器 41.67 mV/A，输出经 2:1 分压后进 ADC -> 83.34 mV/A，即 12.0 A/V
 * 电压   ：34.91 V/V
 *
 * ⚠ 之前 main.c 和 Subordinate 都只做到"counts -> V"就当成电流显示了，
 *   少了 ×12 这一步，所以实际 1A 屏上只显示 0.083（被 1 位小数四舍五入成 0.1）。
 *
 * ⚠ RMS 输出的是"已扣除直流偏置的交流有效值(counts)"，
 *   换算电流时不要再减 1.65V，用 ADC_CNT_AC_TO_A()；瞬时值才用 ADC_CNT_TO_A()。
 */
#define ADC_VREF              3.0f
#define ADC_FULL_SCALE        4095.0f
#define ADC_MID_V             1.65f
#define CURRENT_MV_PER_A      (41.67f * 2.0f)   /* 83.34 mV/A */
#define VOLTAGE_V_PER_V       34.91f

#define ADC_V_PER_A           (CURRENT_MV_PER_A * 0.001f)   /* 0.08334 V/A */

/* 原始 ADC 值 -> 电压(V) */
#define ADC_CNT_TO_V(cnt)     ((float)(cnt) * ADC_VREF / ADC_FULL_SCALE)
/* 原始 ADC 值 -> 瞬时电流(A)，含零点偏置 */
#define ADC_CNT_TO_A(cnt)     ((ADC_CNT_TO_V(cnt) - ADC_MID_V) / ADC_V_PER_A)
/* 已扣直流的交流有效值(counts) -> 电流有效值(A) */
#define ADC_CNT_AC_TO_A(cnt)  (ADC_CNT_TO_V(cnt) / ADC_V_PER_A)

/**
 * @brief  单相逆变句柄：只存"每拍要复用的量"，控制器本体不在这里。
 * @note   arr / half_arr 在 DCAC_Single_Init() 里从 TBPRD 读一次算好，
 *         所以初始化必须在 Timer_Init() 之后；之后改频率要重新调 Init。
 * @note   QPR_Error / QPR_Out / PI_Error / PI_Out 只是给示波器和调试看的中间量，
 *         控制本身不依赖它们，改它们不会影响输出。
 */
typedef struct
{
   uint16_t arr,ccr1,ccr2;      /* 周期值与两路比较值（写进 PWM1/PWM2） */
   float half_arr, sin_val;     /* 半周期计数（单极性倍频的基准）、当前正弦值 */
   float QPR_Error,QPR_Out;     /* QPR（或前馈）的误差与输出，调试观测用 */
   float PI_Error,PI_Out;       /* 电流环 PI 的误差与输出 */
   float vdc;                   /* 直流母线电压，调制比换算用（本工程写死 30 V） */
} DCAC_Handle_t;

/* DCAC.c 里定义的 RMS 实例：中断喂数、主循环算，启停由 g_runFlag 统一控制 */
extern RMS_Block_Auto_t DCAC_Single_RMS;

/**
 * @brief  单相逆变初始化：装正弦发生器、PI、两个 QPR、RMS，并读 TBPRD 算 half_arr。
 * @note   参数都写死在本函数里（10 kHz 控制、50 Hz 输出、3.5 A 附近的增益），
 *         想改工作点就改这里；必须在 Timer_Init() 之后调用，否则 arr 读到 0。
 * @param  DCAC  单相逆变句柄指针。
 * @return 无。
 */
void DCAC_Single_Init(DCAC_Handle_t *DCAC);

/**
 * @brief  单相开环（SPWM）：给定调制比，直接算两路 CCR 输出。
 * @note   两桥臂的调制方式由 DCAC_SPWM_MODE 在编译期选择：
 *         单极性倍频（默认，CCR = ARR/2 ± sin·ARR/2）或双极性（两臂反相）。
 * @note   顺带把 ADC 原始值喂给 RMS，并把两路波形送 DAC 观测。
 * @param  DCAC              单相逆变句柄指针。
 * @param  Modulation_Ratio  调制比 M，0.0 ~ 1.0，超界会被钳位。
 * @return 无。
 */
void DCAC_Single_Phase_Open(DCAC_Handle_t *DCAC,float Modulation_Ratio);

/**
 * @brief  单相"主机"（电压环）：正弦参考 + 输出电压前馈 + QPR 修误差，算出调制比。
 * @note   参考幅值固定按 1 调（SinGen_SetAmp(1.0f)）再乘 20 得到给定，
 *         所以开环里调过的 SetAmp 会被本函数覆盖 —— 两条路径不要混用。
 * @note   QPR 只修残差，工作点由前馈给；输出按 ±DCAC_M_MAX(0.98) 钳位抗饱和。
 * @param  DCAC      单相逆变句柄指针。
 * @param  V_target  目标输出电压，单位 V。
 * @return 无。
 */
void DCAC_Single_Phase_Principal(DCAC_Handle_t *DCAC,float V_target);

/**
 * @brief  单相"从机"（电流环）：RMS 有效值闭环 → PI 给幅值 → QPR 给调制比。
 * @note   链路：RMS_Block_Auto_UpdateISR 喂数 → ADC_CNT_AC_TO_A 换算成安培 →
 *         PI 输出乘反馈电压得到正弦幅值 → QPR 跟踪 →
 *         限幅 ±DCAC_M_MAX 后按单极性倍频写 CCR1/CCR2。
 * @note   RMS 走"中断喂、后台算"，所以这里读到的 rms_adc_ac 一定是上一窗的结果，
 *         有一个窗口（默认 1 个基波周期，20 ms）的滞后 —— 是设计如此，不是延迟 bug。
 * @param  DCAC      单相逆变句柄指针。
 * @param  I_target  目标输出电流（有效值），单位 A。
 * @return 无。
 */
void DCAC_Single_Phase_Subordinate(DCAC_Handle_t *DCAC, float I_target);

#endif /* __DCAC_H */
