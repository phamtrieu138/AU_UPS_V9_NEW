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
* File Name    : r_cg_adc_user.c
* Version      : CodeGenerator for RL78/G14 V2.05.09.01 [28 Apr 2025]
* Device(s)    : R5F104AA
* Tool-Chain   : CCRL
* Description  : This file implements device driver for ADC module.
* Creation Date: 6/2/2026
***********************************************************************************************************************/

/***********************************************************************************************************************
Includes
***********************************************************************************************************************/
#include "r_cg_macrodriver.h"
#include "r_cg_adc.h"
/* Start user code for include. Do not edit comment generated here */
#include "stdio.h"
#include "stdlib.h"
#include "r_cg_port.h"
#include <string.h>
#include "r_log.h"
/* End user code. Do not edit comment generated here */
#include "r_cg_userdefine.h"

/***********************************************************************************************************************
Pragma directive
***********************************************************************************************************************/
#pragma interrupt r_adc_interrupt(vect=INTAD)
/* Start user code for pragma. Do not edit comment generated here */
#define CURR_SHORT_ADC	300
//so mau xac nhan ngan mach muc 0 (che do xa) sau mau dau >= nguong, moi mau cach nhau 1 khe ADC = 50us. Tat ca phai >= nguong moi cat
#define SHORT_CONFIRM_SAMPLES	3
//cam bien nhiet trong MCU: ADISS = 1, ADS4..0 = 0. Chi do o SYS_CHARGE, thay khe HV (giu nhip dong 150us)
#define ADS_TEMP_SENSOR			0x80
#define TEMP_SUM_SAMPLES		4096	//~0.6s
/* End user code. Do not edit comment generated here */

