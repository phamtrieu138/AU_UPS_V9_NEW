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
* File Name    : r_main.c
* Version      : CodeGenerator for RL78/G14 V2.05.09.01 [28 Apr 2025]
* Device(s)    : R5F104AA
* Tool-Chain   : CCRL
* Description  : This file implements main function.
* Creation Date: 6/2/2026
***********************************************************************************************************************/

/***********************************************************************************************************************
Includes
***********************************************************************************************************************/
#include "r_cg_macrodriver.h"
#include "r_cg_cgc.h"
#include "r_cg_port.h"
#include "r_cg_serial.h"
#include "r_cg_adc.h"
#include "r_cg_timer.h"
#include "r_cg_wdt.h"
/* Start user code for include. Do not edit comment generated here */
#include <string.h>
#include "r_log.h"
/* End user code. Do not edit comment generated here */
#include "r_cg_userdefine.h"

/***********************************************************************************************************************
Pragma directive
***********************************************************************************************************************/
/* Start user code for pragma. Do not edit comment generated here */
#ifdef CURR_DIAG
#define UART_CH			16		//khung chan doan: kenh dong + thoi gian vong main / ISR ADC (tools/curr_diag.py)
#else
#define UART_CH			14		//so kenh int16 trong khung UART (SerialPlot)
#endif
#define UART_PERIOD_MS	500		//chu ky gui khung (vong main 1ms)
uint8_t dataUartOut[2 + 2 * UART_CH];
void uartSendData(void);
extern uint16_t phase;
/* End user code. Do not edit comment generated here */

/***********************************************************************************************************************
Global variables and functions
***********************************************************************************************************************/
/* Start user code for global. Do not edit comment generated here */
//uint16_t uartCnt = 0;
//variants of ADC
extern uint8_t doneCalcuRMS;
extern uint16_t currIdleWin;
extern analogData_t HV_data, Vbat_data, out_curr_data;
//variants of uart
extern uint8_t RXdataReceiver;
sysCommon_t sysCom;
uint8_t timeOut10ms = 9;
uint16_t varCntTest = 0;
sysDis_t sysDis;
uint8_t outputShortFlag = 0;
//retry ngan mach che do xa (tinh theo vong main ~1ms)
#define SHORT_RETRY_MAX			2		//so lan thu lai ngan trong 1 dot (1 cat dau + 2 thu lai = 3 xung/dot)
#define SHORT_LATCH_MAX			3		//so dot chot loi 0x04 truoc khi khoa SYS_STOP (3 dot x 3 xung = 9 xung)
#define SHORT_RETRY_HOLD_MS		5		//giu cau H tat truoc khi thu lai
#define SHORT_RETRY_QUIET_MS	1000	//khong ngat trong khoang nay thi xoa bo dem retry
static uint8_t shortRetryCnt = 0, shortLatchCnt = 0;	//shortLatchCnt: so lan chot loi 0x04 (errCnt dung chung nhieu loi nen dem rieng)
static uint16_t shortRetryHold = 0, shortQuietCnt = 0;
uint8_t overRMScnt[8];
sysCharge_t sysCharg;
static int32_t chargeIacc = 0;		//khau I cua PI nap, nhan 6 (I = chargeIacc/6), kep [0, DUTY_DEC_MAX*6]
//tran thoi gian bulk (BULK_MAX_20MIN): moc bat dau tinh tu lan vao bulk trong lan SYS_CHARGE nay
static uint16_t bulkStart20m = 0;
static uint8_t bulkTiming = 0;		//0: chua lay moc (vao SYS_CHARGE hoac roi bulk thi ve 0)
static uint8_t bulkTimeout = 0;		//1: bulk het tran -> float, bo nap lai tu bulk do nguong Vfloat - 80 (xoa khi mat luoi)
//nhiet do (cam bien trong MCU, chi do khi SYS_CHARGE)
extern volatile uint8_t adcTempMode;
extern volatile uint32_t tempAvgSum;
extern volatile uint8_t tempNew;
static int32_t tempFilt = 0;		//ADC x 256, IIR 1/16
static int32_t tempSlow = 0;		//ADC x 256 x 2048, IIR 1/2048 (~20 phut) chi dung cho bu nhiet
static uint8_t tempValid = 0;
#ifdef TEMP_TEST_OVERRIDE
volatile int8_t tempTestC = 0;
volatile uint8_t tempTestValid = 0;
#endif
#ifdef TEST_FORCE_FLOAT
volatile uint8_t testKpDiv = 8, testKiDiv = 12;		//test: chinh PI qua UART E3/E4
volatile uint8_t testPIreset = 0;
#undef PI_KP_DIV
#undef PI_KI_DIV
#define PI_KP_DIV	((int16_t) testKpDiv)
#define PI_KI_DIV	((int32_t) testKiDiv)
volatile uint8_t testForceState = 2;
#endif
//tu xa: dem tai nho on dinh va ap thap lien tuc (ms)
static uint32_t autoDisLightMs = 0, autoDisLowVMs = 0;
//bao ve relay: loi khi nap -> cho truoc khi hut relay lai (chargeErrWaitTask)
static uint8_t chgErrLvl = 0;		//so lan loi nap lien tiep (kep CHG_ERR_LVL_MAX)
static uint16_t chgWaitS = 0;		//giay con lai truoc khi duoc hut relay lai
static uint16_t chgOkS = 0;			//giay relay hut on dinh khong loi
static void chargeErrWaitTask(void);
//giu nguon khi reset luc dang xa (dau trong RAM khong khoi tao, r_log.c)
uint8_t disResumeBoot = 0;		//1: lan khoi dong nay la tu chay lai sau reset luc dang xa
#ifdef TEST_WDT_RESET
volatile uint8_t testWdtHang = 0;	//UART E7: main treo -> reset WDT
#endif
static void disMarkTask(void);
static void __near chargeGridProtect(void);
static void __near warnTask(void);
static uint8_t shortRetryTask(void);
extern uint8_t buzzWarn;
//mat luoi khi tu xa dang chay inverter (PWM da bat): vao SYS_DIS giu nguyen PP / PWM, dau ra khong gian doan
static uint8_t disResume = 0;
#ifdef TEST_RELAY
volatile uint8_t testFakeLine = 0;		//UART E5 <n>: 1 = gia mat luoi (lineFlag = 0 du LINE_IN = 1)
volatile uint8_t testAutoDisNow = 0;	//UART E6: ep tu xa (chargeState = 2, du so ngay)
#endif
uint8_t timeOfChargeState = ABS_TIME_20MIN, SOC = 1;
static uint8_t overCurrentCnt = 0;
#ifdef TEST_DIS_CYCLE
static uint16_t testCycleN = 0;		//so chu ky DIS da chay xong
static uint8_t testCycleOn = 1;		//0: da dung (du so lan hoac vao SYS_DIS_ERR)
#endif
#ifdef CURR_DIAG
//chan doan kenh dong (r_cg_adc_user.c chot moi cua so DG_WIN mau, d = raw - CURR_ZERO_ADC)
extern volatile int32_t dgWinSum;
extern volatile uint32_t dgWinSq;
extern volatile uint8_t dgNew;
static int32_t dgPSum = 0;				//cong don trong 1 chu ky UART (500ms ~ 25 cua so)
static uint32_t dgPSq = 0;
static uint16_t dgPWin = 0;
extern volatile uint16_t dgTick;		//r_cg_timer_user.c: +1 moi 50us
extern volatile uint32_t dgIsrSum;		//r_cg_adc_user.c: thoi gian ISR ADC (clock)
extern volatile uint16_t dgIsrN, dgIsrMax;
extern volatile int16_t dgPosPk, dgNegPk, dgCutD;
extern volatile uint16_t dgCutN;
static uint16_t dgLoopT0 = 0, dgLastStart = 0;
static uint32_t dgPTicks = 0, dgPWorkSum = 0;	//trong 1 chu ky UART: tong nhip 50us, tong nhip xu ly
static uint16_t dgPLoops = 0, dgPWorkMax = 0;
static void currDiagTask(void);
#endif
void disSOCCalcu(unsigned char *state);
boolean checkPP(boolean checkEnable);
battMin_t battMinCal;
/* End user code. Do not edit comment generated here */
void R_MAIN_UserInit(void);

