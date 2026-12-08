/***********************************************************************************************************************
* DISCLAIMER
* This software is supplied by Renesas Electronics Corporation and is only intended for use with Renesas products.
* No other uses are authorized. This software is owned by Renesas Electronics Corporation and is protected under all
* applicable laws, including copyright laws. 
* THIS SOFTWARE IS PROVIDED "AS IS" AND RENESAS MAKES NO WARRANTIES REGARDING THIS SOFTWARE, WHETHER EXPRESS, IMPLIED
* OR STATUTORY, INCLUDING BUT NOT LIMITED TO WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND
* NON-INFRINGEMENT.  ALL SUCH WARRANTIES ARE EXPRESSLY DISCLAIMED.TO THE MAXIMUM EXTENT PERMITTED NOT PROHIBITED BY
* LAW, NEITHER RENESAS ELECTRONICS CORPORATION NOR ANY OF ITS AFFILIATED COMPANIES SHALL BE LIABLE FOR ANY DIRECT,
* INDIRECT, SPECIAL, INCIDENTAL OR CONSEQUENTIAL DAMAGES FOR ANY REASON RELATED TO THIS SOFTWARE, EVEN IF RENESAS OR
* ITS AFFILIATES HAVE BEEN ADVISED OF THE POSSIBILITY OF SUCH DAMAGES.
* Renesas reserves the right, without notice, to make changes to this software and to discontinue the availability 
* of this software. By using this software, you agree to the additional terms and conditions found by accessing the 
* following link:
* http://www.renesas.com/disclaimer
*
* Copyright (C) 2011, 2025 Renesas Electronics Corporation. All rights reserved.
***********************************************************************************************************************/

/***********************************************************************************************************************
* File Name    : r_cg_timer_user.c
* Version      : CodeGenerator for RL78/G14 V2.05.09.01 [28 Apr 2025]
* Device(s)    : R5F104AA
* Tool-Chain   : CCRL
* Description  : This file implements device driver for TAU module.
* Creation Date: 6/2/2026
***********************************************************************************************************************/

/***********************************************************************************************************************
Includes
***********************************************************************************************************************/
#include "r_cg_macrodriver.h"
#include "r_cg_timer.h"
/* Start user code for include. Do not edit comment generated here */
#define NUM_PREAMBLE	20
#define NUM_DATA		60
#define TE_MIN			140
#define TE_MAX			320
#include "r_cg_adc.h"
#include "r_cg_port.h"
/* End user code. Do not edit comment generated here */
#include "r_cg_userdefine.h"

/***********************************************************************************************************************
Pragma directive
***********************************************************************************************************************/
#pragma interrupt r_tau0_channel0_interrupt(vect=INTTM00)
#pragma interrupt r_tau0_channel1_interrupt(vect=INTTM01)
#pragma interrupt r_tau0_channel2_interrupt(vect=INTTM02)
#pragma interrupt r_tmr_rd0_interrupt(vect=INTTRD0)
#pragma interrupt r_tmr_rd1_interrupt(vect=INTTRD1)
/* Start user code for pragma. Do not edit comment generated here */
uint16_t phase = 3300; //5000 tg duong 50%
uint16_t outVoltage = 230;
/* End user code. Do not edit comment generated here */

/***********************************************************************************************************************
Global variables and functions
***********************************************************************************************************************/
/* Start user code for global. Do not edit comment generated here */
//nhip vong main: ISR 50us tru 1, main chay khi <= 0 roi cong 20 (moc ke tiep = moc truoc + 1ms,
//khong tinh tu luc xu ly xong). Am = vong main dang tre, chay bu ngay
volatile int8_t TAU0_2flag = 0;
#ifdef CURR_DIAG
volatile uint16_t dgTick = 0;		//dem nhip TAU0 ch2 (50us), do thoi gian vong main
#endif
extern sysCommon_t sysCom;
/* End user code. Do not edit comment generated here */

/***********************************************************************************************************************
* Function Name: r_tau0_channel0_interrupt
* Description  : This function is INTTM00 interrupt service routine.
* Arguments    : None
* Return Value : None
***********************************************************************************************************************/
static void __near r_tau0_channel0_interrupt(void)
{
    /* Start user code. Do not edit comment generated here */
	/* End user code. Do not edit comment generated here */
}

/***********************************************************************************************************************
* Function Name: r_tau0_channel1_interrupt
* Description  : This function is INTTM01 interrupt service routine.
* Arguments    : None
* Return Value : None
***********************************************************************************************************************/
static void __near r_tau0_channel1_interrupt(void)
{
    /* Start user code. Do not edit comment generated here */
	BUZZER ^= 1;
    /* End user code. Do not edit comment generated here */
}

/***********************************************************************************************************************
* Function Name: r_tau0_channel2_interrupt
* Description  : This function is INTTM02 interrupt service routine.
* Arguments    : None
* Return Value : None
***********************************************************************************************************************/
static void __near r_tau0_channel2_interrupt(void)
{
    /* Start user code. Do not edit comment generated here */
	R_ADC_Start();
#ifdef CURR_DIAG
	dgTick++;
#endif
	sysClockRun();
	if (TAU0_2flag > -100)
		TAU0_2flag--;
    /* End user code. Do not edit comment generated here */
}

