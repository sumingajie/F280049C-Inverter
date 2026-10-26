
#include "MyDAC.h"


void MyDAC_SetValue(uint32_t DAC_Base, uint16_t value)
{
    if(value > 4095U)
    {
      value = 4095U;
    }
    DAC_setShadowValue(DAC_Base, value);
}

void MyDAC_Test(void)
{
   MyDAC_SetValue(DAC1_BASE,1500);
   MyDAC_SetValue(DAC2_BASE,2500);
}