/***********************************************************************************************************************
* Function Name: main
* Description  : This function implements main function.
* Arguments    : None
* Return Value : None
***********************************************************************************************************************/
void main(void)
{
    R_MAIN_UserInit();
    /* Start user code. Do not edit comment generated here */
	memcpy(currentADCMAX, currentADCMAXCHARGE, sizeof(currentADCMAX));
	memcpy(shortCntMAX, shortCntMAXDIS, sizeof(shortCntMAX));
	shortFastConfirm = 0;
	shortConfirm = 0;
	BUZZER = 0;
	RELAY = 0;
	ON_24V_MCU = disResumeBoot ? 1 : 0;
	SD_PP = 0;
	LED_GREEN = 1;
	LED_YELLOW = 1;
	LED_RED = 0;
	if (disResumeBoot) {
		//cho ~50ms cho loc Vbat / HV on dinh (duong thuong co 500ms SYS_STARTUP): log ban khoi dong, dau phien xa
		//va kiem Vbat khong doc gia tri dang len tu 0 (test 2026-12-08: log ghi Vbat 0V / 14.4V)
		uint8_t n = 0;
		while (n < 50) {
			if (checkTAU0_2flag() == 0) {
				currRmsUpdate();
				hvRmsUpdate();
				R_WDT_Restart();
				setTAU0_2flag();
				n++;
			}
		}
		//bo SYS_STARTUP (doc chan test P1.0) va SYS_INIT: vao xa du trinh tu (reset da tat PP / PWM / relay)
		timeOfChargeState = ABS_TIME_20MIN;
		SOC = 5;
		sysCom.state = SYS_DIS;
		sysCom.stateOld = SYS_DIS;
	} else {
		sysCom.state = SYS_STARTUP;
		sysCom.stateOld = SYS_STARTUP;
	}
	while (1U) {
		if (checkTAU0_2flag() == 0) {
#ifdef CURR_DIAG
			dgLoopT0 = dgTick;		//do vong main: chu ky giua 2 lan bat dau, thoi gian xu ly den setTAU0_2flag
			dgPTicks += (uint16_t) (dgLoopT0 - dgLastStart);
			dgLastStart = dgLoopT0;
			if (dgPLoops < 65000)
				dgPLoops++;
#endif
			currRmsUpdate();		//RMS dong (can bac 2) tinh o day, khong trong ISR ADC
			hvRmsUpdate();			//HV (V) tu gia tri loc ISR
#ifdef CURR_DIAG
			currDiagTask();
#endif
			uartSendData();
#ifdef TEST_WDT_RESET
			if (testWdtHang) {
				while (1) {		//khong DI: ngat TRD / ADC / ngan mach van chay nhu khi main treo that
				}
			}
#endif
			R_WDT_Restart();
			switch (sysCom.state) {
			case SYS_STARTUP: //delay 400mS to wait stable VCC for MCU
				setupTestCheck();
				if (sysCom.cnt < 500) {
					sysCom.cnt++;
					if (sysCom.cnt > 100) {
						if (P1_bit.no0 == 0)
							varCntTest++;
					}
				} else {
					if (varCntTest > 350)
						timeOfChargeState = 0;
					else
						timeOfChargeState = ABS_TIME_20MIN; //15 v9.1.0, 12 (4h) tu v9.2.2
					clearTestCheck();
					sysCom.state = SYS_INIT;
				}
				break;
			case SYS_INIT:
				//check lineFlag or buttonFlag
				if (sysDis.pushButton) {
					if (Vbat_data.RMS > 1800) {
						SOC = 5;
						setPowerMCU_ON();
						//memcpy(currentMAX, current_ADC_DIS_MAX, 12);
						sysCom.state = SYS_DIS;
					}
				} else if (sysCharg.lineFlag == 1) {
					SOC = 1;
					setPowerMCU_ON();
					//memcpy(currentMAX, current_ADC_CHARGE_MAX, 12);
					sysCom.state = SYS_CHARGE;
				}
				break;
			case SYS_DIS:
				setPowerMCU_ON();
				if (sysCom.cnt <= 60000) {
					if (sysCom.cnt == 0) {
						shortRetryCnt = 0;
						shortRetryHold = 0;
						shortQuietCnt = 0;
						sysDis.state = DIS_WAIT;
						doneCalcuRMS = 0;
						outputShortFlag = 0;
						bulkTimeout = 0;		//mat luoi: lan nap sau duoc chay bulk day du lai
						memset(overRMScnt, 0, sizeof(overRMScnt));	//du 8 bac (cu: 7, bo sot bac 105%)
						//memcpy(currentMAX, current_ADC_DIS_MAX, 12);
						if (disResume) {
							//tu SYS_AUTO_DIS dang chay inverter: relay da nha, PP / PWM / kiem PP dang bat,
							//nguong ngan mach / qua tai da la che do xa -> bo qua trinh tu khoi dong, vao thang DIS_CHECK_LINE
							disResume = 0;
							sysDis.state = DIS_CHECK_LINE;
							sysDis.underBattVolCnt = 0;
							sysDis.noLoadCnt = 0;
							sysCom.buzzState = BUZZ_DIS;
							sysCom.ledState = LED_DIS;
							sysCom.cnt = SYS_DELAY_CHECK_LINE;
						}
					}
					sysCom.cnt++;
				}
				switch (sysDis.state) {
				case DIS_WAIT:
					//tu chay lai sau reset: Vbat (loc da on dinh sau ~100ms) qua thap thi tat may, khong giu nguon
					if (disResumeBoot && (sysCom.cnt == 100)) {
						disResumeBoot = 0;
						if (Vbat_data.RMS < DIS_RESUME_VMIN) {
							sysCom.state = SYS_STOP;
							break;
						}
					}
					sysDis.PWMflag = FALSE;
					sysDis.checkPPflag = FALSE;
					sysDis.PPflag = FALSE;
					sysDis.underBattVolCnt = 0;
					sysDis.noLoadCnt = 0;
					sysCom.buzzState = BUZZ_DIS;
					sysCom.ledState = LED_DIS;
					setDutyDEC(0);
					outVoltageSet(227);
					memcpy(currentADCMAX, currentADCMAXDIS,
							sizeof(currentADCMAX));
					memcpy(shortCntMAX, shortCntMAXDIS, sizeof(shortCntMAX));
					shortFastConfirm = 1;
					shortConfirm = 0;
					outputShortFlag = 0;
					memset(overSHORTcnt, 0, sizeof(overSHORTcnt));
					//bao ve relay: con hut luoi (luoi sut, LINE_IN = 0 ma motor van chay) thi cho dong nho
					//moi nha, toi da RELAY_WAIT_MAX. Dat lai moc cnt de PP / PWM van cach luc nha relay 1.4s / 2s.
					//Dang cho ma luoi co lai thi ve nap luon, relay khong doi trang thai
					if ((sysDis.relayFlag == TRUE) && (sysCharg.lineFlag == 1))
						sysCom.state = SYS_CHARGE;
					else if ((sysCom.cnt >= SYS_DELAY_RELAY_DIS)
							&& ((sysDis.relayFlag == FALSE)
									|| (currIdleWin >= RELAY_IDLE_WIN_DIS)
									|| (sysCom.cnt >= SYS_DELAY_RELAY_DIS + RELAY_WAIT_MAX))) {
						sysCom.cnt = SYS_DELAY_RELAY_DIS;
						sysDis.state = DIS_RELAY_ON;
					}
					break;
				case DIS_RELAY_ON:
					sysDis.relayFlag = FALSE;
					if (sysCom.cnt > SYS_DELAY_PP)
						sysDis.state = DIS_PP_ON;
					break;
				case DIS_PP_ON:
					sysDis.PPflag = TRUE;
					if (sysCom.cnt > SYS_DELAY_CHECK_PP)
						sysDis.state = DIS_CHECK_PP_ON;
					break;
				case DIS_CHECK_PP_ON:
					sysDis.checkPPflag = TRUE;
					if (sysCom.cnt > SYS_DELAY_PWM)
						sysDis.state = DIS_PWM_ON;
					break;
				case DIS_PWM_ON:
					sysDis.PWMflag = TRUE;
					if (sysCom.cnt > SYS_DELAY_CHECK_LINE) {
						sysDis.state = DIS_CHECK_LINE;
					}
					break;
				case DIS_CHECK_LINE:
					if (sysCharg.lineFlag == 1)
						sysCom.state = SYS_CHARGE;
					break;
				}
				//bao ve qua tai 1, check after 1 cycle of AC output (calculated rms current)
				//relay con hut luoi (DIS_WAIT cho dong nho) thi tai dang chay bang luoi: dung nguong luoi
				if (doneCalcuRMS == 1) {
					for (overCurrentCnt = 0; overCurrentCnt <= 7;
							overCurrentCnt++) {
						if (out_curr_data.RMS
								>= (uint16_t) ((uint32_t) overRMSratio[overCurrentCnt]
										* (sysDis.relayFlag ? OUTPUT_GRID_OVERLOAD : OUTPUT_DIS_OVERLOAD2) / 100))
							overRMScnt[overCurrentCnt]++;
						else {
							if (overRMScnt[overCurrentCnt] > 0)
								overRMScnt[overCurrentCnt]--;
						}
						if (overRMScnt[overCurrentCnt]
								>= overRMScntMAX[overCurrentCnt]) {
							sysCom.state = SYS_DIS_ERR;
							sysDis.errCode = 0x01;
							sysDis.errCnt++;
							break;		//1 lan cat / cua so: khong tang errCnt 2 lan khi 2 bac cung dat
						}
					}
					if (out_curr_data.RMS < 320)
						outVoltageSet(227 + out_curr_data.RMS / 40);
					else
						outVoltageSet(232);
					//bao ve AQ yeu
					switch (battMinCal.battMinCalState) {
					case 0: //Dòng lớn
						vbatMIN = 1920;
						if (out_curr_data.RMS < 3) {
							if (battMinCal.noLoadCnt < 720000) //tương đương 4h-720000
								battMinCal.noLoadCnt++;
							else {
								battMinCal.battMinCalState = 1;
								vbatMIN = 2380;
							}
						} else
							battMinCal.noLoadCnt = 0;
						break;
					case 1: //Dòng nhỏ
						if (out_curr_data.RMS >= 3) //tương đương 30s
							battMinCal.battMinCalState = 0;
						battMinCal.noLoadCnt = 0;
						break;
					}
					doneCalcuRMS = 0;
				}
				//bao ve AQ yeu
				if (Vbat_data.RMS < vbatMIN) {
					if (sysDis.underBattVolCnt < 1000) {
						sysDis.underBattVolCnt++;
					} else {
						sysCom.state = SYS_DIS_ERR;
						sysDis.errCode = 0x03;
						sysDis.errCnt += 2;
					}
				} else
					sysDis.underBattVolCnt = 0;
				// output short circuit protect
				// output short circuit protect: cat cau H, thu lai toi da SHORT_RETRY_MAX lan (loc dong nap tu), qua so lan thi chot loi
				if (shortRetryTask()) {
					sysDis.PPflag = FALSE;		//ISR giu push pull, chot loi thi tat
					sysCom.state = SYS_DIS_ERR;
					sysDis.errCode = 0x04;
					if (sysDis.errCnt == 0)
						shortLatchCnt = 0;		//errCnt ve 0 (sau sac) thi dem lai tu dau
					sysDis.errCnt++;
					if (++shortLatchCnt >= SHORT_LATCH_MAX)
						sysDis.errCnt = 4;		//du so dot: ep khoa SYS_STOP o SYS_DIS_ERR
				}
				//low PP voltage
				if (checkPP(sysDis.checkPPflag) == TRUE) {
					sysCom.state = SYS_DIS_ERR;
					sysDis.errCode = 0x05;
					sysDis.errCnt++;
				}
				//protect over time discharge
				if (timeOut10ms == 0) {
					if (sysDis.disCnt < MAX_TIME_DIS)
						sysDis.disCnt++;
					else {
						sysCom.state = SYS_DIS_ERR;
						sysDis.errCode = 0x06;
						sysDis.errCnt += 4;
					}
				}
#if D_TYPE != 0
				// calculate SOC for D ups display
				disSOCCalcu(&SOC);
#endif
				//reset bien chargeState
				if (out_curr_data.RMS > 100) {
					sysDis.noLoadCnt = 0;
					if (Vbat_data.longRMS < 2400)
						sysCharg.chargeState = 0;
				} else {
					if (sysDis.noLoadCnt < 300000)
						++sysDis.noLoadCnt;
					else {
						if (Vbat_data.longRMS < 2550)
							sysCharg.chargeState = 0;
					}
				}
				//reset time counter online if battery not full
				if (Vbat_data.longRMS < 2550) {
					sysCharg.timeOnline.day = 0;
					sysCharg.timeOnline.minute = 0;
				}
#ifdef TEST_DIS_CYCLE
				//PWM chay du 5s -> cnt = 0: vong sau ve DIS_WAIT (tat PP/PWM), chay lai relay -> PP -> kiem PP -> PWM
				if (testCycleOn && (sysCom.state == SYS_DIS) && (sysCom.cnt >= SYS_DELAY_PWM + 5000)) {
					if (++testCycleN >= TEST_DIS_CYCLE)
						testCycleOn = 0;
					sysCom.cnt = 0;
				}
#endif
				break;
			case SYS_DIS_ERR:
#ifdef TEST_DIS_CYCLE
				testCycleOn = 0;	//co loi (vd ngan mach chot 0x04) -> dung test
#endif
				setPowerMCU_ON();
				disResume = 0;					//vd loi 0x07 ghi de SYS_DIS cung vong: lan vao SYS_DIS sau phai di du trinh tu
				outputShortFlag = 0;
				sysDis.PPflag = FALSE;
				sysDis.PWMflag = FALSE;
				sysDis.relayFlag = FALSE;		//loi luc DIS_WAIT relay con hut luoi (vd qua tai luoi khi cho dong nho): tach khoi luoi
				sysCom.ledState = LED_ERRSTATE;
				sysCom.buzzState = BUZZ_ERR;
				if (sysCom.cnt < 7002) {
					++sysCom.cnt;
				} else {
					if (sysDis.errCnt >= 4)
						sysCom.state = SYS_STOP;
					else {
						sysCom.state = SYS_DIS;
						sysDis.errCode = 0;
					}
				}
				if ((sysCharg.lineFlag == 1) && (sysCom.cnt >= 1000))
					sysCom.state = SYS_CHARGE;
				break;
			case SYS_STOP:
				sysDis.PWMflag = FALSE;
				sysDis.PPflag = FALSE;
				sysDis.relayFlag = FALSE;
				sysCom.ledState = LED_OFF;
				setPowerMCU_ON();
				//giu nguon toi khi bo dem luu xong (co the phai xoa block), toi da 3s
				if ((sysCom.cnt < 301) || (logCntPend() && (sysCom.cnt < 3000))) {
					sysCom.cnt++;
				} else
					sysCom.state = SYS_OFF;
				sysCom.buzzState = BUZZ_STOP;
				break;
			case SYS_OFF:
				clearPowerMCU_ON();
				if (sysCharg.lineFlag == 1) {
					sysCom.state = SYS_CHARGE;
				}
				sysDis.disCnt = 0;
				sysDis.PWMflag = FALSE;
				sysDis.PPflag = FALSE;
				sysCom.buzzState = BUZZ_OFF;
				sysCom.ledState = LED_OFF;
				break;
			case SYS_CHARGE:
				sysDis.disCnt = 0;
				sysDis.PWMflag = FALSE;
				sysDis.PPflag = FALSE;
				sysDis.errCnt = 0;
				sysCom.buzzState = BUZZ_CHARGE;
				setPowerMCU_ON();
				if (sysCom.cnt < 65000) {
					sysCom.cnt++;
				}
				if (sysCom.cnt < SYS_DELAY_RELAY_CHARGE) {
					if (sysCom.cnt == 1) {
						doneCalcuRMS = 0;
						chargePIreset();
						bulkTiming = 0;		//thoi gian bulk tinh lai tu lan vao SYS_CHARGE nay (khong cong thoi gian xa)
						memset(overRMScnt, 0, sizeof(overRMScnt));	//du 8 bac (cu: 7, bo sot bac 105%)
						memcpy(currentADCMAX, currentADCMAXCHARGE,
								sizeof(currentADCMAX));
						memcpy(shortCntMAX, shortCntMAXCHARGE,
								sizeof(shortCntMAX));
						shortFastConfirm = 0;
						shortConfirm = 0;
						outputShortFlag = 0;
						sysCharg.errCode = 0;
						memset(overSHORTcnt, 0, sizeof(overSHORTcnt));
					}
					sysCharg.resetChargCnt = 0;
					//relay con hut tu DIS_WAIT (luoi co lai khi cho dong nho): tai dang noi luoi, bao ve ngay
					//khong doi het SYS_DELAY_RELAY_CHARGE (cu: xoa co ngan mach, bo qua qua tai 2.5s)
					if ((sysCom.cnt > 1) && (sysDis.relayFlag == TRUE))
						chargeGridProtect();
					else
						outputShortFlag = 0;
				} else if (chgWaitS != 0) {
					//bao ve relay: dang cho sau loi nap -> relay nha, van nap AQ; mat luoi thi sang xa
					outputShortFlag = 0;
					if (sysCharg.lineFlag == 0)
						sysCom.state = SYS_DIS;
				} else {
					sysDis.relayFlag = TRUE;
					chargeGridProtect();
					//check if GRID off, change to DISCHARGE STATE
					if ((sysCom.cnt >= SYS_DELAY_RELAY_CHARGE + 400)
							&& (sysCharg.lineFlag == 0))
						sysCom.state = SYS_DIS;
				}
#ifdef TEST_FORCE_FLOAT
				//test: ep chargeState = testForceState (mac dinh 2 float; UART AA BB CC DD E2 <n>, n > 2 = chay binh thuong)
				if (testPIreset) {		//doi he so PI qua UART -> reset khau I
					testPIreset = 0;
					chargePIreset();
				}
				if ((testForceState <= 2) && (sysCharg.chargeState != testForceState)) {
					sysCharg.chargeState = testForceState;
					sysCharg.timeStartState1 = sysCom.clock.per20minutes;	//khong reset PI: ramp nhu chuyen state that
				}
#endif
#ifdef TEST_RELAY
				if (testAutoDisNow) {		//ep tu xa: vao float, du so ngay -> cho relay hut + dong nho 5s
					testAutoDisNow = 0;
					sysCharg.chargeState = 2;
					sysCharg.timeOnline.day = AUTO_DIS_PERIOD_DAY;
				}
#endif
				switch (sysCharg.chargeState) {
				case 0:			//charge const power state (bulk, nap max)
					sysCom.ledState = LED_CHARGE;
					sysCharg.floatVoltageSet = 3300;
					if (bulkTiming == 0) {
						bulkStart20m = sysCom.clock.per20minutes;
						bulkTiming = 1;
					}
					//tran bulk: binh hong khong len toi nguong hap thu thi thoi nap max, sang float
					if ((uint16_t) (sysCom.clock.per20minutes - bulkStart20m) >= BULK_MAX_20MIN) {
						bulkTimeout = 1;
						bulkTiming = 0;
						sysCharg.chargeState = 2;	//khong reset PI: ramp tu Vbat xuong/len float
						break;
					}
					if (Vbat_data.longRMS < 2484)
						SOC = 1;
					else if (Vbat_data.longRMS < 2600)
						SOC = 2;
					else if (Vbat_data.longRMS < (vAbsSet() - VABS_ENTRY_MARGIN))	//nguong vao hap thu theo bu nhiet (cu: 2900)
						SOC = 3;
					else {
						sysCharg.timeStartState1 = sysCom.clock.per20minutes;
						sysCharg.chargeState = 1;	//I = 0 tu bulk, ramp tu Vbat: chuyen khong giat
						bulkTiming = 0;
						bulkTimeout = 0;			//len duoc nguong hap thu: binh nap duoc binh thuong
					}
					break;
				case 1:		//hap thu / can bang: Vabs(T) trong timeOfChargeState x 20 phut
					SOC = 4;
					sysCom.ledState = LED_CHARGE;
					sysCharg.floatVoltageSet = vAbsSet();	//cu: 3000 co dinh
					sysCharg.timeOnline.day = 0;
					sysCharg.timeOnline.minute = 0;
					//per20minutes quan 65535 -> 0 nhu uint16 nen phep tru khong dau dung ca khi tran
					if ((uint16_t) (sysCom.clock.per20minutes - sysCharg.timeStartState1)
							>= timeOfChargeState) {
						sysCharg.chargeState = 2;	//khong reset PI: ramp ap dat xuong float
					}
					break;
				case 2:	//charge floating voltage state
					SOC = 5;
					sysCom.ledState = LED_FULLCHARGE;
					sysCharg.floatVoltageSet = vFloatSet();	//cu: 2730 co dinh
					//sau AUTO_DIS_PERIOD_DAY ngay float lien tuc thi tu xa (cu: 30 ngay)
					//bao ve relay: chi tu xa khi relay dang hut va cua dung yen (dong nho 5s), tranh nha relay luc motor chay
					if (sysCharg.timeOnline.day < AUTO_DIS_PERIOD_DAY)
						timeOnlineContinuos();
					else if ((sysDis.relayFlag == TRUE) && (currIdleWin >= RELAY_IDLE_WIN_AUTO)) {
						sysCom.state = SYS_AUTO_DIS;
						sysCom.autoDisState = 0;
					}
					break;
				}
				if ((chgWaitS != 0) && (sysDis.relayFlag == FALSE))
					sysCom.ledState = LED_CHARGE_ERR;		//dau ra dang cat co chu y sau loi nap
				//PI to conftrol float voltage
				chargeVolADJ(sysCharg.floatVoltageSet);
				//reset chargeState if Vbat < Vfloat(T) - 80 over 60s (cu: 2650 co dinh, sat float khi nong)
#ifdef TEST_FORCE_FLOAT
				sysCharg.resetChargCnt = 0;
#endif
				if (bulkTimeout)
					sysCharg.resetChargCnt = 0;		//binh khong len duoc hap thu: khong lap lai bulk 20h
				if (sysCharg.resetChargCnt < 60000) {
					if ((bulkTimeout == 0) && (Vbat_data.longRMS < (vFloatSet() - VRESET_MARGIN)))
						sysCharg.resetChargCnt++;
					else
						sysCharg.resetChargCnt = 0;
				} else {
					sysCharg.resetChargCnt = 0;
					sysCharg.chargeState = 0;
				}
				break;
			case SYS_AUTO_DIS:
				setPowerMCU_ON();
				switch (sysCom.autoDisState) {
				case 0: //delay 50ms
					sysDis.PPflag = FALSE;
					sysDis.PWMflag = FALSE;
					sysDis.checkPPflag = FALSE;
					sysDis.underBattVolCnt = 0;
					autoDisLightMs = 0;
					autoDisLowVMs = 0;
					shortRetryCnt = 0;
					shortRetryHold = 0;
					shortQuietCnt = 0;
					memset(overRMScnt, 0, sizeof(overRMScnt));	//du 8 bac (cu: 7, bo sot bac 105%)
					memcpy(currentADCMAX, currentADCMAXDIS,
							sizeof(currentADCMAX));
					memcpy(shortCntMAX, shortCntMAXDIS, sizeof(shortCntMAX));
					shortFastConfirm = 1;
					shortConfirm = 0;
					outputShortFlag = 0;
					memset(overSHORTcnt, 0, sizeof(overSHORTcnt));
					//timeOnline reset luc nha relay (case 2): bo tu xa o case 2 thi khong phai doi lai AUTO_DIS_PERIOD_DAY
					sysCom.buzzState = BUZZ_DIS;
					sysCom.ledState = LED_AUTO_DIS;
					doneCalcuRMS = 0;
					if (sysCom.cnt < 50)
						++sysCom.cnt;
					else {
						sysCom.cnt = 0;
						++sysCom.autoDisState;
					}
					break;
				case 1:
					sysDis.PPflag = TRUE;
					if (sysCom.cnt < 200) {
						sysCom.cnt++;
						if (sysCom.cnt >= 150) {
							sysDis.checkPPflag = TRUE;
						} else
							sysDis.checkPPflag = FALSE;
					} else {
						sysCom.cnt = 0;
						++sysCom.autoDisState;
					}
					break;
				case 2:
					sysDis.PPflag = FALSE;
					sysDis.checkPPflag = FALSE;
					if (sysCom.cnt < 50)
						sysCom.cnt++;
					else if (currIdleWin >= RELAY_IDLE_WIN_AUTO) {
						sysDis.relayFlag = FALSE;
						sysCharg.timeOnline.day = 0;
						sysCharg.timeOnline.minute = 0;
						sysCom.cnt = 0;
						++sysCom.autoDisState;
					} else {
						//bao ve relay: cua vua chay trong luc kiem PP -> bo tu xa, relay van hut, ve nap (giu chargeState)
						sysCom.state = SYS_CHARGE;
					}
					break;
				case 3:
					if (sysCom.cnt >= SYS_DELAY_CHECK_PP - SYS_DELAY_RELAY_DIS) {
						sysDis.checkPPflag = TRUE;
					} else {
						sysDis.checkPPflag = FALSE;
					}
					if (sysCom.cnt < SYS_DELAY_PWM - SYS_DELAY_RELAY_DIS) {
						++sysCom.cnt;
						if (sysCom.cnt < SYS_DELAY_PP - SYS_DELAY_RELAY_DIS)
							sysDis.PPflag = FALSE;
						else {
							sysDis.PPflag = TRUE;
						}
						sysDis.PWMflag = FALSE;
					} else {
						sysDis.PWMflag = TRUE;
					}
					//tran thoi gian xa AUTO_DIS_MAX_MIN (cu: 1 ngay)
					if (((uint32_t) sysCharg.timeOnline.day * 1440
							+ sysCharg.timeOnline.minute) >= AUTO_DIS_MAX_MIN) {
						logAutoDisEnd(LOG_AD_TIME);
						backToChargeSystem();
						break;
					} else
					{
						timeOnlineContinuos();
						//tai nho on dinh AUTO_DIS_SETTLE_MS (cua chay thi bo qua dien ap) + ap thap lien tuc AUTO_DIS_END_MS
						if (out_curr_data.RMS < AUTO_DIS_LIGHT_LOAD) {
							if (autoDisLightMs < AUTO_DIS_SETTLE_MS)
								autoDisLightMs++;
						} else
							autoDisLightMs = 0;
						if ((autoDisLightMs >= AUTO_DIS_SETTLE_MS)
								&& (Vbat_data.longRMS < AUTO_DIS_VEND)) {
							if (++autoDisLowVMs >= AUTO_DIS_END_MS) {
								logAutoDisEnd(LOG_AD_VEND);
								backToChargeSystem();
								break;
							}
						} else
							autoDisLowVMs = 0;
						// kiem tra AQ yeu, bat ke tai (cu: 2250)
						if (Vbat_data.longRMS < AUTO_DIS_VMIN_LOAD) {
							if (sysDis.underBattVolCnt < 2000) {
								sysDis.underBattVolCnt++;
							} else {
								logAutoDisEnd(LOG_AD_VMIN);
								backToChargeSystem();
							}
						} else
							sysDis.underBattVolCnt = 0;
						//bao ve qua tai 1, check after 1 cycle of AC output (calculated rms current)
						if (doneCalcuRMS == 1) {
							for (overCurrentCnt = 0; overCurrentCnt <= 7;
									overCurrentCnt++) {
								if (out_curr_data.RMS
										>= (uint16_t) ((uint32_t) overRMSratio[overCurrentCnt]
												* OUTPUT_DIS_OVERLOAD2 / 100))
									overRMScnt[overCurrentCnt]++;
								else {
									if (overRMScnt[overCurrentCnt] > 0)
										overRMScnt[overCurrentCnt]--;
								}
								if (overRMScnt[overCurrentCnt]
										>= overRMScntMAX[overCurrentCnt]) {
									logAutoDisEnd(LOG_AD_OVERLOAD);
									backToChargeSystem();
									break;	//khong ghi log 2 lan
								}
							}
							doneCalcuRMS = 0;
						}
						//ngan mach: thu lai nhu luc mat dien (giu cau H tat 5ms, toi da 2 lan), het luot thi dung tu xa,
						//chi 1 dot (khong chay lai sau 7s nhu SYS_DIS) de cau H chap that khong chiu them
						if (shortRetryTask()) {
							outputShortFlag = 0;
							sysDis.PPflag = FALSE;
							sysDis.PWMflag = FALSE;
							logAutoDisEnd(LOG_AD_SHORT);
							backToChargeSystem();
						}
					}
					break;
				}
#if D_TYPE != 0
				disSOCCalcu(&SOC);
#endif
				setDutyDEC(0x320);
				if (sysCharg.lineFlag == 0) {
					//inverter dang chay du (case 3, PWM bat): sang xa khong tat dau ra.
					//Case 0-2 (relay con hut luoi) hoac PWM chua bat: di trinh tu xa binh thuong (DIS_WAIT)
					if ((sysCom.autoDisState == 3) && (sysDis.PWMflag == TRUE) && (sysCom.state == SYS_AUTO_DIS))
						disResume = 1;
					sysCom.state = SYS_DIS;
					sysCharg.timeOnline.day = 0;
					sysCharg.timeOnline.minute = 0;
				} else {
					if (checkPP(sysDis.checkPPflag) == TRUE) {
						logAutoDisEnd(LOG_AD_PP);
						backToChargeSystem();
					}
				}
				break;
			case SYS_CHARGE_ERR:
				if (sysCom.cnt == 0) {
					//bao ve relay: moi lan loi nap, thoi gian cho hut relay lai x2 (5s, 10s, ... tran 30 phut)
					chgWaitS = (chgErrLvl >= CHG_ERR_LVL_MAX) ?
							CHG_WAIT_MAX_S : (uint16_t) ((uint16_t) CHG_WAIT_MIN_S << chgErrLvl);
					if (chgErrLvl < CHG_ERR_LVL_MAX)
						chgErrLvl++;
					chgOkS = 0;
				}
				setPowerMCU_ON();
				outputShortFlag = 0;
				sysDis.PWMflag = FALSE;
				sysDis.PPflag = FALSE;
				sysDis.relayFlag = FALSE;
				sysCom.ledState = LED_CHARGE_ERR;
				if (sysCharg.lineFlag == 0)
					sysCom.state = SYS_DIS;
				else {
					if (sysCom.cnt < 5002) {
						++sysCom.cnt;
					} else
						sysCom.state = SYS_CHARGE;
				}
				break;
			}
			//FW nap nham phan cung (muc offset kenh dong khac CURR_ZERO_ADC): khoa o loi 0x07, tat PP / PWM / relay,
			//chi cho tat bang nut (SYS_STOP -> SYS_OFF). Co luoi thi SYS_OFF -> SYS_CHARGE lai bi khoa ve loi
			if (currHwErr && (sysCom.state != SYS_STARTUP) && (sysCom.state != SYS_STOP)
					&& (sysCom.state != SYS_OFF)) {
				sysCom.state = SYS_DIS_ERR;
				sysDis.errCode = 0x07;
				sysDis.PPflag = FALSE;
				sysDis.PWMflag = FALSE;
				sysDis.relayFlag = FALSE;
				sysCom.ledState = LED_ERRSTATE;
				sysCom.buzzState = BUZZ_ERR;
			}
			if (sysCom.state != SYS_STARTUP) {
				if (timeOut10ms == 0) {
					buzzerUpdate(sysCom.buzzState, sysDis.errCode);
					timeOut10ms = 9;
				} else
					--timeOut10ms;
#if D_TYPE != 0
				if ((D_TYPE == 0) || (varCntTest > 350)|| (timeOfChargeState == 0))
					ledUpdate(sysCom.ledState, sysDis.errCode);
				else
					LED_D_UPDATE(SOC, sysCom.ledState);
#else
				ledUpdate(sysCom.ledState, sysDis.errCode);
#endif
				warnTask();				//sau ledUpdate: den do bao de len den nap
				if ((sysCom.state == SYS_DIS)
						|| (sysCom.state == SYS_DIS_ERR)) {
					if (sysDis.pushButton == 0)
						sysDis.released = TRUE;
					if ((sysDis.released == TRUE) && (sysDis.pushButton))
						sysCom.state = SYS_STOP;
				}
				pushButtonCheck(&(sysDis.pushButton)); 		//check push button
				lineInCheck(&sysCharg.lineFlag);
#ifdef TEST_RELAY
				if (testFakeLine)
					sysCharg.lineFlag = 0;
#endif
				chargeErrWaitTask();
				disMarkTask();
				//ISR ngan mach da tat PP, khong bat lai khi state chua chuyen sang ERR
				PPcontrol((outputShortFlag && (sysCom.state != SYS_DIS)
						&& ((sysCom.state != SYS_AUTO_DIS) || (sysCom.autoDisState != 3))) ? FALSE : sysDis.PPflag);	//xa / tu xa (case 3): giu push pull khi retry
				RELAYcontrol(sysDis.relayFlag); 		// control ON/OFF relay
				phaseCalcu(HV_data.RMS);			//calcu phase for PWM adjust
				//SYS_CHARGE khong dung HV: ADC do cam bien nhiet thay khe HV. Roi SYS_CHARGE thi doc HV lai ngay
				adcTempMode = (sysCom.state == SYS_CHARGE) ? 1 : 0;
				tempUpdate();
				if (sysCom.state != sysCom.stateOld) {
					sysCom.stateOld = sysCom.state;
					sysCom.cnt = 0;
				}
			}
			/*if (uartCnt < 1000) {
			 uartCnt++;
			 } else {
			 uartCnt = 0;
			 dataOut[0] = ' ';
			 dataOut[1] = (out_curr_data.RMS % 1000) / 100 + 48;
			 dataOut[2] = (out_curr_data.RMS % 100) / 10 + 48;
			 dataOut[3] = (out_curr_data.RMS % 10) / 1 + 48;
			 R_UART0_Send(dataOut, 4);
			 }*/
			logTask();			//log loi vao data flash (chay nen, moi vong 1ms)
			PWMcontrol(outputShortFlag ? FALSE : sysDis.PWMflag);			//control ON/OFF-adjust duty PWM
#ifdef CURR_DIAG
			{
				uint16_t w = (uint16_t) (dgTick - dgLoopT0);
				dgPWorkSum += w;
				if (w > dgPWorkMax)
					dgPWorkMax = w;
			}
#endif
			setTAU0_2flag();
		}
		if (!logBusy())
			__halt();			//dang chay lenh data flash thi khong HALT, de logTask goi PFDL_Handler
	}
	/* End user code. Do not edit comment generated here */
}

