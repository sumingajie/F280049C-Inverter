
#include "MyDAC.h"


void MyDAC_SetValue(uint32_t DAC_Base, uint16_t value)
{
    if(value > 4095U)
    {
      value = 4095U;
    }
    DAC_setShadowValue(DAC_Base, value);
}
