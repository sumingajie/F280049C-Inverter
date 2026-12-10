#include "App_Deps.h"
#include "DCAC.h"

// 如果在中断修改类似于这种全局变量一定要加volatile，且变量最好要初始化
uint32_t Key_Num = 1;
volatile float V_target = 0.8f;
DCAC_Handle_t DCAC_Single;
extern volatile uint16_t g_tzOstFlag;


/*===== 新增：DCAC 启停标志位  0 = 停止(OFF)，1 = 启动(ON) =====*/
volatile uint8_t g_runFlag = 0;

/*======================================应用层初始化====================================================*/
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
void TI_PWM1_Callback(void)
{
/*===== 改动：只有启动标志置位时才运行 DCAC 调节 =====*/
    if (g_runFlag)
   {
      DCAC_Single_Phase_Subordinate(&DCAC_Single, V_target);
   }

}
/*======================================按键任务====================================================*/
void Key1_Task()
{
    V_target+=0.1f;
    // V_target+=1.0f;
    V_target=clamp_f32(V_target,0,30);
    OLED_ShowFloatNum(72, 0, V_target, 2, 1, OLED_8X16);
    OLED_Update();
}
void Key2_Task()
{
    V_target-=0.1f;
    // V_target-=1.0f;
    V_target=clamp_f32(V_target,0,30);
    OLED_ShowFloatNum(72, 0, V_target, 2, 1, OLED_8X16);
    OLED_Update();
}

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


void Key4_Task()
{
    OLED_Clear();
    OLED_Update();
    g_tzOstFlag=0;
    Comper_ClearTripFlags(COMP1_BASE,PWM1_BASE);
    GPIO_togglePin(LED1);
}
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
__interrupt void INT_PWM1_ISR(void)
{
    TI_PWM1_Callback();
    EPWM_clearEventTriggerInterruptFlag(PWM1_BASE);
    Interrupt_clearACKGroup(INT_PWM1_INTERRUPT_ACK_GROUP);
}
