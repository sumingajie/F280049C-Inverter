#include "driverlib.h"
#include "device.h"
#include "board.h"

uint32_t Key_Num=1;
void main(void)
{
    Device_init();
    Interrupt_initModule();
    Interrupt_initVectorTable();
    Board_init();
    Interrupt_enableGlobal();
    while(1)
    {
      //   Key_Num=GPIO_readPin(Key);
      //   if(Key_Num == 0)
      //   {
      //       DEVICE_DELAY_US(20e3);
      //       if(Key_Num == 0)
      //       {
      //       GPIO_writePin(LED4,1);
      //       GPIO_writePin(LED5,1);
      //       }
      //   }
      //   else
      //   {
      //       GPIO_writePin(LED4,0);
      //       GPIO_writePin(LED5,0);
      //   }

      GPIO_togglePin(LED1);
      GPIO_togglePin(LED2);
      DEVICE_DELAY_US(200e3);
    }
}