/***********************************************************************************************************************
Global variables and functions
***********************************************************************************************************************/
/* Start user code for global. Do not edit comment generated here */
extern uint8_t outputShortFlag;
extern sysDis_t sysDis;
analogData_t HV_data, Vbat_data, out_curr_data;
uint8_t doneCalcuRMS = 0;
uint16_t currIdleWin = 0;		//so cua so RMS (~20ms) lien tuc co dong < RELAY_IDLE_CURR (bao ve relay)
#if defined(UART_OVL) || defined(TEST_RELAY)
volatile uint16_t currWinSeq = 0;		//UART_OVL: tang moi lan tinh RMS (cua so 20ms)
#endif
//log loi (r_log.c): ISR chup du lieu ngan mach + vong RMS/Vbat theo chu ky
volatile int8_t logPre[LOG_PRE_N];		//mau dong co dau (ADC - currZero)/4, vong, dung lai khi logCap != 0
volatile uint8_t logPreIdx = 0;			//cho ghi ke tiep = mau cu nhat khi da dung
volatile int8_t logConf[3];				//mau xac nhan muc 0 (50us)
volatile uint8_t logConfN = 0;
volatile int8_t logPost[LOG_POST_N];	//mau dong sau khi cat
volatile uint8_t logPostN = 0;
volatile uint8_t logCap = 0;			//0: dang ghi vong truoc, 1: dang lay mau sau cat, 2: san sang cho main
volatile uint8_t logCapLevel, logCapDelay;
volatile uint16_t logCapTRD, logCapHVpre, logCapHVpost;
volatile uint16_t logCutTotal = 0, logRejectTotal = 0;	//dem don (tran vong), main lay hieu
volatile uint8_t logRms[LOG_CYC_N], logVb[LOG_CYC_N], logCycIdx = 0;	//RMS/4 va ma Vbat moi chu ky 20ms
static uint8_t logOverRun = 0;			//so mau dong lien tiep >= muc thap nhat (do tre bao ve)
//bao ve qua tai
const uint16_t overRMSratio[8] = { 320, 210, 155, 140, 130, 120, 110, 105 };
//so cua so 20ms vuot nguong lien tiep (dem len / tru dan) truoc khi cat. Dung chung xa, tu xa, co luoi.
//0.04 / 0.08 / 0.3 / 0.5 / 0.8 / 1.2 / 1.6 / 2 s (cu: 2,4,6,7,8,9,11,12 = 40..240ms, cat oan tai khoi dong dong co)
const uint8_t overRMScntMAX[8] = { 2, 4, 15, 25, 40, 60, 80, 100 };
//bao ve ngăn mach
//muc 0 = ngan mach cung, cat ngay sau 1 mau (1 mau dong = 150us)
//Nguong (count quanh currZero) <= 280: offset 1.6V (R26 4.7k) + LM358 (0.02..3.0V khi nong) chi con +-287 count,
//nguong cao hon khong bat duoc ban ky duong khi nong. Cu (offset 2.5V): { 340, 290, 275, 250, 220 }
const uint16_t currentADCMAXDIS[SHORT_LEVEL_NUM] = { 280, 275, 260, 250, 220 };
uint16_t currentADCMAX[SHORT_LEVEL_NUM] = { 0 };
uint8_t shortCntMAX[SHORT_LEVEL_NUM] = { 1, 3, 4, 5, 8 };
//che do charge: muc 0 trung voi muc 1. Cu (offset 2.5V): { 330, 330, 290, 280, 260 }
const uint16_t currentADCMAXCHARGE[SHORT_LEVEL_NUM] = { 280, 280, 270, 260, 250 };
const uint8_t shortCntMAXDIS[SHORT_LEVEL_NUM] = { 1, 3, 4, 5, 8 };
const uint8_t shortCntMAXCHARGE[SHORT_LEVEL_NUM] = { 3, 3, 6, 9, 15 };
uint8_t overSHORTcnt[SHORT_LEVEL_NUM];
volatile uint8_t shortFastConfirm = 0;
volatile uint8_t shortConfirm = 0;
//do nhiet: main dat adcTempMode, ISR cong mau va chot tempAvgSum moi TEMP_SUM_SAMPLES mau
volatile uint8_t adcTempMode = 0;
volatile uint32_t tempAvgSum = 0;
volatile uint8_t tempNew = 0;
static uint32_t tempSum = 0;
static uint16_t tempCnt = 0;
static int32_t currSumD = 0;			//tong dCur trong cua so RMS (de bam muc 0)
static uint16_t currWinPeak = 0;		//|dCur| lon nhat trong cua so
uint16_t currZero = CURR_ZERO_ADC;		//muc 0A kenh dong (ADC): DUNG CHUNG cho ngan mach, RMS, log
int16_t currZero16 = CURR_ZERO_ADC * 16;
volatile uint8_t currHwErr = 0;			//1 = muc 0 do duoc lech xa CURR_ZERO_ADC: FW khong dung phan cung (chot den khi reset)
static uint8_t currHwBadCnt = 0;
static volatile uint32_t currMS = 0;	//tong d^2 (count^2) cua so 133 mau vua xong, ISR chot
static volatile uint8_t currMSnew = 0;
#ifdef CURR_DIAG
//chan doan kenh dong: moi cua so DG_WIN mau (= cua so RMS ~20ms) chot tong d, d^2 (d = raw - CURR_ZERO_ADC)
//main (currDiagTask) lay va tinh offset / nhieu. Chi doc ADC, khong anh huong bao ve
volatile int32_t dgWinSum;
volatile uint32_t dgWinSq;
volatile uint8_t dgNew = 0;
volatile uint32_t dgIsrSum = 0;			//thoi gian ISR ADC (clock fCLK): tong, so lan, max. Main doc va xoa
volatile uint16_t dgIsrN = 0, dgIsrMax = 0;
//dinh duong / am cua dCur (count quanh currZero) tu lan main doc truoc, va lan cat ngan mach gan nhat (dau = ban ky)
volatile int16_t dgPosPk = 0, dgNegPk = 0, dgLastD = 0, dgCutD = 0;
volatile uint16_t dgCutN = 0;
#define DG_PEAK(d)	do { dgLastD = (d); if ((d) > dgPosPk) dgPosPk = (d); if ((d) < dgNegPk) dgNegPk = (d); } while (0)
static int32_t dgSum = 0;
static uint32_t dgSq = 0;
static uint16_t dgCnt = 0;
#else
#define DG_PEAK(d)
#endif
#ifdef CURR_SCOPE
//scope kenh dong: ISR ghi vong moi mau dong = d x 4 | co (b0 mau xac nhan 50us, b1 mau lam cat).
//|d| >= SCOPE_TRIG thi lay them SCOPE_N - SCOPE_PRE mau roi dung (scState 2), main gui khung roi cho trigger moi
volatile int16_t scFrame[SCOPE_N + 3];	//[0] header (main ghi), [1] vi tri mau cu nhat, [2..] mau, [N+2] tong 16 bit
volatile uint8_t scState = 0;			//0 ghi vong cho trigger, 1 dang lay sau trigger, 2 xong cho gui, 3 dang gui
static uint8_t scIdx = 0, scLeft;
static void scopePut(int16_t d, uint8_t f) {
	if (scState >= 2)
		return;
	scFrame[2 + scIdx] = (int16_t) ((d * 4) | f);
	scIdx = (uint8_t) ((scIdx + 1) & (SCOPE_N - 1));
	if (scState == 0) {
		if ((d >= SCOPE_TRIG) || (d <= -SCOPE_TRIG)) {
			scState = 1;
			scLeft = SCOPE_N - SCOPE_PRE;
		}
	} else if (--scLeft == 0) {
		scFrame[1] = scIdx;
		scState = 2;
	}
}
#define SCOPE_PUT(d, f)	scopePut((d), (f))
#else
#define SCOPE_PUT(d, f)
#endif
//cat PWM cau H va push pull ngay trong ngat, khong cho main loop. level: muc bao ve da tac dong (0..4)
static void shortCutNow(uint8_t level) {
#ifdef CURR_SCOPE
	if (scState < 2)
		scFrame[2 + ((scIdx - 1) & (SCOPE_N - 1))] |= 2;	//danh dau mau vua ghi la mau lam cat (moi lan ISR cat)
#endif
	//chi dem / chup 1 xung khi cau H dang chay that (xa: TRD output dang bat) hoac lan cat dau sau khi main xoa co (nap).
	//Dong con cao sau khi da cat (cau H da tat, SYS_DIS_ERR) ISR van cat lap moi vai mau: khong dem, tranh phong so xung log
	if ((outputShortFlag == 0) && ((TRDOER1 != 0xFF) || (shortFastConfirm == 0))) {
		logCutTotal++;
#ifdef CURR_DIAG
		dgCutN++;
		dgCutD = dgLastD;		//mau dong lam cat: > 0 ban ky duong, < 0 ban ky am
#endif
		if (logCap == 0) {			//chup xung nay (xung sau trong dot chi chup khi main da lay xong)
			logCap = 1;
			logPostN = 0;
			logCapLevel = level;
			logCapDelay = logOverRun;
			logCapTRD = TRD1;
			logCapHVpre = HV_data.ADC;
			logCapHVpost = 0;
			if (level != 0)
				logConfN = 0;
		}
	}
	TRDOER1 = 0xFF;		//ngat output TRD
	P1_bit.no7 = 0;		//trang thai chan an toan giong PWMcontrol(0)
	P1_bit.no5 = 1;
	P1_bit.no2 = 1;
	P1_bit.no3 = 0;
	if (shortFastConfirm == 0)
		SD_PP = 0;		//che do sac: tat push pull. Che do xa: giu push pull de retry nhanh (main tat khi chot loi)
	outputShortFlag = 1;
	shortConfirm = 0;
	memset(overSHORTcnt, 0, sizeof(overSHORTcnt));
}
//bve AQ yếu
uint16_t vbatMIN = 1920;
uint16_t HVflt;
uint16_t battflt;
//loc IIR out += (in - out) / 2^k, chia lam tron ve 0 nhu phep chia C (giong het LPF(in, &out, 1, 2^k) cu)
//nhung bang dich bit, khong goi ham / chia 32 bit trong ISR. in, out <= 5085 nen vua int16
#define LPF_SHIFT(in, out, k)	do { int16_t d_ = (int16_t) (in) - (int16_t) (out); 		(out) = (uint16_t) ((int16_t) (out) + ((d_ >= 0) ? (d_ >> (k)) : -((-d_) >> (k)))); } while (0)
/* End user code. Do not edit comment generated here */