/***********************************************************************************************************************
* Function Name: R_MAIN_UserInit
* Description  : This function adds user code before implementing main function.
* Arguments    : None
* Return Value : None
***********************************************************************************************************************/
void R_MAIN_UserInit(void)
{
    /* Start user code. Do not edit comment generated here */
	logNoinitCheck();	//PHAI dau tien: RAM khong khoi tao rac sau POR, doc la reset parity (kinh_nghiem muc 21)
	//reset luc dang xa: giu nguon MCU ngay (truoc moi viec khac), main vao thang SYS_DIS.
	//Chi khi reset do WDT / lenh la / parity RAM / truy cap trai phep (RESF_RESUME_BITS) va KHONG co LVD:
	//POR (RESF = 0, RAM rac) va LVD (nguon dang sut / dang tat / bi cap nguoc nua voi) -> khoi dong binh thuong
	//Nut dang bam (PB = 1) = nguoi dang bat may: khong tu chay lai. Neu tu chay lai, SYS_DIS hieu lan bam bat
	//la bam TAT (released = TRUE ngay vong dau, nut giu 0.5s -> SYS_STOP): may "bam khong len" (loi test 2026-12-08)
	if ((logResf & RESF_RESUME_BITS) && !(logResf & RESF_LVD) && (PB == 0)
			&& (disMark == DIS_MARK_MAGIC)
			&& (disRsCnt == (uint8_t) ~disRsCntN) && (disRsCnt < DIS_RESUME_MAX)) {
		ON_24V_MCU = 1;
		disMark = 0;			//dau chi dung 1 lan: SYS_DIS dat lai khi chay that
		disRsCnt++;
		disRsCntN = (uint8_t) ~disRsCnt;
		disResumeBoot = 1;
	}
	R_TAU0_Channel0_Start();
	R_TAU0_Channel2_Start();
	ADCdataInit();
	R_ADC_Set_OperationOn();
	R_UART0_Start();
	R_UART0_Receive(&RXdataReceiver, 1);
	logInit();			//mo PFDL, quet data flash (log loi)
#ifdef LOG_DUMP_P40
	if (!disResumeBoot)
		logDumpBoot();	//cap nguon: day log ra P40/TOOL0 (~0.36s). Tu chay lai luc xa thi bo qua
#endif
	EI();
	/* End user code. Do not edit comment generated here */
}