/***********************************************************************************************************************
* Function Name: r_tmr_rd0_interrupt
* Description  : This function is INTTRD0 interrupt service routine.
* Arguments    : None
* Return Value : None
***********************************************************************************************************************/
static void __near r_tmr_rd0_interrupt(void)
{
    /* Start user code. Do not edit comment generated here */
	if (TRDSR0 & 0x08) {
		if (TRDGRA0 == _0200_TMRD_TRDGRA0_VALUE) {
			TRDGRA0 = _0200_TMRD_TRDGRA0_VALUE - 26;
		} else {
			TRDGRA0 = _0200_TMRD_TRDGRA0_VALUE;
		}
		TRDGRB0 = _01F3_TMRD_TRDGRB0_VALUE;
		TRDSR0 = 0;
	}
	/* End user code. Do not edit comment generated here */
}

/***********************************************************************************************************************
* Function Name: r_tmr_rd1_interrupt
* Description  : This function is INTTRD1 interrupt service routine.
* Arguments    : None
* Return Value : None
***********************************************************************************************************************/
static void __near r_tmr_rd1_interrupt(void)
{
    /* Start user code. Do not edit comment generated here */
	if (TRDSR1 & 0x08) {
		if (TRDGRA1 > TRDGRB1) {
			TRDGRA1 = TRDGRB1 - 13;
		} else {
			TRDGRB1 = _01F3_TMRD_TRDGRB0_VALUE + phase;
			TRDGRA1 = TRDGRB1 + 13;
		}
		TRDSR1 = 0;
	}
	/* End user code. Do not edit comment generated here */
}

/* Start user code for adding. Do not edit comment generated here */
uint16_t readOutVoltage(void) {
	return outVoltage;
}
void outVoltageSet(uint16_t RMS) {
	if (RMS > 240)
		outVoltage = 240;
	else if (RMS < 200)
		outVoltage = 200;
	else
		outVoltage = RMS;
}
void phaseCalcu(uint16_t VPP) {
	uint32_t tmp;
	//tinh vao bien tam roi kep, chi ghi phase 1 lan (ngat TRD doc phase). VPP = 0 (push pull tat): chia 0 -> dat max
	if (VPP == 0)
		tmp = 4200;
	else
		tmp = (uint32_t) outVoltage * (uint32_t) outVoltage * 5000 / VPP / VPP;
	if (tmp < 1000)
		tmp = 1000;
	if (tmp > 4200)
		tmp = 4200;
	phase = (uint16_t) tmp;
}
uint8_t PWMcontrol(uint8_t PWMflag) {
	static uint8_t PWMstate = 1;
	if (PWMflag == 0) {
		if (PWMstate >= 1) {
			R_TMR_RD0_Stop();
			R_TMR_RD1_Stop();
			TRDGRA0 = _0200_TMRD_TRDGRA0_VALUE;
			TRDGRB0 = _01F3_TMRD_TRDGRB0_VALUE;
			TRDGRB1 = _0BB7_TMRD_TRDGRB1_VALUE;
			TRDGRA1 = _0BC4_TMRD_TRDGRA1_VALUE;
			TRD0 = 0;
			TRD1 = 0;
			TRDOER1 = 0xFF;
			P1_bit.no7 = 0;
			P1_bit.no5 = 1;
			P1_bit.no2 = 1;
			P1_bit.no3 = 0;
			PWMstate = 0;
		}
	} else {
		if (PWMstate == 0) {
			P1_bit.no7 = 0;
			P1_bit.no5 = 0;
			P1_bit.no2 = 0;
			P1_bit.no3 = 0;
			R_TMR_RD0_Create1();
			R_TMR_RD1_Create1();
			PWMstate = 1;
		} else if (PWMstate < 10) {
			PWMstate++;
		} else if (PWMstate == 10) {
			R_TMR_RD0_Start();
			R_TMR_RD1_Start();
			PWMstate = 11;
		}
	}
	return 1;
}
void setDutyDEC(uint16_t duty) {
	if (duty <= 0x320)
		TDR03 = duty;
	else
		TDR03 = 0x320;
}
//0 = den gio chay vong main (giu nghia cu: main chay khi == 0)
uint8_t __near checkTAU0_2flag(void) {
	return (TAU0_2flag > 0) ? 1 : 0;
}
//goi cuoi vong main: dat moc ke tiep = moc truoc + 20 nhip (1ms). Tre qua 1 vong (ghi flash, chuyen state)
//thi chi bu toi da 1 vong, khong chay don dap
void __near setTAU0_2flag(void) {
	DI();
	TAU0_2flag += 20;
	if (TAU0_2flag < -20)
		TAU0_2flag = -20;
	EI();
}
void sysClockRun(void) {
	if (sysCom.clock.tic < 20000)
		++sysCom.clock.tic;
	else {
		sysCom.clock.tic = 0;
		sysCom.clock.sec++;
		if (sysCom.clock.sec >= 1200) {		//1200
			if (sysCom.clock.per20minutes < 65535)
				sysCom.clock.per20minutes++;
			else
				sysCom.clock.per20minutes = 0;
			sysCom.clock.sec = 0;
		}
	}
}
/* End user code. Do not edit comment generated here */