/***********************************************************************************************************************
* Function Name: r_adc_interrupt
* Description  : This function is INTAD interrupt service routine.
* Arguments    : None
* Return Value : None
***********************************************************************************************************************/
static void __near r_adc_interrupt(void)
{
    /* Start user code. Do not edit comment generated here */
	uint8_t shortCnt;
	uint16_t confirmADC;
	uint16_t rawADC;
	int16_t dCur;
	static uint16_t saveVbattRMScnt = 0;
#ifdef CURR_DIAG
	uint16_t isrT0 = TCR02;		//TAU0 ch2 dem xuong 799..0 o fCLK: do thoi gian ISR (clock)
#endif
	switch (ADS) {
	case 1:
		Vbat_data.ADC = (ADCR >> 6);
		Vbat_data.sum += Vbat_data.ADC;
		if (Vbat_data.counter < 15)
			Vbat_data.counter++;
		else {
			Vbat_data.counter = 0;
			Vbat_data.sum = Vbat_data.sum >> 4;
			Vbat_data.sum = (Vbat_data.sum * 81445UL) >> 14;	//= x * 4971 / 1000 dung tung bit voi x <= 1023 (da kiem ca 1024 gia tri), khong chia
			//Vbat_data.RMS = (uint16_t) Vbat_data.sum;
			LPF_SHIFT(Vbat_data.sum, battflt, 2);	//= LPF 1/4
			Vbat_data.RMS = battflt;
			Vbat_data.longSum += Vbat_data.RMS;
			Vbat_data.sum = 0;
			//save vbatt rms per 1 second = vbat * 5
			if (saveVbattRMScnt < 444) {
				saveVbattRMScnt++;
			} else {
				saveVbattRMScnt = 0;
				Vbat_data.longSum = Vbat_data.longSum / 445;
				Vbat_data.longRMS = Vbat_data.longSum;
				Vbat_data.longSum = 0;
			}
		}
		ADS = out_curr_data.channel;
		break;
	case 2:
		HV_data.ADC = (ADCR >> 6);
		if ((logCap == 1) && (logPostN >= LOG_POST_N - 2))
			logCapHVpost = HV_data.ADC;	//HV ~1ms sau khi cat
		LPF_SHIFT(HV_data.ADC, HVflt, 3);	//= LPF 1/8. HV_data.RMS = HVflt x 573 / 1000 tinh o main (hvRmsUpdate)
		//HV_data.RMS = (uint16_t)((uint32_t)HVflt* 528 / 1000);
//		if (HV_data.counter < 255)
//			HV_data.counter++;
//		else {
//			HV_data.counter = 0;
//			HV_data.sum = HV_data.sum >> 8;
//			HV_data.sum = HV_data.sum * 528 / 1000;//528
//			HV_data.RMS = (uint16_t) HV_data.sum;
//			HV_data.sum = 0;
//		}
		ADS = Vbat_data.channel;
		break;
	case 18: //150ms 1 lần lấy mẫu
		//do nhiet: ghi ADS som (truoc phan tinh toan nang) de tu luc chon kenh den lan chuyen doi ke tiep
		//luon >= tAMP 5us (Renesas TN-RL*-A004C/E), ke ca chu ky tinh can RMS. Cuoi case ghi lai ADS lan nua
		if (adcTempMode && (shortConfirm == 0))
			ADS = ADS_TEMP_SENSOR;
		if (shortConfirm) {
			//mau xac nhan ngan mach muc 0 (moi mau cach nhau 50us): khong dua vao RMS / mang luu / bo dem muc 1-4
			dCur = (int16_t) (ADCR >> 6) - (int16_t) currZero;
			DG_PEAK(dCur);
			SCOPE_PUT(dCur, 1);
			if ((logCap == 0) && (logConfN < 3))
				logConf[logConfN++] = (int8_t) (dCur >> 2);
			confirmADC = (uint16_t) ((dCur < 0) ? -dCur : dCur);
			if (confirmADC >= currentADCMAX[0]) {
				shortConfirm--;
				if (shortConfirm == 0) {
					shortCutNow(0);	//du SHORT_CONFIRM_SAMPLES mau lien tiep deu >= nguong -> ngan mach that
				} else {
					ADS = out_curr_data.channel;	//con mau can xac nhan: giu kenh dong
					break;
				}
			} else {
				shortConfirm = 0;	//mau khong dat -> xung ngan (nap tu AC/DC), bo
				logRejectTotal++;
			}
			ADS = HV_data.channel;
			break;
		}
		rawADC = (ADCR >> 6);
		dCur = (int16_t) rawADC - (int16_t) currZero;	//dong co dau quanh muc 0 tu bam: dung chung cho ngan mach, RMS, log
		DG_PEAK(dCur);
		SCOPE_PUT(dCur, 0);
#ifdef CURR_DIAG
		{
			int16_t d = (int16_t) rawADC - CURR_ZERO_ADC;	//chan doan: lech so voi muc danh dinh
			dgSum += d;
			dgSq += (uint32_t) ((int32_t) d * d);
			if (++dgCnt >= DG_WIN) {
				if (dgNew == 0) {		//main chua lay cua so truoc thi bo cua so nay
					dgWinSum = dgSum;
					dgWinSq = dgSq;
					dgNew = 1;
				}
				dgSum = 0;
				dgSq = 0;
				dgCnt = 0;
			}
		}
#endif
		out_curr_data.ADC = (uint16_t) ((dCur < 0) ? -dCur : dCur);
		//log: vong mau truoc khi cat / mau sau khi cat
		if (logCap == 0) {
			logPre[logPreIdx] = (int8_t) (dCur >> 2);
			logPreIdx = (uint8_t) ((logPreIdx + 1) & (LOG_PRE_N - 1));
		} else if (logCap == 1) {
			logPost[logPostN] = (int8_t) (dCur >> 2);
			if (++logPostN >= LOG_POST_N)
				logCap = 2;
		}
		if (out_curr_data.ADC >= currentADCMAX[SHORT_LEVEL_NUM - 1]) {
			if (logOverRun < 255)
				logOverRun++;
		} else
			logOverRun = 0;
		//che do xa: muc 0 dung xac nhan nhanh 50us (loc xung nap tu ngan cua nguon AC/DC), muc 1-4 dem mau nhu cu
		for (shortCnt = (shortFastConfirm ? 1 : 0); shortCnt < SHORT_LEVEL_NUM;
				shortCnt++) {
			if (out_curr_data.ADC >= currentADCMAX[shortCnt])
				overSHORTcnt[shortCnt]++;
			else {
				if (overSHORTcnt[shortCnt] > 0)
					overSHORTcnt[shortCnt]--;
			}
			if (overSHORTcnt[shortCnt] >= shortCntMAX[shortCnt]) {
				shortCutNow(shortCnt);
				break;
			}
		}
		if (shortFastConfirm && (outputShortFlag == 0)
				&& (out_curr_data.ADC >= currentADCMAX[0])) {
			shortConfirm = SHORT_CONFIRM_SAMPLES;	//do lai kenh dong o cac khe ADC ke tiep
			if (logCap == 0)
				logConfN = 0;
		}
		//calcu RMS current output: binh phuong 32 bit cua dCur (cung muc 0 voi ngan mach)
		out_curr_data.sum += (uint32_t) ((int32_t) dCur * dCur);
		currSumD += dCur;
		if (out_curr_data.ADC > currWinPeak)
			currWinPeak = out_curr_data.ADC;
		if (out_curr_data.counter < 132) {
			out_curr_data.counter++;
		} else {
			out_curr_data.counter = 0;
			//muc 0 tu bam: CT khong truyen DC -> trung binh 1 chu ky = offset. Loc 1/8 moi cua so (~160ms).
			//Chi cap nhat khi dinh nho (khong cat dinh LM358, khong ngan mach), kep +-CURR_ZERO_DEV_MAX quanh CURR_ZERO_ADC
			if ((currWinPeak < CURR_ZERO_TRACK_PEAK) && (outputShortFlag == 0)) {
				int16_t err16 = (int16_t) (currSumD * 16 / 133) + (int16_t) ((currZero << 4) - currZero16);
				currZero16 += err16 / 8;
				if (currZero16 > (CURR_ZERO_ADC + CURR_ZERO_DEV_MAX) * 16)
					currZero16 = (CURR_ZERO_ADC + CURR_ZERO_DEV_MAX) * 16;
				else if (currZero16 < (CURR_ZERO_ADC - CURR_ZERO_DEV_MAX) * 16)
					currZero16 = (CURR_ZERO_ADC - CURR_ZERO_DEV_MAX) * 16;
				currZero = (uint16_t) ((currZero16 + 8) >> 4);
			}
			//kiem tra phan cung: |trung binh cua so| > CURR_HW_TOL (so sanh tong, khong chia)
			if (currWinPeak < CURR_HW_CHECK_PEAK) {
				if ((currSumD > (int32_t) CURR_HW_TOL * 133) || (currSumD < -(int32_t) CURR_HW_TOL * 133)) {
					if (++currHwBadCnt >= CURR_HW_BAD_WIN) {
						currHwBadCnt = CURR_HW_BAD_WIN;
						currHwErr = 1;
					}
				} else
					currHwBadCnt = 0;
			}
			currSumD = 0;
			currWinPeak = 0;
			//chot binh phuong trung binh, can bac 2 tinh o main (currRmsUpdate), khong lam trong ISR 50us
			currMS = out_curr_data.sum;		//tong d^2 ca cua so (133 mau)
			currMSnew = 1;
			out_curr_data.sum = 0;
		}
		//check output short circuit
		if (shortConfirm)
			ADS = out_curr_data.channel;	//khe ke tiep do lai dong de xac nhan
		else if (adcTempMode)
			ADS = ADS_TEMP_SENSOR;			//SYS_CHARGE: khe HV dung do nhiet
		else {
			ADS = HV_data.channel;
			tempSum = 0;					//roi SYS_CHARGE: bo tong dang do dang
			tempCnt = 0;
		}
		break;
	case ADS_TEMP_SENSOR:
		tempSum += (ADCR >> 6);
		if (++tempCnt >= TEMP_SUM_SAMPLES) {
			tempAvgSum = tempSum;
			tempNew = 1;
			tempSum = 0;
			tempCnt = 0;
		}
		ADS = Vbat_data.channel;			//giu vong xoay: dong -> [HV/nhiet] -> Vbat
		break;
	default:
		ADS = Vbat_data.channel;
		break;
	}
#ifdef CURR_DIAG
	{
		uint16_t t1 = TCR02, dt;
		dt = (isrT0 >= t1) ? (isrT0 - t1) : (isrT0 + 800 - t1);	//> 800 clock (50us) se bi gap, khong phan biet duoc
		dgIsrSum += dt;
		if (dgIsrN < 65000)
			dgIsrN++;
		if (dt > dgIsrMax)
			dgIsrMax = dt;
	}
#endif
	/* End user code. Do not edit comment generated here */
}

