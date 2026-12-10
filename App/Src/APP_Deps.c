/*
 * App 层装配与主循环任务（App 层）：上电初始化、按键任务、PWM 中断回调。
 *
 * 定位：本文件是"接线板"——把板级驱动（Key/OLED/Comper/Timer）和业务模块（DCAC）
 *       按正确的先后顺序接起来，自己不含控制算法。
 *
 * ⚠ 四条必须记住的约定：
 *   1. 上电顺序有依赖：Timer_Init() 必须在 DCAC_Single_Init() 之前，
 *      因为后者要读 TBPRD 算 half_arr，读早了拿到的是 0。
 *   2. g_runFlag 是"中断只读、按键写"的开关：置 1 才开始跑闭环，
 *      所以任何启停动作都要走 Key3_Task()，不要直接改寄存器。
 *   3. 在中断里被改写的全局量必须加 volatile（V_target / g_runFlag 都加了），
 *      否则主循环里的判断可能被编译器优化掉。
 *   4. INT_PWM1_ISR() 里只做闭环和清标志，OLED、延时、printf 一律不许进中断。
 */

#include "App_Deps.h"
#include "DCAC.h"

// 如果在中断修改类似于这种全局变量一定要加volatile，且变量最好要初始化
uint32_t Key_Num = 1;              /* 最近一次按键编号，Key_Task() 每圈刷新 */
volatile float V_target = 0.8f;    /* 电流/电压给定，按键 1/2 加减，中断里读 */
DCAC_Handle_t DCAC_Single;         /* 单相逆变句柄（ARR、half_arr、误差等都在里面） */
extern volatile uint16_t g_tzOstFlag;   /* 跳闸锁停标志，由保护链路置位 */


/*===== 新增：DCAC 启停标志位  0 = 停止(OFF)，1 = 启动(ON) =====*/
volatile uint8_t g_runFlag = 0;    /* 中断只读、按键写，改它等于启停整机 */

/*======================================应用层初始化====================================================*/
/**
 * @brief  App 层统一上电初始化：板级驱动 → 保护阈值 → 业务模块 → 开按键节拍。
 * @note   顺序有依赖，别随手调换：
 *         1) Key/OLED/Comper 先起来，屏幕能显示、保护已就绪；
 *         2) Comper_SetDACVoltage 给两路比较器各下 3.0 V 阈值（过流门限）；
 *         3) Timer_Init 装配 ePWM 句柄 —— 必须在 DCAC_Single_Init 之前，
 *            否则 DCAC 读到的 TBPRD 是 0，half_arr 也就是 0；
 *         4) 先把 PWM2/PWM3 移相清零并停波，再初始化 DCAC，最后才启动按键定时器。
 * @note   中间两处 DEVICE_DELAY_US / OLED_Update 是为了让人看到 "Init_OK"，
 *         只能在上电阶段用，不要搬进中断或控制环。
 * @return 无。
 */
void APP_Start_Init()
{
/*板级驱动初始化*/
    Key_Init();
    OLED_Init();
    Comper_Init();
    Comper_SetDACVoltage(COMP1_BASE,COMPER_DAC_HIGH,3.0f);
    Comper_SetDACVoltage(COMP2_BASE,COMPER_DAC_HIGH,3.0f);
    Timer_Init();
    Timer_SetPhaseDeg(&g_pwm[2],0);
    Timer_SetPhaseDeg(&g_pwm[3],0);

    Timer_Stop(&g_pwm[1]);
    Timer_Stop(&g_pwm[2]);
   //  Timer_Set_CCR(&g_pwm[1],EPWM_COUNTER_COMPARE_A,2500);
   //  Timer_Set_CCR(&g_pwm[2],EPWM_COUNTER_COMPARE_A,2500);
   //  Timer_Set_CCR(&g_pwm[3],EPWM_COUNTER_COMPARE_A,2500);

/*应用层初始化*/
    DCAC_Single_Init(&DCAC_Single);
    Comper_ClearTripFlags(COMP1_BASE,PWM1_BASE);
    OLED_Printf(0, 0, OLED_8X16, "Init_OK");
    OLED_Update();
    DEVICE_DELAY_US(200e3);
    OLED_Update();
   //  Comper_ForceOSTTrip(COMP1_BASE);
    CPUTimer_startTimer(Key_Timer_BASE);
}
/*======================================中断回调====================================================*/
/**
 * @brief  PWM1 中断里的闭环调用（控制节拍，10 kHz）。
 * @note   g_runFlag 为 0 时直接返回，等于"封波 + 不算控制"；
 *         置 1 后每拍调一次 DCAC_Single_Phase_Subordinate()，用 V_target 当电流给定。
 * @note   本函数在中断上下文里，只能放纯计算；OLED/延时/DAC 调试之外的外设访问都要慎重。
 * @return 无。
 */
void TI_PWM1_Callback(void)
{
/*===== 改动：只有启动标志置位时才运行 DCAC 调节 =====*/
    if (g_runFlag)
   {
      DCAC_Single_Phase_Subordinate(&DCAC_Single, V_target);
   }

}
/*======================================按键任务====================================================*/
/**
 * @brief  按键 1：给定 V_target 加 0.1 并刷新屏显。
 * @note   加完立刻用 clamp_f32 钳到 [0, 30]，所以长按到顶就停住，不会溢出；
 *         步长 0.1 是调试手感，要粗调就把下面注释的那行 1.0 放开。
 * @return 无。
 */