/* Start user code for adding. Do not edit comment generated here */
///////////////////////////
//bao ve relay, goi moi vong main: dem giay cho hut relay lai sau loi nap, ve muc 0 khi relay hut on dinh
//CHG_OK_RESET_S hoac mat luoi; bam nut (canh nhan) thi thu lai ngay, khong ha muc
static void chargeErrWaitTask(void) {
	static uint16_t secPrev = 0;
	static uint8_t btnPrev = 0;
#ifdef LOG_CLR_BTN_S
	static uint8_t btnS = 0, clrBeep = 0;
#endif
	uint16_t sec = sysCom.clock.sec;
	if (sec != secPrev) {
		secPrev = sec;
		if (chgWaitS != 0)
			chgWaitS--;
#ifdef LOG_CLR_BTN_S
		if ((btnS < 255) && (++btnS == LOG_CLR_BTN_S)) {
			logCmd = LOG_CMD_CLEAR;
			clrBeep = WARN_BEEP_MS;
		}
#endif
		if ((sysCom.state == SYS_CHARGE) && (sysDis.relayFlag == TRUE)) {
			if (chgOkS < CHG_OK_RESET_S)
				chgOkS++;
			else
				chgErrLvl = 0;
		}
	}
	if (sysCharg.lineFlag == 0) {
		chgErrLvl = 0;
		chgWaitS = 0;
	}
	if (sysDis.pushButton && (btnPrev == 0))
		chgWaitS = 0;
	btnPrev = sysDis.pushButton;
#ifdef LOG_CLR_BTN_S
	//co luoi (SYS_CHARGE) giu nut > LOG_CLR_BTN_S - 1 giay: xoa log (bo dem + su kien), coi tit 1 tieng WARN_BEEP_MS.
	//buzzWarn dat sau warnTask nen buzzerUpdate vong sau van thay
	if (!sysDis.pushButton || (sysCom.state != SYS_CHARGE))
		btnS = 0;
	if (clrBeep) {
		clrBeep--;
		buzzWarn = 1;
	}
#endif
}
///////////////////////////
//giu nguon khi reset, goi moi vong main: dang chay bang binh (SYS_DIS / SYS_DIS_ERR) thi dat dau;
//co luoi hoac tat co chu dich (SYS_STOP / SYS_OFF) thi xoa dau va bo dem. STARTUP / INIT giu nguyen.
//Xa on dinh DIS_RESUME_OK_MS khong reset thi dem so lan tu chay lai ve 0
static void disMarkTask(void) {
	static uint32_t okMs = 0;
	switch (sysCom.state) {
	case SYS_DIS:
	case SYS_DIS_ERR:
		//bat may bang nut khi mat luoi (POR -> vao thang SYS_DIS) thi cap dem con la RAM rac: khoi tao ve 0,
		//neu khong lan reset sau kiem cap dem sai -> khong tu chay lai (loi test 2026-12-08)
		if (disRsCnt != (uint8_t) ~disRsCntN) {
			disRsCnt = 0;
			disRsCntN = 0xFF;
		}
		disMark = DIS_MARK_MAGIC;
		if (okMs < DIS_RESUME_OK_MS)
			okMs++;
		else if (disRsCnt != 0) {
			disRsCnt = 0;
			disRsCntN = 0xFF;
		}
		break;
	case SYS_STARTUP:
	case SYS_INIT:
		break;
	default:
		disMark = 0;
		disRsCnt = 0;
		disRsCntN = 0xFF;
		okMs = 0;
		break;
	}
}
///////////////////////////
//bao AQ yeu / inverter hong (co trong log, r_log.c), goi moi vong main. Khi cua chay (dong >= 0.5A trong 1s gan nhat)
//bang luoi (SYS_CHARGE, relay hut) hoac bang inverter (xa / tu xa, PWM bat): 2 nhip (AQ yeu) / 3 nhip (inverter hong,
//uu tien) den do + coi, moi nhip WARN_BEEP_MS sang / WARN_BEEP_MS tat, nghi WARN_GAP_MS roi lap. Cua dung 1s thi thoi.
//Den xanh / vang van theo trang thai (ledUpdate); buzzerUpdate keu theo buzzWarn o BUZZ_CHARGE / BUZZ_DIS
static void __near warnTask(void) {
	static uint16_t ph = 0;
	uint8_t f = logWarn();
	uint16_t n;
	buzzWarn = 0;
#if D_TYPE != 0
	ledWarnD = 0;
#endif
	if ((f == 0) || (currIdleWin >= RELAY_IDLE_WIN_DIS)
			|| !(((sysCom.state == SYS_CHARGE) && sysDis.relayFlag)
					|| (((sysCom.state == SYS_DIS) || (sysCom.state == SYS_AUTO_DIS)) && sysDis.PWMflag))) {
		ph = 0;					//lan cua chay sau bao ngay tu dau
		return;
	}
	n = (f & LOG_F_INV) ? (3 * 2 * WARN_BEEP_MS) : (2 * 2 * WARN_BEEP_MS);
	if ((ph < n) && ((ph % (2 * WARN_BEEP_MS)) < WARN_BEEP_MS)) {
		buzzWarn = 1;
#if D_TYPE != 0
		ledWarnD = 1;		//ban D: LED_RED = chan D0 cua mach quet den, ghi thang lam sang sai den -> bat den do qua ledDmoi
#else
		LED_RED = 1;
#endif
	}
	if (++ph >= n + WARN_GAP_MS)
		ph = 0;
}
//ngan mach luc xa / tu xa: ISR da cat cau H; giu tat SHORT_RETRY_HOLD_MS roi cho chay lai, toi da SHORT_RETRY_MAX lan.
//Khong ngat trong SHORT_RETRY_QUIET_MS thi xoa bo dem. Tra ve 1 khi het luot (chot loi)
static uint8_t shortRetryTask(void) {
	if (outputShortFlag) {
		shortQuietCnt = 0;
		if (shortRetryCnt >= SHORT_RETRY_MAX)
			return 1;
		if (shortRetryHold < SHORT_RETRY_HOLD_MS)
			shortRetryHold++;	//giu co de PWMcontrol(0) dung sach cau H
		else {
			shortRetryHold = 0;
			shortRetryCnt++;
			outputShortFlag = 0;	//PWMcontrol tu khoi dong lai cau H
		}
	} else if (shortQuietCnt < SHORT_RETRY_QUIET_MS)
		shortQuietCnt++;
	else
		shortRetryCnt = 0;
	return 0;
}
///////////////////////////
//SYS_CHARGE khi relay hut luoi: ngan mach (co ISR) va qua tai nguong luoi -> SYS_CHARGE_ERR
static void __near chargeGridProtect(void) {
	if (outputShortFlag) {
		sysCom.state = SYS_CHARGE_ERR;
		sysCharg.errCode = 4;
		outputShortFlag = 0;
	}
	//bao ve qua tai 1, check after 1 cycle of AC output (calculated rms current)
	if (doneCalcuRMS == 1) {
		for (overCurrentCnt = 0; overCurrentCnt <= 7; overCurrentCnt++) {
			if (out_curr_data.RMS
					>= (uint16_t) ((uint32_t) overRMSratio[overCurrentCnt] * OUTPUT_GRID_OVERLOAD / 100))
				overRMScnt[overCurrentCnt]++;
			else {
				if (overRMScnt[overCurrentCnt] > 0)
					overRMScnt[overCurrentCnt]--;
			}
			if (overRMScnt[overCurrentCnt] >= overRMScntMAX[overCurrentCnt]) {
				sysCom.state = SYS_CHARGE_ERR;
				sysCharg.errCode = 1;
				break;
			}
		}
		doneCalcuRMS = 0;
	}
}
///////////////////////////
void timeOnlineContinuos(void) {
	static uint16_t tick = 0;
	if (sysCharg.timeOnline.minute < 1440) {
		if (tick < 60000)
			tick++;
		else  //60809
		{
			sysCharg.timeOnline.minute++;
			tick = 0;
		}
	} else {
		sysCharg.timeOnline.minute = 0;
		tick = 0;
		sysCharg.timeOnline.day++;
	}
}
///////////////////////////
void backToChargeSystem(void) {
	sysCharg.timeOnline.day = 0;
	sysCharg.timeOnline.minute = 0;
	sysCharg.chargeState = 0;
	sysCom.state = SYS_CHARGE;
}
boolean checkPP(boolean checkEnable) {
	static uint8_t PPCheckCnt = 0;
	boolean resultTemp = FALSE;
	if (checkEnable == TRUE) {
		if (PPCheckCnt < 10) {
			if (HV_data.ADC < 62)
				PPCheckCnt++;
			else
				PPCheckCnt = 0;
		} else
			resultTemp = TRUE;
	} else
		PPCheckCnt = 0;
	return resultTemp;
}
static uint16_t vSetRamp = 0;		//ap dat sau ramp (10mV), 0 = chua khoi tao (lay tu Vbat)
//vao SYS_CHARGE: nap max (TDR03 = 0, I = 0) de mach nap khoi dong duoc (TDR03 = 0x320 thi mach nap khong len),
//ap dat ramp tu Vbat hien tai roi PI tang TDR03 dan
void chargePIreset(void) {
	chargeIacc = 0;
	vSetRamp = 0;
	setDutyDEC(0);
}
//PI nap: duty giam nap = err/PI_KP_DIV + I, I += err/PI_KI_DIV moi 100ms (8/12, cu 2/6 dao dong o 29.9V)
//err > 0: ap cao -> tang duty (giam nap). Khau I kep [0, DUTY_DEC_MAX] chong bao hoa, khong ep kieu float am
//Ap dat doi (chuyen state, bu nhiet) thi ramp VSET_RAMP_STEP moi 100ms, khong nhay bac
uint8_t chargeVolADJ(uint16_t volSet) {
	static uint16_t timeADJ = 0;
	int16_t err;
	int32_t duty;
	if (volSet >= 3300) {
		setDutyDEC(0x00);		//bulk: nap max
		chargeIacc = 0;
		vSetRamp = 0;			//ra bulk: ramp tu Vbat luc do
	} else {
		if (timeADJ < 100)
			timeADJ++;
		else {
			timeADJ = 0;
			if (vSetRamp == 0)
				vSetRamp = Vbat_data.RMS;
			if (vSetRamp + VSET_RAMP_STEP < volSet)
				vSetRamp += VSET_RAMP_STEP;
			else if (vSetRamp > volSet + VSET_RAMP_STEP)
				vSetRamp -= VSET_RAMP_STEP;
			else
				vSetRamp = volSet;
			err = (int16_t) Vbat_data.RMS - (int16_t) vSetRamp;
			chargeIacc += err;
			if (chargeIacc < 0)
				chargeIacc = 0;
			else if (chargeIacc > ((int32_t) DUTY_DEC_MAX * PI_KI_DIV))
				chargeIacc = (int32_t) DUTY_DEC_MAX * PI_KI_DIV;
			duty = err / PI_KP_DIV + chargeIacc / PI_KI_DIV;
			if (duty < 0)
				duty = 0;
			else if (duty > DUTY_DEC_MAX)
				duty = DUTY_DEC_MAX;
			setDutyDEC((uint16_t) duty);
		}
	}
	return 1;
}
//goi moi vong main: lay mau nhiet moi tu ISR (tong 4096 mau ADC ~0.6s), loc IIR 1/16 (~10s, UART/log)
//va loc cham IIR 1/2048 (2048 x 0.6s ~ 20 phut) cho bu nhiet: bo qua nong/nguoi ngan han cua board
void tempUpdate(void) {
	uint32_t sum;
	int32_t x;
	if (tempNew == 0)
		return;
	DI();
	sum = tempAvgSum;
	tempNew = 0;
	EI();
	x = (int32_t) (sum >> 4);		//= ADC trung binh x 256
	if ((x < ((int32_t) TEMP_ADC_MIN << 8)) || (x > ((int32_t) TEMP_ADC_MAX << 8))) {
		tempValid = 0;				//loi cam bien -> dung TEMP_DEFAULT_X10
		return;
	}
	if (tempValid == 0) {
		tempFilt = x;				//mau dau: nap thang
		tempSlow = x << TEMP_SLOW_SHIFT;
		tempValid = 1;
	} else {
		tempFilt += (x - tempFilt) / 16;
		tempSlow += ((x << TEMP_SLOW_SHIFT) - tempSlow) / (1L << TEMP_SLOW_SHIFT);	//x <= 300 x 2^19 < 2^31
	}
}
//ADC x 256 -> nhiet do x10 (do C): T = 25 + (ADC25 - adc) x 1.357
static int16_t tempAdcToX10(int32_t adc256) {
	return (int16_t) (250 + (((int32_t) TEMP_ADC25 * 256 - adc256) * 13570) / 256000);
}
//nhiet do x10 (do C): T = 25 + (ADC25 - adc) x 1.357
int16_t battTempX10(void) {
#ifdef TEMP_TEST_OVERRIDE
	if (tempTestValid)
		return (int16_t) tempTestC * 10;
#endif
	if (tempValid == 0)
		return TEMP_DEFAULT_X10;
	return tempAdcToX10(tempFilt);
}
//nhiet do x10 dung cho bu nhiet: loc cham ~20 phut + tre TEMP_COMP_HYST_X10 (chong nhay 1 bac 10mV o bien lam tron)
//T gia lap qua UART (E1) ap dung ngay, khong qua loc/tre
int16_t __near battTempCompX10(void) {
	static int16_t tHold = TEMP_DEFAULT_X10;
	int16_t t;
#ifdef TEMP_TEST_OVERRIDE
	if (tempTestValid)
		return (int16_t) tempTestC * 10;
#endif
	if (tempValid == 0)
		return TEMP_DEFAULT_X10;
	t = tempAdcToX10(tempSlow >> TEMP_SLOW_SHIFT);
	if ((t >= tHold + TEMP_COMP_HYST_X10) || (t <= tHold - TEMP_COMP_HYST_X10))
		tHold = t;
	return tHold;
}
//ap dat bu nhiet: V = V25 - k x (T - 25), T kep [10, 40] do C, k = kx10/10 (don vi 10mV/do)
uint16_t tempCompVol(uint16_t v25, uint8_t kx10) {
	int16_t t = battTempCompX10();
	if (t < TEMP_COMP_MIN_X10)
		t = TEMP_COMP_MIN_X10;
	else if (t > TEMP_COMP_MAX_X10)
		t = TEMP_COMP_MAX_X10;
	return (uint16_t) ((int16_t) v25 - (int16_t) (((int32_t) kx10 * (t - TCOMP_REF_X10)) / 100));
}
//ap hap thu/can bang: he so -5mV/cell/do theo datasheet da du ha ap khi nong
uint16_t vAbsSet(void) {
	return tempCompVol(VABS_25C, TCOMP_ABS_X10);
}
uint16_t vFloatSet(void) {
	if (timeOfChargeState == 0)	//test mode (P1.0 = 0 luc khoi dong hoac UART AA BB CC DD EE): float co dinh 27.3V, khong bu nhiet
		return VFLOAT_25C;
	return tempCompVol(VFLOAT_25C, TCOMP_FLOAT_X10);
}
#if D_TYPE != 0	//muc AQ cho LED ban D: muc s (1..5) ha xuong khi Vbat < nguong (5 dung nguong cua 4)
static const uint16_t socDownV[5] = { 0, 2000, 2150, 2200, 2300 };
void disSOCCalcu(unsigned char *state) {
	uint8_t s = *state;
	if ((s == 0) || (s > 5))
		return;
	if (s == 5)
		s = 4;
	if (Vbat_data.RMS < socDownV[s])
		*state = (unsigned char) (s - 1);
}
#endif
#if defined(UART_MONITOR) || defined(CURR_DIAG) || defined(UART_FAST_VBAT) || defined(TEST_RELAY) || defined(UART_OVL)
#define UART_FRAME		//co it nhat 1 kieu khung UART (ban phat hanh: khong, chi dump log F1)
#endif
#ifdef UART_FRAME
//khung SerialPlot "Custom Frame": 0xAA + UART_CH x int16 (byteL, byteH) + checksum (tong byte du lieu & 0xFF)
static void uartPut16(uint8_t ch, uint16_t v) {
	dataUartOut[1 + 2 * ch] = (uint8_t) v;
	dataUartOut[2 + 2 * ch] = (uint8_t) (v >> 8);
}
#endif
#ifdef CURR_DIAG
//tu tong d, d^2 cua win cua so: off16 = (trung binh - CURR_ZERO_ADC) x 16, sig16 = do lech chuan (bo trung binh) x 16
static void dgCalc(int32_t sum, uint32_t sq, uint16_t win, int16_t *off16,
		uint16_t *sig16) {
	uint32_t n = (uint32_t) win * DG_WIN;
	int32_t m16, var;
	uint32_t ms256;
	if (n == 0) {
		*off16 = 0;
		*sig16 = 0;
		return;
	}
	m16 = (sum * 16) / (int32_t) n;						//|sum| <= 512 x 3400 -> x16 < 2^31
	ms256 = (sq / n) * 256 + ((sq % n) * 256) / n;		//<= 512^2 x 256 < 2^27
	var = (int32_t) ms256 - m16 * m16;
	if (var < 0)
		var = 0;
	*off16 = (int16_t) m16;
	*sig16 = isqrt32((uint32_t) var);
}
//goi moi vong main: lay cua so moi tu ISR, cong vao tong chu ky UART (500ms)
static void currDiagTask(void) {
	int32_t s;
	uint32_t q;
	if (dgNew) {
		DI();
		s = dgWinSum;
		q = dgWinSq;
		dgNew = 0;
		EI();
		dgPSum += s;		//dump log lau (> 100 cua so) co the tran: chi la so chan doan
		dgPSq += q;
		dgPWin++;
	}
}
//khung chan doan (thay noi dung khung 500ms, cung kich thuoc UART_CH kenh)
static void currDiagFill(void) {
	int16_t off16;
	uint16_t sig16;
	dgCalc(dgPSum, dgPSq, dgPWin, &off16, &sig16);
	uartPut16(0, FIRMWARE_VER);
	uartPut16(1, sysCom.state);
	uartPut16(2, (uint16_t) off16);			//trung binh do: (raw - CURR_ZERO_ADC) x 16, int16, chu ky 500ms
	uartPut16(3, sig16);					//nhieu: do lech chuan sau khi bo trung binh x 16 (count)
	uartPut16(5, out_curr_data.RMS);		//RMS FW dang dung (x100 A)
	uartPut16(6, (uint16_t) (currZero16 - CURR_ZERO_ADC * 16));	//muc 0 tu bam FW dang dung: (currZero - CURR_ZERO_ADC) x 16
	uartPut16(7, currZero);					//muc 0 nguyen dung cho ngan mach / RMS / log
	uartPut16(8, sysDis.errCode);
#ifdef TEST_DIS_CYCLE
	uartPut16(4, testCycleN | (testCycleOn ? 0x8000 : 0));	//b15 = test dang chay, b0-14 = so chu ky xong
#endif
	uartPut16(13, (uint16_t) ((sysDis.relayFlag ? 1 : 0) | (sysDis.PPflag ? 2 : 0)
			| (sysDis.PWMflag ? 4 : 0) | (outputShortFlag ? 8 : 0)));
	//thoi gian: vong main (nhip 50us) va ISR ADC (clock fCLK 16MHz = 1/16 us)
	{
		uint32_t is;
		uint16_t in, im;
		DI();
		is = dgIsrSum;
		in = dgIsrN;
		im = dgIsrMax;
		dgIsrSum = 0;
		dgIsrN = 0;
		dgIsrMax = 0;
		EI();
		//kenh 9-12: dinh duong / am (count quanh currZero) trong 500ms, so lan cat ngan mach, mau lam cat (dau = ban ky)
		DI();
		uartPut16(9, (uint16_t) dgPosPk);
		uartPut16(10, (uint16_t) (-dgNegPk));
		uartPut16(11, dgCutN);
		uartPut16(12, (uint16_t) dgCutD);
		dgPosPk = 0;
		dgNegPk = 0;
		EI();
		uartPut16(14, in ? (uint16_t) (is / in) : 0);					//ISR ADC trung binh (clock)
		uartPut16(15, im);												//ISR ADC max (clock)
		dgPTicks = 0;
		dgPWorkSum = 0;
		dgPLoops = 0;
		dgPWorkMax = 0;
	}
	dgPSum = 0;
	dgPSq = 0;
	dgPWin = 0;
}
#endif
#if defined(UART_FAST_VBAT) || defined(CURR_SCOPE) || defined(UART_OVL) || defined(TEST_RELAY)
extern volatile uint16_t g_uart0_tx_count;
#endif
#ifdef TEST_RELAY
extern volatile uint16_t currWinSeq;
#endif
#ifdef UART_OVL
extern volatile uint16_t currWinSeq;
extern uint8_t overRMScnt[8];
#endif
#ifdef CURR_SCOPE
extern volatile int16_t scFrame[SCOPE_N + 3];
extern volatile uint8_t scState;
#endif
void uartSendData(void) {
#ifdef UART_FRAME
	static uint16_t demUart = 0;
	uint8_t i, sum;
#endif
#ifdef UART_FAST_VBAT
	//test: moi vong main 1ms gui 0xAA + [Vbat tuc thoi (1 mau ADC), Vbat.RMS, TDR03, vSetRamp] int16 + checksum = 10 byte
	uint16_t v;
	if (logDumping() || g_uart0_tx_count)
		return;				//dang dump log / khung truoc chua gui xong: bo qua
	dataUartOut[0] = 0xAA;
	v = (uint16_t) ((uint32_t) Vbat_data.ADC * 4971 / 1000);
	uartPut16(0, v);
	uartPut16(1, Vbat_data.RMS);
	uartPut16(2, TDR03);
	uartPut16(3, vSetRamp);
	sum = 0;
	for (i = 1; i <= 8; i++)
		sum += dataUartOut[i];
	dataUartOut[9] = sum;
	R_UART0_Send(dataUartOut, 10);
	return;
#endif
	if (logDumping())
		return;				//dang dump log qua UART
#ifdef TEST_RELAY
	//test bao ve relay: moi cua so RMS 20ms 1 khung (tools/relay_watch.py), thay khung 500ms
	{
		static uint16_t trSeq = 0;
		uint8_t sub;
		if (currWinSeq == trSeq)
			return;
		if (g_uart0_tx_count)
			return;
		trSeq = currWinSeq;
		if (sysCom.state == SYS_AUTO_DIS)
			sub = sysCom.autoDisState;
		else if ((sysCom.state == SYS_CHARGE) || (sysCom.state == SYS_CHARGE_ERR))
			sub = sysCharg.chargeState;
		else
			sub = (uint8_t) sysDis.state;
		dataUartOut[0] = 0xAA;
		uartPut16(0, trSeq);
		uartPut16(1, out_curr_data.RMS);
		uartPut16(2, sysCom.state);
		uartPut16(3, sub);
		uartPut16(4, (uint16_t) ((RELAY ? 1 : 0) | (sysDis.PPflag ? 2 : 0) | (sysDis.PWMflag ? 4 : 0)
				| (outputShortFlag ? 8 : 0) | (sysCharg.lineFlag ? 16 : 0) | (testFakeLine ? 32 : 0)
				| (LINE_IN ? 64 : 0)));
		uartPut16(5, currIdleWin);
		uartPut16(6, sysCom.cnt);
		uartPut16(7, chgWaitS);
		uartPut16(8, chgErrLvl);
		uartPut16(9, Vbat_data.RMS);
		uartPut16(10, HV_data.RMS);
		uartPut16(11, sysCharg.timeOnline.day);
		uartPut16(12, (sysCom.state == SYS_CHARGE_ERR) ? sysCharg.errCode : sysDis.errCode);
		uartPut16(13, sysDis.pushButton);
		sum = 0;
		for (i = 1; i <= 2 * UART_CH; i++)
			sum += dataUartOut[i];
		dataUartOut[1 + 2 * UART_CH] = sum;
		R_UART0_Send(dataUartOut, 2 + 2 * UART_CH);
		return;
	}
#endif
#ifdef UART_OVL
	//test qua tai: moi cua so 20ms 1 khung (30 byte ~2.6ms o 115200), thay khung 500ms.
	//Gui o vong SAU vong tinh RMS de overRMScnt da duoc may trang thai cap nhat theo RMS nay
	{
		static uint16_t ovlSeq = 0;
		static uint8_t ovlWait = 0;
		if (ovlWait) {
			if (g_uart0_tx_count)
				return;
			ovlWait = 0;
			dataUartOut[0] = 0xAA;
			uartPut16(0, ovlSeq);
			uartPut16(1, out_curr_data.RMS);
			uartPut16(2, sysCom.state);
			uartPut16(3, (sysCom.state == SYS_CHARGE_ERR) ? sysCharg.errCode : sysDis.errCode);
			uartPut16(4, sysDis.errCnt);
			uartPut16(5, Vbat_data.RMS);
			for (i = 0; i < 8; i++)
				uartPut16((uint8_t) (6 + i), overRMScnt[i]);
			sum = 0;
			for (i = 1; i <= 2 * UART_CH; i++)
				sum += dataUartOut[i];
			dataUartOut[1 + 2 * UART_CH] = sum;
			R_UART0_Send(dataUartOut, 2 + 2 * UART_CH);
		} else if (currWinSeq != ovlSeq) {
			ovlSeq = currWinSeq;
			ovlWait = 1;
		}
		return;
	}
#endif
#ifdef CURR_SCOPE
	if (g_uart0_tx_count)
		return;				//khung truoc chua gui xong (khung 500ms tre toi da ~23ms)
	if (scState == 3)
		scState = 0;		//khung scope da gui xong: cho trigger moi
	else if (scState == 2) {
		uint16_t s = 0;
		scFrame[0] = (int16_t) 0xCDAB;	//byte dau AB CD
		for (i = 1; i < SCOPE_N + 2; i++)
			s += (uint16_t) scFrame[i];
		scFrame[SCOPE_N + 2] = (int16_t) s;
		scState = 3;
		R_UART0_Send((uint8_t *) scFrame, 2 * (SCOPE_N + 3));
		return;
	}
#endif
#if defined(UART_MONITOR) || defined(CURR_DIAG)
	if (demUart < UART_PERIOD_MS)
		demUart++;
	else {
		demUart = 0;
		dataUartOut[0] = 0xAA;
#ifdef CURR_DIAG
		currDiagFill();
#else
		uartPut16(0, FIRMWARE_VER);
		uartPut16(1, Vbat_data.RMS);
		uartPut16(2, HV_data.RMS);			//dung yen o SYS_CHARGE (khe HV do nhiet)
		uartPut16(3, out_curr_data.RMS);
		uartPut16(4, sysDis.errCode);
		uartPut16(5, timeOfChargeState);
		uartPut16(6, sysCharg.chargeState);		//0 bulk / 1 hap thu / 2 float
		uartPut16(7, TDR03);				//duty giam nap: 0 = nap max, 0x320 = tat
		uartPut16(8, Vbat_data.longRMS);
		uartPut16(9, sysCharg.floatVoltageSet);	//ap dat (bulk = 3300)
		uartPut16(10, (uint16_t) battTempX10());	//nhiet do x10 (int16)
		uartPut16(11, (uint16_t) (tempFilt >> 4));	//ADC nhiet x16 (de hieu chuan TEMP_ADC25)
		uartPut16(12, sysCom.state);
		uartPut16(13, logStatus());			//log: b0 tat ghi (test), b1 LOG_DISABLE, b2 loi flash, b3 dang dump, b4 dang xoa
#endif
		sum = 0;
		for (i = 1; i <= 2 * UART_CH; i++)
			sum += dataUartOut[i];
		dataUartOut[1 + 2 * UART_CH] = sum;
		R_UART0_Send(dataUartOut, 2 + 2 * UART_CH);
	}
#endif
#ifndef UART_FRAME
	//KHUNG TEST FCT (giu NGUYEN nhu V9.2.1, may test FCT o xuong doc): cu 500 vong main gui 13 byte
	//0xAA, FIRMWARE_VER, Vbat.RMS, HV.RMS, out_curr.RMS, errCode, timeOfChargeState (16 bit, byte thap truoc), khong checksum.
	//KHONG bo / doi khung nay de tiet kiem ROM (ab79de9 da tat nham -> FCT khong doc duoc)
	{
	static uint16_t demUart = 0;
	uint16_t firmware = FIRMWARE_VER;
	if (demUart < 500)
		demUart++;
	else if (!logDumping()) {		//dump log qua UART0 (khong LOG_DUMP_P40): cho dump xong
		demUart = 0;
		dataUartOut[0] = 0xAA;
		dataUartOut[1] = (uint8_t) (firmware);
		dataUartOut[2] = (uint8_t) (firmware >> 8);
		dataUartOut[3] = (uint8_t) (Vbat_data.RMS);
		dataUartOut[4] = (uint8_t) (Vbat_data.RMS >> 8);
		dataUartOut[5] = (uint8_t) (HV_data.RMS);
		dataUartOut[6] = (uint8_t) (HV_data.RMS >> 8);
		dataUartOut[7] = (uint8_t) (out_curr_data.RMS);
		dataUartOut[8] = (uint8_t) (out_curr_data.RMS >> 8);
		dataUartOut[9] = (uint8_t) (sysDis.errCode);
		dataUartOut[10] = (uint8_t) (sysDis.errCode >> 8);
		dataUartOut[11] = (uint8_t) (timeOfChargeState);
		dataUartOut[12] = (uint8_t) (timeOfChargeState >> 8);
		R_UART0_Send(dataUartOut, 13);
	}
	}
#endif
}
/* End user code. Do not edit comment generated here */
