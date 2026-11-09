/*
 * ============================= App 层依赖清单 =============================
 *
 * 打开本文件即可知道：App 层依赖了**谁**、以及**为了什么**依赖它。
 * 全部用宏登记 —— 想裁剪某个依赖，只改下面 0/1 那一行即可。
 *
 * 与 Menu_Config.h 的分工：
 *   · Menu_Config.h —— 菜单的**数据面**（有哪些页面、每页有哪些项/范围）
 *   · App_Deps.h    —— App 的**依赖面**（用了外部哪些模块、哪些符号）
 *
 * 规则（与《工程评估报告》§1 一致）：
 *   1. App 只允许**向下**依赖 Algo / Bsp / Hardware，禁止反向。
 *   2. 新增跨层依赖时：在下面登记一行开关 + 一行注释说明"提供什么符号、用在哪"，
 *      不要随手在某个 .c 里 include 一个头文件 —— 那样依赖就散开了，
 *      也没有地方能一眼看全（这正是本文件存在的意义）。
 *   3. main.h 是 CubeMX 的聚合头（实质等于"芯片 + HAL"），属允许类别。
 *   4. 本文件只登记**跨层**依赖；App 内部模块之间（Menu/Sys/DCDC/DCAC/ACDC…）
 *      仍由各自头文件按需互相 include。
 *
 * 文件头约定：全工程的说明块统一放在 #ifndef 之前（和 Menu_Config.h 一致）。
 */

#ifndef __APP_DEPS_H__
#define __APP_DEPS_H__

/* ========================= 一、平台选择 ========================= */
/* 同一份 App/Algo 代码要能编到两个平台上：
 *   · ST：STM32G4 + HAL + CMSIS-DSP
 *   · TI：C2000(C28x) + 标准数学库
 * 在 TI 工程里加编译选项 -DAPP_PLATFORM=APP_PLATFORM_TI 即可，
 * 不需要改动本文件或任何源码。 */
#define APP_PLATFORM_STM32   1
#define APP_PLATFORM_TI      2

#ifndef APP_PLATFORM
#define APP_PLATFORM         APP_PLATFORM_TI      /* 默认 ST */
#endif

/* 平台 → Algo 数学后端（Algo 层不认识 APP_PLATFORM，只认识自己的后端开关，
 * 所以这里做一次映射，保持依赖方向 App → Algo 不变） */
#if (APP_PLATFORM == APP_PLATFORM_TI)
#define ALGO_MATH_STD        /* Algo 改用标准 <math.h>，不再用 CMSIS-DSP */
#endif

/* ===================== 二、依赖开关（1=用，0=不用） ===================== */
/* 每个依赖一行。关掉某项时，下面的 include 自动跳过；
 * 若因此编译报"找不到符号"，说明该模块确实被用到，把开关改回 1 即可。
 * 每项都套 #ifndef，这样命令行 -DAPP_USE_OLED=0 能干净覆盖，
 * 不会出现 "宏被重定义" 的告警。 */

/* --- 算法层 Algo --- */
#ifndef APP_USE_ALGO_MATH
#define APP_USE_ALGO_MATH    1   /* ALGO_PI、Algo_Sin_f32/Cos_f32 —— 数学后端（ST=CMSIS-DSP / TI=标准库） */
#endif
#ifndef APP_USE_ALGO_UTILS
#define APP_USE_ALGO_UTILS   1   /* clamp_f32/clamp_u32/clamp_i32、max3/min3、get_DPWM —— 限幅与极值 */
#endif
#ifndef APP_USE_PID
#define APP_USE_PID          1   /* PI_t、PI_Init()、PI_Update() —— 直流/电压外环 */
#endif
#ifndef APP_USE_QPR
#define APP_USE_QPR          1   /* QPR_t、QPR_Init()、QPR_Update() —— 交流/电流内环（准比例谐振） */
#endif
#ifndef APP_USE_SIN
#define APP_USE_SIN          1   /* SinGen_t、Sin_Num[3]、SinGen_*() —— 三相正弦发生器 */
#endif
#ifndef APP_USE_FILTER
#define APP_USE_FILTER       1   /* Notch_t、Notch_Init/Update/Reset()、MovingAvg_*、BandPass_* */
#endif

/* --- 板级 Bsp --- */
#ifndef APP_USE_TIMER
#define APP_USE_TIMER        1   /* Bsp_Timer_Get(逻辑编号)、Timer_Set_CCR/Get_ARR/Start/Stop */
#endif
#ifndef APP_USE_MYADC
#define APP_USE_MYADC        1   /* My_ADC（volatile 采样缓冲）、MyADC_Read_Safe/Compensated() */
#endif
#ifndef APP_USE_MYDAC
#define APP_USE_MYDAC        1   
#endif
#ifndef APP_USE_KEY
#define APP_USE_KEY          1   /* Key_Check()、Key_Single_GetNum()、Key_State_Machine()、按键事件位 */
#endif

#ifndef APP_USE_COMPER
#define APP_USE_COMPER          1   /* Key_Check()、Key_Single_GetNum()、Key_State_Machine()、按键事件位 */
#endif

/* --- 硬件驱动 Hardware --- */
#ifndef APP_USE_OLED
#define APP_USE_OLED         1   /* OLED_Clear/Printf/Update/ReverseArea —— 128x64 显示 */
#endif

/* ================= 三、按开关展开为 include =================
 * 预处理器不允许"用宏生成 #include"，所以只能逐条 #if 展开。
 * 好处是：依赖清单是**数据**（上面的宏），这里是它的**展开**，两者一一对应。
 */
#if APP_USE_ALGO_MATH
#include "Algo_Math.h"
#endif
#if APP_USE_ALGO_UTILS
#include "Algo_Utils.h"
#endif
#if APP_USE_PID
#include "Pid.h"
#endif
#if APP_USE_QPR
#include "Qpr.h"
#endif
#if APP_USE_SIN
#include "Sin.h"
#endif
#if APP_USE_FILTER
#include "Filter.h"
#endif
/*板级依赖*/
#if APP_USE_TIMER
#include "Timer.h"
#endif
#if APP_USE_MYADC
#include "MyADC.h"
#endif
#if APP_USE_MYADC
#include "MyDAC.h"
#endif
#if APP_USE_KEY
#include "Key.h"
#endif
#if APP_USE_COMPER
#include "Comper.h"
#endif

#if APP_USE_OLED
#include "OLED.h"
#endif
void APP_Start_Init();
void Key_Task();
#endif /* __APP_DEPS_H__ */
