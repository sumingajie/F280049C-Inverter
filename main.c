#include "driverlib.h"
#include "device.h"
#include "board.h"
#include "MySCI.h"
#include "Key.h"
#include "MyADC.h"
#include "MyDAC.h"
#include "OLED.h"
#include "Timer.h"
#include "Comper.h"

// 全局故障标记，主循环查询使用
uint16_t g_tzOstFlag = 0U;
uint32_t ARR;
float V_Target=3.0f;
//定时器1,2不需要软件清零，由硬件自动置位其标志位为TIF
uint16_t adc_1[6],adc_2[6],adc_3[6];
//如果在中断修改类似于这种全局变量一定要加volatile，且变量最好要初始化
uint32_t Key_Num=1;
void main(void)
{
   /*固定初始化 */
   Device_init(); //系统初始化
   Interrupt_initModule(); //清除所有中断
   Interrupt_initVectorTable();    //中断向量表声明
   DC_DC_init();//不可随意更改位置,要最先初始化
   SysCtl_disablePeripheral(SYSCTL_PERIPH_CLK_TBCLKSYNC);//不用sysconfig配置用这两个函数也可以启动相位对齐！！！推荐使用这种方式！！！
   Board_init(); //外设初始化
   SysCtl_enablePeripheral(SYSCTL_PERIPH_CLK_TBCLKSYNC);

   /* ------------------------------------------------------------------
    * 关闭三个ADC的SOC Burst模式（SysConfig里也已改成false，这里兜底）
    * 原因：SysConfig生成的是 SOCPRIORITY=ADC_PRI_ALL_ROUND_ROBIN(=0)，
    *       即 SOC0~SOC15 共16个槽全部参与轮询；BURSTSIZE(6-1=5) 表示
    *       “一次burst只把轮询指针后面6个槽置为待转换”，于是6个转换会在
    *       16个槽里循环挪动：0~5 / 6~11 / 12,13,14,15,0,1 / 2~7 ...
    *       ADCINT1 的源是 SOC5，SOC5 只在部分burst里被转换，
    *       所以中断间隔变成 3T/3T/2T(600/600/400us) 不固定，采样值也会旧。
    *       关掉burst后：6个SOC都由各自的TRIGSEL(EPWM1_SOCA)在每个周期触发，
    *       顺序固定 SOC0->SOC5，SOC5转换完→ADCINT1，周期恒定。
    * ------------------------------------------------------------------ */
   ADC_disableBurstMode(ADC0_BASE);
   ADC_disableBurstMode(ADC1_BASE);
   ADC_disableBurstMode(ADC2_BASE);

   Key_Init();
   OLED_Init();
   Comper_Init();
   Comper_SetDACVoltage(COMP1_BASE,COMPER_DAC_HIGH,V_Target);
   Comper_SetDACVoltage(COMP2_BASE,COMPER_DAC_HIGH,V_Target);
   Timer_Init();
 
// MySCI_Init(&SCI0,(void *)SCI0_BASE);
   Timer_Set_CCR(&g_pwm[1],EPWM_COUNTER_COMPARE_A,5000);
   // Timer_Set_CCR(&g_pwm[2],EPWM_COUNTER_COMPARE_A,2000);
   // Timer_Set_CCR(&g_pwm[3],EPWM_COUNTER_COMPARE_A,4000);

   ARR=Timer_Get_ARR(&g_pwm[1]);
   CPUTimer_startTimer(CPUTIMER0_BASE);//打开定时器中断
   Interrupt_enableGlobal();//启动CPU总中断
   OLED_Printf(0, 0, OLED_8X16, "Init_OK");
   OLED_Update();

    while(1)
    { 
      //   Key_Num=Key_Single_GetNum();
      //   if(g_tzOstFlag)
      //   {
      //    OLED_Printf(0, 0, OLED_8X16, "I_Overrun");
      //    OLED_Update();      
      //    GPIO_togglePin(LED2);
      //    DEVICE_DELAY_US(200e3);
      //       // 其他故障处理逻辑
      //   }
      //   if(Key_Num == 0)
      //   {
      //    V_Target+=0.1f;
      //    OLED_Printf(0, 16, OLED_8X16, "mode1");
      //    OLED_Update();      
      //    GPIO_togglePin(LED1);
      //   }

      //   if(Key_Num == 1)
      //   {
      //    V_Target-=0.1f;
      //    OLED_Printf(0, 16, OLED_8X16, "mode2");
      //    OLED_Update();      
      //    GPIO_togglePin(LED1);
      //   }
        
      //   if(Key_Num == 2)
      //   {
      //    OLED_Printf(0, 16, OLED_8X16, "mode3");
      //    OLED_Update();      
      //    GPIO_togglePin(LED1);
      //   }
        
      //   if(Key_Num == 3)
      //   {
      //    OLED_Clear();
      //    OLED_Printf(0, 16, OLED_8X16, "mode4");
      //    OLED_Update();  
      //    g_tzOstFlag=0;
      //    GPIO_writePin(LED2, 0U);
      //    Comper_ClearTripFlags(COMP1_BASE,PWM1_BASE);
      //    GPIO_writePin(LED1, 1);
      //   }

   }
}
/*本节讲的主要是将函数放到RAM区加速函数的运行时*/
/*模板如下
#pragma CODE_SECTION(test_fun,"TI.ramfuns");
void test_fun()
{



}
*/

