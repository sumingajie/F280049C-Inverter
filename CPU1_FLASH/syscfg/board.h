/*
 * Copyright (c) 2020 Texas Instruments Incorporated - http://www.ti.com
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 *
 * *  Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 *
 * *  Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 *
 * *  Neither the name of Texas Instruments Incorporated nor the names of
 *    its contributors may be used to endorse or promote products derived
 *    from this software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
 * AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO,
 * THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER OR
 * CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS;
 * OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR
 * OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE,
 * EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 *
 */

#ifndef BOARD_H
#define BOARD_H

//*****************************************************************************
//
// If building with a C++ compiler, make all of the definitions in this header
// have a C binding.
//
//*****************************************************************************
#ifdef __cplusplus
extern "C"
{
#endif

//
// Included Files
//

#include "driverlib.h"
#include "device.h"

//*****************************************************************************
//
// PinMux Configurations
//
//*****************************************************************************

//
// EPWM1 -> PWM1 Pinmux
//
//
// EPWM1_A - GPIO Settings
//
#define GPIO_PIN_EPWM1_A 0
#define PWM1_EPWMA_GPIO 0
#define PWM1_EPWMA_PIN_CONFIG GPIO_0_EPWM1_A
//
// EPWM1_B - GPIO Settings
//
#define GPIO_PIN_EPWM1_B 1
#define PWM1_EPWMB_GPIO 1
#define PWM1_EPWMB_PIN_CONFIG GPIO_1_EPWM1_B

//
// EPWM2 -> PWM2 Pinmux
//
//
// EPWM2_A - GPIO Settings
//
#define GPIO_PIN_EPWM2_A 2
#define PWM2_EPWMA_GPIO 2
#define PWM2_EPWMA_PIN_CONFIG GPIO_2_EPWM2_A
//
// EPWM2_B - GPIO Settings
//
#define GPIO_PIN_EPWM2_B 3
#define PWM2_EPWMB_GPIO 3
#define PWM2_EPWMB_PIN_CONFIG GPIO_3_EPWM2_B

//
// EPWM3 -> PWM3 Pinmux
//
//
// EPWM3_A - GPIO Settings
//
#define GPIO_PIN_EPWM3_A 4
#define PWM3_EPWMA_GPIO 4
#define PWM3_EPWMA_PIN_CONFIG GPIO_4_EPWM3_A
//
// EPWM3_B - GPIO Settings
//
#define GPIO_PIN_EPWM3_B 5
#define PWM3_EPWMB_GPIO 5
#define PWM3_EPWMB_PIN_CONFIG GPIO_5_EPWM3_B
//
// GPIO33 - GPIO Settings
//
#define LED1_GPIO_PIN_CONFIG GPIO_33_GPIO33
//
// GPIO25 - GPIO Settings
//
#define LED2_GPIO_PIN_CONFIG GPIO_25_GPIO25
//
// GPIO59 - GPIO Settings
//
#define Key1_GPIO_PIN_CONFIG GPIO_59_GPIO59
//
// GPIO34 - GPIO Settings
//
#define Key2_GPIO_PIN_CONFIG GPIO_34_GPIO34
//
// GPIO58 - GPIO Settings
//
#define Key3_GPIO_PIN_CONFIG GPIO_58_GPIO58
//
// GPIO40 - GPIO Settings
//
#define Key4_GPIO_PIN_CONFIG GPIO_40_GPIO40

//
// I2CA -> I2C0 Pinmux
//
//
// I2CA_SDA - GPIO Settings
//
#define GPIO_PIN_I2CA_SDA 26
#define I2C0_I2CSDA_GPIO 26
#define I2C0_I2CSDA_PIN_CONFIG GPIO_26_I2CA_SDA
//
// I2CA_SCL - GPIO Settings
//
#define GPIO_PIN_I2CA_SCL 27
#define I2C0_I2CSCL_GPIO 27
#define I2C0_I2CSCL_PIN_CONFIG GPIO_27_I2CA_SCL

//
// SCIA -> SCI0 Pinmux
//
//
// SCIA_RX - GPIO Settings
//
#define GPIO_PIN_SCIA_RX 28
#define SCI0_SCIRX_GPIO 28
#define SCI0_SCIRX_PIN_CONFIG GPIO_28_SCIA_RX
//
// SCIA_TX - GPIO Settings
//
#define GPIO_PIN_SCIA_TX 29
#define SCI0_SCITX_GPIO 29
#define SCI0_SCITX_PIN_CONFIG GPIO_29_SCIA_TX

//*****************************************************************************
//
// ADC Configurations
//
//*****************************************************************************
#define ADC0_BASE ADCA_BASE
#define ADC0_RESULT_BASE ADCARESULT_BASE
#define ADC0_SOC0 ADC_SOC_NUMBER0
#define ADC0_FORCE_SOC0 ADC_FORCE_SOC0
#define ADC0_SAMPLE_WINDOW_SOC0 230
#define ADC0_TRIGGER_SOURCE_SOC0 ADC_TRIGGER_EPWM1_SOCA
#define ADC0_CHANNEL_SOC0 ADC_CH_ADCIN3
#define ADC0_SOC1 ADC_SOC_NUMBER1
#define ADC0_FORCE_SOC1 ADC_FORCE_SOC1
#define ADC0_SAMPLE_WINDOW_SOC1 230
#define ADC0_TRIGGER_SOURCE_SOC1 ADC_TRIGGER_EPWM1_SOCA
#define ADC0_CHANNEL_SOC1 ADC_CH_ADCIN4
#define ADC0_SOC2 ADC_SOC_NUMBER2
#define ADC0_FORCE_SOC2 ADC_FORCE_SOC2
#define ADC0_SAMPLE_WINDOW_SOC2 200
#define ADC0_TRIGGER_SOURCE_SOC2 ADC_TRIGGER_EPWM1_SOCA
#define ADC0_CHANNEL_SOC2 ADC_CH_ADCIN5
#define ADC0_SOC3 ADC_SOC_NUMBER3
#define ADC0_FORCE_SOC3 ADC_FORCE_SOC3
#define ADC0_SAMPLE_WINDOW_SOC3 230
#define ADC0_TRIGGER_SOURCE_SOC3 ADC_TRIGGER_EPWM1_SOCA
#define ADC0_CHANNEL_SOC3 ADC_CH_ADCIN6
#define ADC0_SOC4 ADC_SOC_NUMBER4
#define ADC0_FORCE_SOC4 ADC_FORCE_SOC4
#define ADC0_SAMPLE_WINDOW_SOC4 230
#define ADC0_TRIGGER_SOURCE_SOC4 ADC_TRIGGER_EPWM1_SOCA
#define ADC0_CHANNEL_SOC4 ADC_CH_ADCIN8
#define ADC0_SOC5 ADC_SOC_NUMBER5
#define ADC0_FORCE_SOC5 ADC_FORCE_SOC5
#define ADC0_SAMPLE_WINDOW_SOC5 230
#define ADC0_TRIGGER_SOURCE_SOC5 ADC_TRIGGER_EPWM1_SOCA
#define ADC0_CHANNEL_SOC5 ADC_CH_ADCIN9
void ADC0_init();

#define ADC1_BASE ADCB_BASE
#define ADC1_RESULT_BASE ADCBRESULT_BASE
#define ADC1_SOC0 ADC_SOC_NUMBER0
#define ADC1_FORCE_SOC0 ADC_FORCE_SOC0
#define ADC1_SAMPLE_WINDOW_SOC0 230
#define ADC1_TRIGGER_SOURCE_SOC0 ADC_TRIGGER_EPWM1_SOCA
#define ADC1_CHANNEL_SOC0 ADC_CH_ADCIN0
#define ADC1_SOC1 ADC_SOC_NUMBER1
#define ADC1_FORCE_SOC1 ADC_FORCE_SOC1
#define ADC1_SAMPLE_WINDOW_SOC1 230
#define ADC1_TRIGGER_SOURCE_SOC1 ADC_TRIGGER_EPWM1_SOCA
#define ADC1_CHANNEL_SOC1 ADC_CH_ADCIN1
#define ADC1_SOC2 ADC_SOC_NUMBER2
#define ADC1_FORCE_SOC2 ADC_FORCE_SOC2
#define ADC1_SAMPLE_WINDOW_SOC2 230
#define ADC1_TRIGGER_SOURCE_SOC2 ADC_TRIGGER_EPWM1_SOCA
#define ADC1_CHANNEL_SOC2 ADC_CH_ADCIN2
#define ADC1_SOC3 ADC_SOC_NUMBER3
#define ADC1_FORCE_SOC3 ADC_FORCE_SOC3
#define ADC1_SAMPLE_WINDOW_SOC3 230
#define ADC1_TRIGGER_SOURCE_SOC3 ADC_TRIGGER_EPWM1_SOCA
#define ADC1_CHANNEL_SOC3 ADC_CH_ADCIN3
#define ADC1_SOC4 ADC_SOC_NUMBER4
#define ADC1_FORCE_SOC4 ADC_FORCE_SOC4
#define ADC1_SAMPLE_WINDOW_SOC4 230
#define ADC1_TRIGGER_SOURCE_SOC4 ADC_TRIGGER_EPWM1_SOCA
#define ADC1_CHANNEL_SOC4 ADC_CH_ADCIN4
#define ADC1_SOC5 ADC_SOC_NUMBER5
#define ADC1_FORCE_SOC5 ADC_FORCE_SOC5
#define ADC1_SAMPLE_WINDOW_SOC5 230
#define ADC1_TRIGGER_SOURCE_SOC5 ADC_TRIGGER_EPWM1_SOCA
#define ADC1_CHANNEL_SOC5 ADC_CH_ADCIN6
void ADC1_init();

#define ADC2_BASE ADCC_BASE
#define ADC2_RESULT_BASE ADCCRESULT_BASE
#define ADC2_SOC0 ADC_SOC_NUMBER0
#define ADC2_FORCE_SOC0 ADC_FORCE_SOC0
#define ADC2_SAMPLE_WINDOW_SOC0 230
#define ADC2_TRIGGER_SOURCE_SOC0 ADC_TRIGGER_EPWM1_SOCA
#define ADC2_CHANNEL_SOC0 ADC_CH_ADCIN0
#define ADC2_SOC1 ADC_SOC_NUMBER1
#define ADC2_FORCE_SOC1 ADC_FORCE_SOC1
#define ADC2_SAMPLE_WINDOW_SOC1 230
#define ADC2_TRIGGER_SOURCE_SOC1 ADC_TRIGGER_EPWM1_SOCA
#define ADC2_CHANNEL_SOC1 ADC_CH_ADCIN1
#define ADC2_SOC2 ADC_SOC_NUMBER2
#define ADC2_FORCE_SOC2 ADC_FORCE_SOC2
#define ADC2_SAMPLE_WINDOW_SOC2 230
#define ADC2_TRIGGER_SOURCE_SOC2 ADC_TRIGGER_EPWM1_SOCA
#define ADC2_CHANNEL_SOC2 ADC_CH_ADCIN2
#define ADC2_SOC3 ADC_SOC_NUMBER3
#define ADC2_FORCE_SOC3 ADC_FORCE_SOC3
#define ADC2_SAMPLE_WINDOW_SOC3 230
#define ADC2_TRIGGER_SOURCE_SOC3 ADC_TRIGGER_EPWM1_SOCA
#define ADC2_CHANNEL_SOC3 ADC_CH_ADCIN3
#define ADC2_SOC4 ADC_SOC_NUMBER4
#define ADC2_FORCE_SOC4 ADC_FORCE_SOC4
#define ADC2_SAMPLE_WINDOW_SOC4 230
#define ADC2_TRIGGER_SOURCE_SOC4 ADC_TRIGGER_EPWM1_SOCA
#define ADC2_CHANNEL_SOC4 ADC_CH_ADCIN4
#define ADC2_SOC5 ADC_SOC_NUMBER5
#define ADC2_FORCE_SOC5 ADC_FORCE_SOC5
#define ADC2_SAMPLE_WINDOW_SOC5 230
#define ADC2_TRIGGER_SOURCE_SOC5 ADC_TRIGGER_EPWM1_SOCA
#define ADC2_CHANNEL_SOC5 ADC_CH_ADCIN5
void ADC2_init();


//*****************************************************************************
//
// ASYSCTL Configurations
//
//*****************************************************************************

//*****************************************************************************
//
// CMPSS Configurations
//
//*****************************************************************************
#define COMP1_BASE CMPSS1_BASE
#define COMP1_H_BASE CMPSS1_BASE    
#define COMP1_LOW_COMP_BASE CMPSS1_BASE    
#define COMP1_CMPHPMUX_SELECT ASYSCTL_CMPHPMUX_SELECT_1
#define COMP1_CMPLPMUX_SELECT ASYSCTL_CMPLPMUX_SELECT_1
void COMP1_init();
#define COMP2_BASE CMPSS2_BASE
#define COMP2_H_BASE CMPSS2_BASE    
#define COMP2_LOW_COMP_BASE CMPSS2_BASE    
#define COMP2_CMPHPMUX_SELECT ASYSCTL_CMPHPMUX_SELECT_2
#define COMP2_CMPLPMUX_SELECT ASYSCTL_CMPLPMUX_SELECT_2
void COMP2_init();

//*****************************************************************************
//
// CPUTIMER Configurations
//
//*****************************************************************************
#define Key_Timer_BASE CPUTIMER0_BASE
void Key_Timer_init();

//*****************************************************************************
//
// DAC Configurations
//
//*****************************************************************************
#define DAC1_BASE DACA_BASE
void DAC1_init();
#define DAC2_BASE DACB_BASE
void DAC2_init();

//*****************************************************************************
//
// DCDC Configurations
//
//*****************************************************************************

//*****************************************************************************
//
// EPWM Configurations
//
//*****************************************************************************
#define PWM1_BASE EPWM1_BASE
#define PWM1_TBPRD 5000
#define PWM1_COUNTER_MODE EPWM_COUNTER_MODE_UP_DOWN
#define PWM1_TBPHS 0
#define PWM1_CMPA 0
#define PWM1_CMPB 0
#define PWM1_CMPC 0
#define PWM1_CMPD 0
#define PWM1_DBRED 15
#define PWM1_DBFED 15
#define PWM1_TZA_ACTION EPWM_TZ_ACTION_HIGH_Z
#define PWM1_TZB_ACTION EPWM_TZ_ACTION_HIGH_Z
#define PWM1_OSHT_SOURCES (EPWM_TZ_SIGNAL_DCAEVT1 | EPWM_TZ_SIGNAL_DCBEVT1)
#define PWM1_CBC_SOURCES (EPWM_TZ_SIGNAL_DCAEVT2 | EPWM_TZ_SIGNAL_DCBEVT2)
#define PWM1_TZ_INTERRUPT_SOURCES EPWM_TZ_INTERRUPT_OST
#define PWM1_INTERRUPT_SOURCE EPWM_INT_TBCTR_PERIOD
#define PWM2_BASE EPWM2_BASE
#define PWM2_TBPRD 5000
#define PWM2_COUNTER_MODE EPWM_COUNTER_MODE_UP_DOWN
#define PWM2_TBPHS 6667
#define PWM2_CMPA 0
#define PWM2_CMPB 0
#define PWM2_CMPC 0
#define PWM2_CMPD 0
#define PWM2_DBRED 15
#define PWM2_DBFED 15
#define PWM2_TZA_ACTION EPWM_TZ_ACTION_HIGH_Z
#define PWM2_TZB_ACTION EPWM_TZ_ACTION_HIGH_Z
#define PWM2_INTERRUPT_SOURCE EPWM_INT_TBCTR_DISABLED
#define PWM3_BASE EPWM3_BASE
#define PWM3_TBPRD 5000
#define PWM3_COUNTER_MODE EPWM_COUNTER_MODE_UP_DOWN
#define PWM3_TBPHS 3333
#define PWM3_CMPA 0
#define PWM3_CMPB 0
#define PWM3_CMPC 0
#define PWM3_CMPD 0
#define PWM3_DBRED 20
#define PWM3_DBFED 20
#define PWM3_TZA_ACTION EPWM_TZ_ACTION_HIGH_Z
#define PWM3_TZB_ACTION EPWM_TZ_ACTION_HIGH_Z
#define PWM3_OSHT_SOURCES (EPWM_TZ_SIGNAL_DCAEVT1 | EPWM_TZ_SIGNAL_DCBEVT1)
#define PWM3_CBC_SOURCES (EPWM_TZ_SIGNAL_DCAEVT2 | EPWM_TZ_SIGNAL_DCBEVT2)
#define PWM3_INTERRUPT_SOURCE EPWM_INT_TBCTR_DISABLED

//*****************************************************************************
//
// EPWMXBAR Configurations
//
//*****************************************************************************
void PWM_XBAR1_init();
#define PWM_XBAR1 XBAR_TRIP4
#define PWM_XBAR1_ENABLED_MUXES (XBAR_MUX00)
void PWM_XBAR2_init();
#define PWM_XBAR2 XBAR_TRIP5
#define PWM_XBAR2_ENABLED_MUXES (XBAR_MUX02)

//*****************************************************************************
//
// GPIO Configurations
//
//*****************************************************************************
#define LED1 33
void LED1_init();
#define LED2 25
void LED2_init();
#define Key1 59
void Key1_init();
#define Key2 34
void Key2_init();
#define Key3 58
void Key3_init();
#define Key4 40
void Key4_init();

//*****************************************************************************
//
// I2C Configurations
//
//*****************************************************************************
#define I2C0_BASE I2CA_BASE
#define I2C0_BITRATE 400000
#define I2C0_TARGET_ADDRESS 0
#define I2C0_OWN_ADDRESS 0
#define I2C0_MODULE_CLOCK_FREQUENCY 10000000
void I2C0_init();

//*****************************************************************************
//
// INTERRUPT Configurations
//
//*****************************************************************************

// Interrupt Settings for INT_ADC0_1
// ISR need to be defined for the registered interrupts
#define INT_ADC0_1 INT_ADCA1
#define INT_ADC0_1_INTERRUPT_ACK_GROUP INTERRUPT_ACK_GROUP1
extern __interrupt void INT_ADC0_1_ISR(void);

// Interrupt Settings for INT_Key_Timer
// ISR need to be defined for the registered interrupts
#define INT_Key_Timer INT_TIMER0
#define INT_Key_Timer_INTERRUPT_ACK_GROUP INTERRUPT_ACK_GROUP1
extern __interrupt void INT_Key_Timer_ISR(void);

// Interrupt Settings for INT_PWM1
// ISR need to be defined for the registered interrupts
#define INT_PWM1 INT_EPWM1
#define INT_PWM1_INTERRUPT_ACK_GROUP INTERRUPT_ACK_GROUP3
extern __interrupt void INT_PWM1_ISR(void);

// Interrupt Settings for INT_PWM1_TZ
// ISR need to be defined for the registered interrupts
#define INT_PWM1_TZ INT_EPWM1_TZ
#define INT_PWM1_TZ_INTERRUPT_ACK_GROUP INTERRUPT_ACK_GROUP2
extern __interrupt void INT_PWM1_TZ_ISR(void);

// Interrupt Settings for INT_SCI0_RX
// ISR need to be defined for the registered interrupts
#define INT_SCI0_RX INT_SCIA_RX
#define INT_SCI0_RX_INTERRUPT_ACK_GROUP INTERRUPT_ACK_GROUP9
extern __interrupt void INT_SCI0_RX_ISR(void);

//*****************************************************************************
//
// SCI Configurations
//
//*****************************************************************************
#define SCI0_BASE SCIA_BASE
#define SCI0_BAUDRATE 115200
#define SCI0_CONFIG_WLEN SCI_CONFIG_WLEN_8
#define SCI0_CONFIG_STOP SCI_CONFIG_STOP_ONE
#define SCI0_CONFIG_PAR SCI_CONFIG_PAR_NONE
void SCI0_init();

//*****************************************************************************
//
// SYNC Scheme Configurations
//
//*****************************************************************************

//*****************************************************************************
//
// Board Configurations
//
//*****************************************************************************
void	Board_init();
void	ADC_init();
void	ASYSCTL_init();
void	CMPSS_init();
void	CPUTIMER_init();
void	DAC_init();
void	DC_DC_init();
void	EPWM_init();
void	EPWMXBAR_init();
void	GPIO_init();
void	I2C_init();
void	INTERRUPT_init();
void	SCI_init();
void	SYNC_init();
void	PinMux_init();

//*****************************************************************************
//
// Mark the end of the C bindings section for C++ compilers.
//
//*****************************************************************************
#ifdef __cplusplus
}
#endif

#endif  // end of BOARD_H definition