void Key1_Task()
{
    V_target+=0.1f;
    // V_target+=1.0f;
    V_target=clamp_f32(V_target,0,30);
    OLED_ShowFloatNum(72, 0, V_target, 2, 1, OLED_8X16);
    OLED_Update();
}
/**
 * @brief  按键 2：给定 V_target 减 0.1 并刷新屏显。
 * @note   与 Key1_Task 对称，同样钳在 [0, 30]；两键共用同一个 V_target，
 *         所以中断里可能读到"减到一半"的值 —— 这个量是慢变量，允许。
 * @return 无。
 */
void Key2_Task()
{
    V_target-=0.1f;
    // V_target-=1.0f;
    V_target=clamp_f32(V_target,0,30);
    OLED_ShowFloatNum(72, 0, V_target, 2, 1, OLED_8X16);
    OLED_Update();
}

/**
 * @brief  按键 3：启停开关 —— 取反 g_runFlag，并按新状态开/停 PWM1、PWM2。
 * @note   顺序是关键：先定 g_runFlag，再动 PWM。
 *         "开"的时候，g_runFlag 置 1 之后中断立刻开始跑闭环，所以之前的状态必须干净；
 *         "停"的时候先封波，再让中断自然退出，避免最后一拍还在算但输出已被掐断。
 * @note   ⚠ 函数体里那两句行内注释的方向写反了（if 分支里写的是 ON -> OFF），
 *         以代码为准：g_runFlag 为真 → Timer_Start，为假 → Timer_Stop。
 * @return 无。
 */
void Key3_Task()
{
  g_runFlag = !g_runFlag;
  if (g_runFlag)
  {
   /* ON -> OFF：先清运行标志（中断侧就不再调用 UpdateISR 喂数了），
      再把 RMS 窗口和输出一起清掉，OLED 上直接归零，不留上一次的残值 */
  Timer_Start(&g_pwm[1]);
  Timer_Start(&g_pwm[2]);
  }  
  else
  {
  /* OFF -> ON：清零必须放在 g_runFlag 置 1 之前。
  顺序反过来，中断会在清零前后穿插喂数，把关断前的残窗和启动后的新数据
  拼在同一个窗口里，第一个窗口的读数偏差可达 40% */
  Timer_Stop(&g_pwm[1]);
  Timer_Stop(&g_pwm[2]);
  }
}


/**
 * @brief  按键 4：清屏 + 解除保护锁停（清 TripZone 标志、清 g_tzOstFlag）+ 翻转 LED1。
 * @note   这是"故障复位"入口：OSHT 是锁存的，跳闸后必须靠这里才能恢复输出；
 *         清完标志如果故障还在，保护会立刻重新置位 —— 这属于正常现象，不是没清掉。
 * @note   OLED_Clear() 之后必须跟一次 OLED_Update() 才真正刷到屏上。
 * @return 无。
 */
void Key4_Task()
{
    OLED_Clear();
    OLED_Update();
    g_tzOstFlag=0;
    Comper_ClearTripFlags(COMP1_BASE,PWM1_BASE);
    GPIO_togglePin(LED1);
}
/**
 * @brief  主循环按键任务：刷新 OLED 状态栏 → 取一个单击事件 → 分发到 Key1~Key4_Task。
 * @note   每圈开头先把 ON/OFF、给定值、标题刷一遍，所以按下按键时的屏幕反馈
 *         依赖的是"下一次进本函数"，不是按键里那次刷新。
 * @note   事件来源是 Key_Single_GetNum()：无按键时返回 KEY_MAX_CNT+1（= 5），
 *         四个分支都不命中，等价于空跑。
 * @note   本函数在**主循环**里，OLED 的 I2C 传输会耗时几百微秒到几毫秒，
 *         绝对不要搬到 PWM 中断里。
 * @return 无。
 */
void Key_Task()
{    
   if (g_runFlag)
    {    
    OLED_Printf(72, 48, OLED_8X16, "ON ");
    }
    else
    {    
    OLED_Printf(72, 48, OLED_8X16, "OFF");
    }
    
    OLED_Printf(0, 0, OLED_8X16, "I_target:");
    OLED_ShowFloatNum(72, 0, V_target, 2, 1, OLED_8X16);
    OLED_Printf(0, 48, OLED_8X16, "DCAC:");
    OLED_Update(); 

    Key_Num=Key_Single_GetNum();
    if(Key_Num == 0)     { Key1_Task();}
    else if(Key_Num == 1){ Key2_Task();}
    else if(Key_Num == 2){ Key3_Task();}
    else if(Key_Num == 3){ Key4_Task();}
}
// PWM中断模板
/**
 * @brief  PWM1 中断入口：跑闭环 → 清 ePWM 中断标志 → 清 PIE 应答。
 * @note   两个清标志缺一不可：EPWM_clearEventTriggerInterruptFlag 清的是外设侧 ETFLG，
 *         Interrupt_clearACKGroup 清的是 PIE 侧应答；只清一个会导致"只进一次中断"。
 * @note   清标志放在闭环之后，保证本拍的 CCR 已经写完再允许下一拍进入。
 * @return 无。
 */
__interrupt void INT_PWM1_ISR(void)
{
    TI_PWM1_Callback();
    EPWM_clearEventTriggerInterruptFlag(PWM1_BASE);
    Interrupt_clearACKGroup(INT_PWM1_INTERRUPT_ACK_GROUP);
}