/* Start user code for adding. Do not edit comment generated here */
//can bac 2 so nguyen = floor(sqrt(x)), dich bit 16 vong, khong chia
uint16_t __near isqrt32(uint32_t x) {
	uint32_t r = 0, b = 1UL << 30;
	while (b > x)
		b >>= 2;
	while (b) {
		if (x >= r + b) {
			x -= r + b;
			r = (r >> 1) + b;
		} else
			r >>= 1;
		b >>= 2;
	}
	return (uint16_t) r;
}
//goi moi vong main: co cua so RMS moi (~20ms) thi tinh out_curr_data.RMS (x100 A), dat doneCalcuRMS, ghi vong log
//MS < 3 count^2 (nhieu nen) -> RMS = 1 nhu cu. Con lai RMS = sqrt(MS) x CURR_GAIN_X1000 / 1000, tinh sqrt(MS x 64)
//de giu 1/8 count (buoc ~1.4 don vi = 0.35% o tai dinh muc, thay vi 11.5 khi lay can nguyen roi moi nhan he so)
void __near currRmsUpdate(void) {
	uint32_t s, ms64;
	if (currMSnew == 0)
		return;
	DI();
	s = currMS;
	currMSnew = 0;
	EI();
	ms64 = s * 64 / 133;		//MS x 64. LM358 gioi han |d| <= ~410 (R26 4.7k) -> s x 64 <= ~1.43G < 2^32
	if (ms64 < 3UL * 64)
		out_curr_data.RMS = 1;
	else
		out_curr_data.RMS = (uint16_t) (((uint32_t) isqrt32(ms64) * CURR_GAIN_X1000 + 4000) / 8000);
	doneCalcuRMS = 1;
	//bao ve relay: dem so cua so lien tuc dong nho
	if (out_curr_data.RMS < RELAY_IDLE_CURR) {
		if (currIdleWin < 0xFFFF)
			currIdleWin++;
	} else
		currIdleWin = 0;
#if defined(UART_OVL) || defined(TEST_RELAY)
	currWinSeq++;
#endif
	//log: RMS/4 va ma Vbat moi chu ky (cho ban ghi qua tai)
	logRms[logCycIdx] = (out_curr_data.RMS < 1020) ? (uint8_t) (out_curr_data.RMS >> 2) : 255;
	logVb[logCycIdx] = logVbCode(Vbat_data.RMS);
	logCycIdx = (uint8_t) ((logCycIdx + 1) & (LOG_CYC_N - 1));
}
void ADCdataInit(void) {
	HV_data.channel = 2;
	HV_data.counter = 0;
	HV_data.sum = 0;
	HV_data.RMS = 0;
	HV_data.ADC = 0;
	Vbat_data.channel = 1;
	Vbat_data.counter = 0;
	Vbat_data.sum = 0;
	Vbat_data.RMS = 0;
	Vbat_data.ADC = 0;
	out_curr_data.channel = 18;
	out_curr_data.counter = 0;
	out_curr_data.sum = 0;
	out_curr_data.RMS = 0;
	out_curr_data.ADC = 0;
}
//goi moi vong main: HV (V) tu gia tri loc ISR. Truoc tinh trong ISR moi 150us (phep chia 32 bit), nay 1ms/lan
void __near hvRmsUpdate(void) {
	HV_data.RMS = (uint16_t) ((uint32_t) HVflt * 573 / 1000);
}
/* End user code. Do not edit comment generated here */
