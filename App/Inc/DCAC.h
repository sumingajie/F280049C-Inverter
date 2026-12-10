/*
 * DC/AC 逆变业务模块（App 层）：四种拓扑（三线 SVPWM / 四线 SVPWM / DPWM / 单相）。
 *
 * 定位：App 层拓扑实现；定时器、通道、ADC、正弦发生器、QPR 全部从句柄读，
 *       换拓扑只换句柄里的 loop_mode，函数名不用挑。
 * 提供什么：g_dcac（闭环实例）+ g_dcac_single / g_dcac_three3 / g_dcac_three4
 *           （供菜单接线页读接线信息的实例）；DCAC_Init() 返回同一句柄便于挂载。
 * 谁在用：App/Src/Menu.c 装配；Sys.c 的运行态；中断侧的闭环调用。
 *
 * ⚠ 四条使用要点：
 *   1. 拓扑与单相极性都是**运行时**字段（loop_mode / spwm_mode），
 *      DCAC_Loop() / DCAC_Open() 按 loop_mode 分发；头文件里保留的 DCAC_LOOP_MODE
 *      宏**已不影响任何行为**，别以为改它能换拓扑。
 *   2. 控制器是 void* + 函数指针（sin/qpr/qpr_upd），调用前会判空：
 *      本工程目前一个 QPR 实例都没有，所以三个闭环**都是安全空转、不写 CCR**——
 *      "调了没反应"是预期行为，不是 bug。
 *   3. 单相闭环（DCAC_LOOP_SINGLE_PHASE）与四线开环**尚未实现**，同样静默不动 PWM。
 *   4. 目标量单位是 **V**（V_Target_AB / V_Target_CA，四线模式下含义变成相电压），
 *      开环入口传的是调制比 Modulation_Ratio（0~1 量级），两者别混。
 *   5. 在控制中断里按拍调用，函数内部直接读 My_ADC 并写 CCR。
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

typedef struct
{
   uint16_t arr,ccr1,ccr2;
   float half_arr, sin_val;
   float QPR_Error,QPR_Out;
   float PI_Error,PI_Out;
   float vdc;
} DCAC_Handle_t;

/* DCAC.c 里定义的 RMS 实例：中断喂数、主循环算，启停由 g_runFlag 统一控制 */
extern RMS_Block_Auto_t DCAC_Single_RMS;

void DCAC_Single_Init(DCAC_Handle_t *DCAC);
void DCAC_Single_Phase_Open(DCAC_Handle_t *DCAC,float Modulation_Ratio);
void DCAC_Single_Phase_Principal(DCAC_Handle_t *DCAC,float V_target);
void DCAC_Single_Phase_Subordinate(DCAC_Handle_t *DCAC, float I_target);

#endif /* __DCAC_H */
