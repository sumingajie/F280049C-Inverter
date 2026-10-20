#include "driverlib.h"
#include "device.h"
#include "board.h"
#include "MySCI.h"
#include "Key.h"
/*本节讲的主要是将函数放到RAM区加速函数的运行时*/
/*模板如下
#pragma CODE_SECTION(test_fun,"TI.ramfuns");

void test_fun()
{



}
*/
uint8_t TX_Data[16]={0x11,0x22,0x33,0x44,0x55,0x66,0x77,0x88,0x99,0xaa};
//定时器0必须得软件清零，其进入中断的触发信号未接入TIF模块故而只能够软件清除
__interrupt void INT_Key_Timer_ISR(void)
{
   static uint16_t tick = 0;
   if (++tick >= 20)
   {
   tick = 0;
   Key_State_Machine();
   }
   Interrupt_clearACKGroup(INTERRUPT_ACK_GROUP1);//清除标志位
}
//定时器1,2不需要软件清零，由硬件自动置位其标志位为TIF


//如果在中断修改类似于这种全局变量一定要加volatile，且变量最好要初始化
volatile uint32_t Key_Num=1;
void main(void)
{
   /*固定初始化 */
   Device_init(); //系统初始化
   Interrupt_initModule(); //清除所有中断
   Interrupt_initVectorTable();    //中断向量表声明
   DC_DC_init();
   Board_init(); //外设初始化
   Key_Init();
//    MySCI_Init(&SCI0,(void *)SCI0_BASE);
    CPUTimer_startTimer(CPUTIMER0_BASE);//打开定时器
//    SCI0.Write(&SCI0,TX_Data,10);
   Interrupt_enableGlobal();//启动CPU总中断
    while(1)
    {
      // MySCI_Check_Error(&SCI0);
      
        Key_Num=Key_Check(3,Key_Single);
        if(Key_Num == 1)
        {
         GPIO_togglePin(LED1);
        }


      // GPIO_togglePin(LED1);

      // GPIO_togglePin(LED2);
      // DEVICE_DELAY_US(200e3);
    }
}