// PWM中断模板
__interrupt void INT_PWM1_ISR(void)
{

   EPWM_clearEventTriggerInterruptFlag(PWM1_BASE);
   Interrupt_clearACKGroup(INT_PWM1_INTERRUPT_ACK_GROUP);
}

__interrupt void INT_PWM1_TZ_ISR(void)
{
    // 1. 读取完整标志，不要提前掩码
    uint16_t tzFlags = EPWM_getTripZoneFlagStatus(EPWM1_BASE);

    // 2. 只做状态标记，不执行任何耗时操作（按键、显示、清锁存全部放主循环）
    if(tzFlags & EPWM_TZ_FLAG_OST)
    {
        GPIO_writePin(LED2, 1U);
        g_tzOstFlag=1;
        // 仅标记故障状态，不要在这里清锁存
    }

    // 3. 清除中断标志（只清 INT 位，不清 OST 锁存）
    // 注意：TZCLR 是 EALLOW 保护的寄存器，直接 HWREGH 写会被硬件忽略，
    //       TZ 中断标志清不掉 → PIE group2 会被反复触发（中断风暴），
    //       CPU 被它占满，ADC 中断的响应时刻就会抖动/丢中断。
    //       必须用 driverlib 函数（内部带 EALLOW）。
    EPWM_clearTripZoneFlag(EPWM1_BASE, EPWM_TZ_INTERRUPT);

    // 4. PIE 组 2 应答，必须执行
    Interrupt_clearACKGroup(INTERRUPT_ACK_GROUP2);
}



__interrupt void INT_ADC0_1_ISR(void)
{
    // 第1步：立刻清中断标志 + PIE应答，彻底避免丢中断
    // 三个ADC的INT1都开了，只有ADC0的PIE被使能；ADC1/ADC2的INT1标志
    // 若不清，会一直常亮（一旦以后在PIE里使能它们就会变成中断风暴）。
    ADC_clearInterruptStatus(ADC0_BASE, ADC_INT_NUMBER1);
    ADC_clearInterruptStatus(ADC1_BASE, ADC_INT_NUMBER1);
    ADC_clearInterruptStatus(ADC2_BASE, ADC_INT_NUMBER1);
    
    Interrupt_clearACKGroup(INTERRUPT_ACK_GROUP1);
    GPIO_togglePin(LED1);
    // 第2步：再读取采样结果、更新DAC
    MyADC_ReadAllSoc(ADC_Rank_0, adc_1);
    MyADC_ReadAllSoc(ADC_Rank_1, adc_2);
    MyADC_ReadAllSoc(ADC_Rank_2, adc_3);
    
    MyDAC_SetValue(DAC1_BASE, adc_1[0]);
    MyDAC_SetValue(DAC2_BASE, adc_1[1]);
}
