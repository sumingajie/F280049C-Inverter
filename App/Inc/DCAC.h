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

typedef struct
{
   uint16_t arr,ccr1,ccr2;
   float half_arr, sin_val;
   float QPR_Error,QPR_Out;
   float PI_Error,PI_Out;
   float vdc;
} DCAC_Handle_t;

void DCAC_Single_Init(DCAC_Handle_t *DCAC);
void DCAC_Single_Phase_Open(DCAC_Handle_t *DCAC,float Modulation_Ratio);
void DCAC_Single_Phase_Principal(DCAC_Handle_t *DCAC,float V_target);
void DCAC_Single_Phase_Subordinate(DCAC_Handle_t *DCAC, float I_target);

#endif /* __DCAC_H */
