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
* File Name    : r_cg_port_user.c
* Version      : CodeGenerator for RL78/G14 V2.05.09.01 [28 Apr 2025]
* Device(s)    : R5F104AA
* Tool-Chain   : CCRL
* Description  : This file implements device driver for PORT module.
* Creation Date: 6/2/2026
***********************************************************************************************************************/

/***********************************************************************************************************************
Includes
***********************************************************************************************************************/
#include "r_cg_macrodriver.h"
#include "r_cg_port.h"
/* Start user code for include. Do not edit comment generated here */
#include "r_cg_timer.h"
/* End user code. Do not edit comment generated here */
#include "r_cg_userdefine.h"

/***********************************************************************************************************************
Pragma directive
***********************************************************************************************************************/
/* Start user code for pragma. Do not edit comment generated here */
/* End user code. Do not edit comment generated here */

/***********************************************************************************************************************
Global variables and functions
***********************************************************************************************************************/
/* Start user code for global. Do not edit comment generated here */
/* End user code. Do not edit comment generated here */

/* Start user code for adding. Do not edit comment generated here */
void setupTestCheck(void) {
	PM1_bit.no0 = 1;
	PU1_bit.no0 = 1;
	PIM1_bit.no0 = 1;
}
void clearTestCheck(void) {
	PM1_bit.no0 = 0;
	PU1_bit.no0 = 0;
	PIM1_bit.no0 = 0;
}
uint8_t buzzWarn = 0;		//1: dang keu nhip bao AQ yeu / inverter hong (warnTask, r_main.c), dung o BUZZ_DIS / BUZZ_CHARGE
//sau tieng bip vao trang thai: keu theo buzzWarn (Start chi khi bat dau nhip), khong bao thi tat nhu cu
static uint8_t buzzWarnOn = 0;
static void buzzWarnOut(void) {
	if (buzzWarn) {
		if (!buzzWarnOn)
			R_TAU0_Channel1_Start();
	} else {
		R_TAU0_Channel1_Stop();
		BUZZER = 0;
	}
	buzzWarnOn = buzzWarn;
}
void buzzerUpdate(buzzer_t state,uint8_t errCode) {
	static buzzer_t stateOld;
	static uint8_t buzzerCnt = 0;
	uint8_t buzzCntMax=0;
	switch (state) {
	case BUZZ_DIS:
		if (buzzerCnt < 60) {
			if (buzzerCnt == 0)
				R_TAU0_Channel1_Start();
			else if (buzzerCnt == 20)
				R_TAU0_Channel1_Stop();
			if (buzzerCnt == 40)
				R_TAU0_Channel1_Start();
			++buzzerCnt;
		} else
			buzzWarnOut();
		break;
	case BUZZ_CHARGE:
		if (buzzerCnt < 90) {
			if (buzzerCnt == 0)
				R_TAU0_Channel1_Start();
			else if (buzzerCnt == 30)
				R_TAU0_Channel1_Stop();
			if (buzzerCnt == 60)
				R_TAU0_Channel1_Start();
			++buzzerCnt;
		} else
			buzzWarnOut();
		break;
	case BUZZ_ERR:
		if (errCode == 7) {		//nap nham FW cho phan cung: keu 0.64s / nghi 0.64s lien tuc
			if ((buzzerCnt & 0x7F) == 0)
				R_TAU0_Channel1_Start();
			else if ((buzzerCnt & 0x7F) == 64)
				R_TAU0_Channel1_Stop();
			++buzzerCnt;
			break;
		}
		switch (errCode)
		{
		case 1://over RMS current - 3 bip
			buzzCntMax = 50;
			break;
		case 3://low batt - 4 bip
			buzzCntMax = 70;
			break;
		case 4: //short circuit - 5 bip
			buzzCntMax = 90;
			break;
		case 5: //low PP voltage - 6 bip
			buzzCntMax = 110;
			break;
		case 6: //Discharge over 55h - 7 bip
			buzzCntMax = 130;
			break;
		default:
			buzzCntMax = 90;
			break;
		}
		if (buzzerCnt < buzzCntMax) {
			if (buzzerCnt == 0)
				R_TAU0_Channel1_Start();
			else if (buzzerCnt == 10)
				R_TAU0_Channel1_Stop();
			if (buzzerCnt == 20)
				R_TAU0_Channel1_Start();
			else if (buzzerCnt == 30)
				R_TAU0_Channel1_Stop();
			if (buzzerCnt == 40)
				R_TAU0_Channel1_Start();
			else if (buzzerCnt == 50)
				R_TAU0_Channel1_Stop();
			if (buzzerCnt == 60)
				R_TAU0_Channel1_Start();
			else if (buzzerCnt == 70)
				R_TAU0_Channel1_Stop();
			else if (buzzerCnt == 80)
				R_TAU0_Channel1_Start();
			else if (buzzerCnt == 90)
				R_TAU0_Channel1_Stop();
			else if (buzzerCnt == 100)
				R_TAU0_Channel1_Start();
			else if (buzzerCnt == 110)
				R_TAU0_Channel1_Stop();
			else if (buzzerCnt == 120)
				R_TAU0_Channel1_Start();
			++buzzerCnt;
		} else {
			R_TAU0_Channel1_Stop();
			BUZZER = 0;
		}
		break;
	case BUZZ_STOP:
		if (buzzerCnt < 30) {
			if (buzzerCnt == 0)
				R_TAU0_Channel1_Start();
			else if (buzzerCnt == 10)
				R_TAU0_Channel1_Stop();
			if (buzzerCnt == 20)
				R_TAU0_Channel1_Start();
			++buzzerCnt;
		} else {
			R_TAU0_Channel1_Stop();
			BUZZER = 0;
		}
		break;
	case BUZZ_OFF:
		R_TAU0_Channel1_Stop();
		BUZZER = 0;
		break;
	}
	if (stateOld != state) {
		R_TAU0_Channel1_Stop();
		BUZZER = 0;
		buzzerCnt = 0;
		buzzWarnOn = 0;
		stateOld = state;
	}
}
void ledUpdate(led_t state, uint8_t errCode) {
	static uint16_t ledCnt;
	static led_t ledStateOld;
	if (state != ledStateOld) {
		ledCnt = 0;
		ledStateOld = state;
	}
	switch (state) {
	case LED_DIS:
		LED_GREEN = 1;
		LED_YELLOW = 0;
		LED_RED = 0;
		break;
	case LED_AUTO_DIS:
		LED_YELLOW = 0;
		LED_RED = 0;
		if (ledCnt == 0) {
			ledCnt = 500;
			LED_GREEN ^= 1;
		} else
			--ledCnt;
		break;
	case LED_ERRSTATE:
		if (ledCnt < 2000) {
			if (ledCnt < 400 * errCode) {
				if ((ledCnt % 200) == 0)
					LED_RED ^= 1;
			} else
				LED_RED = 0;
			ledCnt++;
		} else {
			ledCnt = 0;
		}
		LED_YELLOW = 0;
		LED_GREEN = 0;
		break;
	case LED_FULLCHARGE:
		LED_GREEN = 0;
		LED_YELLOW = 1;
		LED_RED = 0;
		break;
	case LED_CHARGE_ERR:
		LED_GREEN = 0;
		LED_YELLOW = 0;
		if (ledCnt == 0) {
			ledCnt = 200;
			LED_RED ^= 1;
		} else
			--ledCnt;
		break;
	case LED_CHARGE:
		LED_GREEN = 0;
		if (ledCnt == 0) {
			ledCnt = 200;
			LED_YELLOW ^= 1;
		} else
			--ledCnt;
		LED_RED = 0;
		break;
	case LED_OFF:
		LED_GREEN = 0;
		LED_YELLOW = 0;
		LED_RED = 0;
		break;
	case LED_IDLE:
		LED_YELLOW = 0;
		LED_RED = 0;
		if (ledCnt == 0) {
			ledCnt = 1000;
		} else {
			if (ledCnt > 900)
				LED_GREEN = 1;
			else
				LED_GREEN = 0;
			--ledCnt;
		}
		break;
	}
}
#if D_TYPE != 0	/* ban D (bao muc AQ bang LED D): D_TYPE = 0 thi khong build, tiet kiem ROM */
static uint8_t ledM;	/* 6 den D: bit 0..3 vach muc AQ (led[0..3] cu), bit 4 xanh, bit 5 do */
uint8_t ledWarnD;	/* warnTask (r_main.c): bat den do qua vong quet (LED_RED la chan D0, khong ghi thang) */
static uint8_t barM(uint8_t n) {	/* n vach thap sang (n >= 4: ca 4) */
	return (n >= 4) ? 0x0F : (uint8_t) ((1u << n) - 1u);
}
void LED_D_UPDATE(unsigned char stateOfCharge, led_t ledState1) {
	static unsigned char j = 0;
	static unsigned int ledCnt = 0;
	static led_t LED_OLD;
	uint8_t tick = 0;
	if ((ledState1 == LED_AUTO_DIS) || (ledState1 == LED_CHARGE) || (ledState1 == LED_CHARGE_ERR)) {
		if (ledCnt < ((ledState1 == LED_CHARGE) ? 400u : 200u))
			ledCnt++;
		else {
			ledCnt = 0;
			tick = 1;
		}
	}
	switch (ledState1) {
	case LED_DIS:
		ledM = (uint8_t) (barM(stateOfCharge) | 0x30);
		break;
	case LED_AUTO_DIS:		/* xanh nhay, do tat */
		ledM = (uint8_t) ((ledM & 0x10) | barM(stateOfCharge));
		if (tick)
			ledM ^= 0x10;
		break;
	case LED_ERRSTATE:
		ledM = 0x20;
		break;
	case LED_FULLCHARGE:
		ledM = 0x1F;
		break;
	case LED_CHARGE:		/* vach chay len toi muc AQ */
		if (tick) {
			if (stateOfCharge <= 4)
				j = (j < stateOfCharge) ? (unsigned char) (j + 1) : 0;
			else
				j = 4;
			ledM = barM(j);
		}
		ledM = (uint8_t) ((ledM & 0x0F) | 0x10);
		break;
	case LED_CHARGE_ERR:	/* do nhay */
		ledM &= 0x20;
		if (tick)
			ledM ^= 0x20;
		break;
	case LED_OFF:
		ledM = 0;
		break;
	default:
		break;
	}
	ledDmoi();
	if (ledState1 != LED_OLD) {
		ledCnt = 0;
		LED_OLD = ledState1;
	}
}
void ledDmoi(void) {	/* quet: moi lan 1 den, ma 0..5 ra D2..D0 (6 = tat). Thu tu den 3, 2, 1, 0, xanh, do */
	static unsigned char demled = 0;
	uint8_t b = (demled < 4) ? (uint8_t) (3 - demled) : demled;
	uint8_t data = ((ledM | (ledWarnD ? 0x20 : 0)) & (uint8_t) (1u << b)) ? demled : 6;
	if (++demled > 5)
		demled = 0;
	D0 = data & 1;
	D1 = (data >> 1) & 1;
	D2 = (data >> 2) & 1;
}
#endif
void PPcontrol(boolean flag) {
	if (flag)
		SD_PP = 1;
	else
		SD_PP = 0;
}
void RELAYcontrol(boolean flag) {
	if (flag)
		RELAY = 1;
	else
		RELAY = 0;
}
void setPowerMCU_ON(void) {
	ON_24V_MCU = 1;
}
void clearPowerMCU_ON(void) {
	ON_24V_MCU = 0;
}
uint8_t pushButtonCheck(uint8_t *data) {
	static uint16_t cnt = 0;
	if (cnt < 500) {
		if ((*data) != PB)
			cnt++;
		else
			cnt = 0;
	} else {
		cnt = 0;
		(*data) = PB;
	}
	return 1;
}
uint8_t lineInCheck(uint8_t *data) {
	static uint16_t cnt = 0;
	if (cnt < 500) {
		if ((*data) != LINE_IN)
			cnt++;
		else
			cnt = 0;
	} else {
		cnt = 0;
		(*data) = LINE_IN;
	}
	return 1;
}
/* End user code. Do not edit comment generated here */
