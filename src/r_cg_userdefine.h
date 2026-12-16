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
* File Name    : r_cg_userdefine.h
* Version      : CodeGenerator for RL78/G14 V2.05.09.01 [28 Apr 2025]
* Device(s)    : R5F104AA
* Tool-Chain   : CCRL
* Description  : This file includes user definition.
* Creation Date: 6/2/2026
***********************************************************************************************************************/

#ifndef _USER_DEF_H
#define _USER_DEF_H

/***********************************************************************************************************************
User definitions
***********************************************************************************************************************/

/* Start user code for function. Do not edit comment generated here */
#define	FIRMWARE_VER 922
#define C750 1
#define D_TYPE 0
//define type of UPS
#if C750
//C750
	#define OUTPUT_DIS_OVERLOAD2 	373		//325 V9.1.0  - 290
	#define OUTPUT_GRID_OVERLOAD 	450  //650 V9.1.0
	#define	MAX_TIME_DIS			18000000   //50h
#else
//C1200
	#define OUTPUT_DIS_OVERLOAD2 	466    //450 V9.1.0
	#define OUTPUT_GRID_OVERLOAD 	470  //650 V9.1.0
	#define	MAX_TIME_DIS			26640000	//74h
#endif
//#define TEST_RELAY			//test bao ve relay: UART AA BB CC DD E5 <1/0> gia mat luoi (luoi van co dien = luoi sut),
								//E6 00 ep tu xa (bo 90 ngay); khung UART moi cua so 20ms (tools/relay_watch.py). BAN PHAT HANH PHAI TAT
//#define TEST_GRID_OVL_LOW		//test: nguong qua tai co luoi = 0.5A (co tai la cat) de thu logic cho hut relay x2. BAN PHAT HANH PHAI TAT
#ifdef TEST_GRID_OVL_LOW
	#undef OUTPUT_GRID_OVERLOAD
	#define OUTPUT_GRID_OVERLOAD	50		//bac 105% = 0.53A (2s) ... bac 320% = 1.6A (40ms)
#endif
//over current when grid on
#define SYS_DELAY_INIT 			1000
#define SYS_DELAY_RELAY_DIS		800
#define SYS_DELAY_PP	 		2200
#define SYS_DELAY_CHECK_PP 		2350
#define SYS_DELAY_PWM	 		2800
#define SYS_DELAY_CHECK_LINE	3200
#define SYS_DELAY_RELAY_CHARGE 	2500
//nap AQ VRLA 2x12V (don vi 10mV ca bo). Theo datasheet hang AQ (o 25 do C): float 13.5-13.8V/binh -3mV/cell/do,
//cycle 14.4-15.0V/binh -5mV/cell/do, dong nap max 2.7A (mach nap max 1A). Gia tri *_25C la ap dat o 25 do C
#define TCOMP_REF_X10		250		//moc bu nhiet 25.0 do C
#define VFLOAT_25C			2730	//float 13.65V/binh (tam dai 13.5-13.8)
#define VABS_25C			2900	//hap thu/can bang 14.5V/binh (phia thap dai cycle 14.4-15.0)
#define TCOMP_FLOAT_X10		36		//-3mV/cell/do x 12 cell = -3.6 (10mV)/do
#define TCOMP_ABS_X10		60		//-5mV/cell/do x 12 cell = -6.0 (10mV)/do
#define TEMP_COMP_MIN_X10	100		//kep T khi bu: 10..40 do C (10 do: Vabs 2990 < 30V)
#define TEMP_COMP_MAX_X10	400
#define TEMP_SLOW_SHIFT		11		//loc cham bu nhiet IIR 1/2^11, mau 0.6s -> tau ~20 phut
#define TEMP_COMP_HYST_X10	3		//tre 0.3 do C cho ap dat bu nhiet
#define VRESET_MARGIN		80		//Vbat < Vfloat(T) - 80 trong 60s -> nap lai tu bulk (25 do = 2650 nhu cu)
#define PI_KP_DIV			8		//PI nap: duty = err/PI_KP_DIV + Iacc/PI_KI_DIV, moi 100ms. Cu 2/6: dao dong 4.5Hz o 29.9V (test 2026-12-04)
#define PI_KI_DIV			12
#define VSET_RAMP_STEP		1		//ramp ap dat 1 x 10mV moi 100ms = 0.1V/s
#define VABS_ENTRY_MARGIN	40		//bulk -> hap thu khi longRMS >= Vabs(T) - 40
#define ABS_TIME_20MIN		12		//thoi gian hap thu: 12 x 20 phut = 4h
#define BULK_MAX_20MIN		60		//tran bulk: 60 x 20 phut = 20h khong len toi Vabs(T) - 40 (binh hong / chap cell)
									//-> sang float, khong ve bulk bang nguong Vfloat - 80 nua (tranh vong bulk 20h lien tuc)
#define DUTY_DEC_MAX		0x320	//TDR03 max = tat nap
//tu xa dinh ky (SYS_AUTO_DIS), dem theo vong main 1ms
#define AUTO_DIS_PERIOD_DAY	90		//so ngay float lien tuc truoc khi tu xa
#define AUTO_DIS_MAX_MIN	720		//tran thoi gian xa 12h
#define AUTO_DIS_VEND		2430	//tai nho: longRMS < 24.3V lien tuc AUTO_DIS_END_MS thi ngat
#define AUTO_DIS_LIGHT_LOAD	20		//out_curr_data.RMS < 20 (~0.2A AC) la tai nho
#define AUTO_DIS_SETTLE_MS	120000UL	//tai nho on dinh 2 phut moi xet ap
#define AUTO_DIS_END_MS		240000UL	//ap thap lien tuc 4 phut
#define AUTO_DIS_VMIN_LOAD	2300	//bat ke tai: longRMS < 23.0V trong 2s thi ngat
//bao AQ yeu (Document/phan_tich_binh_yeu.md muc 12): bi cat 0x03 khi moi xa < BATT_WEAK_AS A.s AC (dem dong AC ra)
//trong phien bat dau tu float -> co AQ yeu. Xa >= BATT_WEAK_AS, co motor chay, khong bi cat -> dat, xoa co.
//A.s AC x K (~9.5, dong DC / dong AC khi motor chay) = A.s DC. Cap AQ moi (thu 2026-12-10): ~5.1 Ah DC o dong motor
#if C750
	#define BATT_WEAK_AS	568		//1.5 Ah DC (~30% cap moi) = 1.5 x 3600 / 9.5
#else
	#define BATT_WEAK_AS	0		//C1200: chua co so lieu AQ -> chi ghi log, khong bao
#endif
#define BATT_CUT_IMAX		(OUTPUT_DIS_OVERLOAD2 * 6 / 5)	//dong luc cat > 120% (cua ket / ghi motor) -> khong ket luan
//#define TEST_NO_FLOAT_CHECK	//test: bo dieu kien phien xa phai bat dau tu float (AQ nap day o ngoai). BAN PHAT HANH PHAI TAT
#define INV_SHORT_PWM_MS	500		//ngan mach chot loi 0x04 bat dau trong 500ms dau sau khi bat PWM = loi cau H
#define INV_PP_VBAT_MIN		2000	//loi PP chi tinh inverter hong khi Vbat >= 20V (Vbat thap / mat binh / dut cau chi thi khong)
#define INV_OK_PWM_MS		60000	//PWM chay lien tuc 60s khong loi -> xoa co inverter hong
#define INV_GRID_CHECK_MS	10000	//tu xa chot ngan mach luc bat PWM -> ve luoi 10s khong loi moi dat co inverter hong
#define WARN_GAP_MS			10000	//bao khi cua chay: 2 / 3 nhip (den do + coi) roi nghi 10s, lap lai den khi cua dung
#define WARN_BEEP_MS		150		//1 nhip: keu / sang 150ms, tat 150ms
//bao ve relay: chi nha relay khoi luoi khi dong ra nho (cua dung yen, cat 0.5A khong ho quang)
#define RELAY_IDLE_CURR		50		//out_curr_data.RMS < 50 (0.5A AC) la dong nho
#define RELAY_IDLE_WIN_DIS	50		//DIS_WAIT (luoi sut): dong nho lien tuc 50 cua so RMS (~1s)
#define RELAY_IDLE_WIN_AUTO	250		//vao SYS_AUTO_DIS: dong nho lien tuc 250 cua so (~5s)
#define RELAY_WAIT_MAX		30000	//DIS_WAIT: cho dong nho toi da 30000 vong main (~30s, 1 hanh trinh cua) roi nha bat buoc
//giu nguon khi reset (WDT / LVD / nhieu) luc dang xa: MCU song nho ON_24V_MCU, reset tha chot -> UPS tat.
//Dau trong RAM khong khoi tao (disMark) -> sau reset tu giu nguon, vao thang SYS_DIS
#define RESF_RESUME_BITS	0x96	//RESF: TRAP 0x80, WDTRF 0x10, RPERF 0x04, IAWRF 0x02 -> duoc tu chay lai
#define RESF_LVD			0x01	//LVIRF: co LVD thi khong tu chay lai
#define DIS_RESUME_VMIN		1800	//tu chay lai ma Vbat < 18V (do sau ~100ms) -> tat may (SYS_STOP), nhu dieu kien SYS_INIT
#define DIS_RESUME_MAX		3		//toi da 3 lan tu chay lai ...
#define DIS_RESUME_OK_MS	600000UL	//... cho toi khi xa on dinh 10 phut khong reset thi dem lai tu 0
//#define TEST_WDT_RESET		//test: UART AA BB CC DD E7 -> main treo (ngat van chay) -> reset WDT (~34ms). Dung kem TEST_RELAY (relay_watch.py phim w). BAN PHAT HANH PHAI TAT
//loi khi nap (qua tai / ngan mach phia luoi): cho truoc khi hut relay lai, moi lan loi x2
#define CHG_WAIT_MIN_S		5		//lan loi 1: 5s, roi 10, 20, ... (tinh tu luc nha relay)
#define CHG_ERR_LVL_MAX		9		//tu lan loi thu 10: CHG_WAIT_MAX_S
#define CHG_WAIT_MAX_S		1800	//tran 30 phut
#define CHG_OK_RESET_S		600		//relay hut on dinh 10 phut khong loi -> ve muc 0
//cam bien nhiet trong MCU (ADS = 0x80): 1.05V @25 do C, -3.6mV/do (TYP), ADC ref = VDD 5V
#define TEMP_ADC25			215		//ADC 10bit o 25 do C, hieu chuan sau
#define TEMP_ADC_MIN		120		//ngoai khoang nay coi la loi cam bien (~ +155..-90 do C)
#define TEMP_ADC_MAX		300
#define TEMP_DEFAULT_X10	300		//chua co mau / loi cam bien: gia dinh 30 do C
//#define TEMP_TEST_OVERRIDE		//test: nhan T qua UART (AA BB CC DD E1 <T do C>). BAN PHAT HANH PHAI TAT
//#define TEST_DIS_CYCLE			300		//test: bam nut vao SYS_DIS -> tu lap DIS 5s (PWM) / tat dau ra va chay lai du quy trinh,
										//TEST_DIS_CYCLE lan; vao SYS_DIS_ERR thi dung test. Can CURR_DIAG (tools/dis_cycle_test.py). BAN PHAT HANH PHAI TAT
//#define TEST_FORCE_FLOAT		//test: SYS_CHARGE vao thang float (bo bulk/hap thu, bo reset 60s). BAN PHAT HANH PHAI TAT
//#define UART_FAST_VBAT			//test: UART 1kHz [Vbat tuc thoi, Vbat.RMS, TDR03] thay khung 500ms. BAN PHAT HANH PHAI TAT
//kenh dong ra (CT -> U4B -> ADC kenh 18): muc 0A = Vref offset cua U4B. DOI PHAN CUNG MUC OFFSET THI CHI SUA CURR_ZERO_ADC
//muc 0 tu bam theo trung binh chu ky (currZero), dung chung cho ngan mach, RMS, log
#define CURR_ZERO_ADC			327		//muc 0A danh dinh: R25 10k / R26 4.7k -> 5 x 4.7 / 14.7 = 1.599V -> 327 (cu R26 10k: 2.5V = 512)
								//CHI DUNG CHO BOARD DA DOI R26 = 4.7k. Board cu (2.5V) muc 0 bi kep o 347 -> doc sai
#define CURR_ZERO_DEV_MAX		20		//muc 0 tu bam chi lech toi da +-20 count (~100mV) quanh CURR_ZERO_ADC
#define CURR_GAIN_X1000			11075	//he so dong: RMS (x0.01 A) = sqrt(MS count^2) x 11.075. Hieu chuan 05/12/2026 bang HIOKI PW3335,
										//tai dong co 3.73 A PF 0.87: 0.11075 A/count (lech 0.2%). Cu: floor(sqrt) x 11.5 (doc cao ~2-5%)
//phat hien nap nham FW cho phan cung offset khac (vd board cu R26 10k = 2.5V): CT khong truyen DC nen trung binh
//1 chu ky lech khoi muc 0 > CURR_HW_TOL count lien tiep CURR_HW_BAD_WIN cua so (20ms) = sai phan cung -> loi 0x07
#define CURR_HW_TOL				60		//count (board cu: lech ~+165..185)
#define CURR_HW_BAD_WIN			25		//~0.5s
#define CURR_HW_CHECK_PEAK		250		//chi xet cua so co dinh < 250 (bo qua ngan mach / cat dinh)
#define CURR_ZERO_TRACK_PEAK	100		//chi bam muc 0 khi dinh cua so < 100 count (tai thuong ~65; khong cat dinh, khong ngan mach)
//#define UART_MONITOR		//khung UART 500ms cho SerialPlot (FIRMWARE_VER, Vbat, HV, dong, nap, nhiet, log). Ban phat hanh tat
								//(du ROM cho bao AQ yeu / inverter hong); doc log F1 van chay
//#define UART_OVL			//test: moi cua so RMS 20ms gui 1 khung [seq, RMS, state, errCode, errCnt, Vbat, overRMScnt[8]] (tools/ovl_watch.py). BAN PHAT HANH PHAI TAT
//#define CURR_DIAG			//test: khung UART 500ms = offset / nhieu nen kenh dong (tools/curr_diag.py). Khong doi bao ve. BAN PHAT HANH PHAI TAT
#define DG_WIN					133		//CURR_DIAG: so mau dong moi cua so (= cua so RMS, 133 x 150us ~ 20ms)
#ifdef CURR_DIAG
#define CURR_SCOPE				//test: chup mau dong tho quanh luc |d| >= SCOPE_TRIG, gui khung AB CD (tools/sc_inject.py)
#define SCOPE_N					128		//so mau / khung (2^n)
#define SCOPE_PRE				32		//so mau truoc trigger
#define SCOPE_TRIG				150		//count quanh currZero (< nguong ngan mach thap nhat 220)
#endif
typedef enum {
	SYS_INIT = 0, SYS_DIS = 1, SYS_DIS_ERR = 2, SYS_STOP = 3, SYS_OFF = 4, SYS_CHARGE = 5, SYS_CHARGE_ERR = 6, SYS_AUTO_DIS = 7, SYS_STARTUP = 8
} sysState_t;
typedef enum {
	DIS_WAIT = 0, DIS_RELAY_ON = 1, DIS_PP_ON = 2, DIS_CHECK_PP_ON = 3, DIS_PWM_ON = 4, DIS_CHECK_LINE = 5
} disState_t;
typedef enum {
	BUZZ_OFF = 0, BUZZ_DIS = 1, BUZZ_CHARGE = 2, BUZZ_ERR = 3, BUZZ_STOP = 4
} buzzer_t;
typedef enum {
	LED_OFF = 0, LED_DIS = 1, LED_AUTO_DIS = 2, LED_ERRSTATE = 3, LED_CHARGE = 4, LED_FULLCHARGE = 5, LED_CHARGE_ERR = 6, LED_IDLE = 7
} led_t;
typedef enum {
	FALSE = 0, TRUE = 1
} boolean;
typedef struct {
	uint16_t per20minutes;
	uint16_t sec;
	uint16_t tic;
} clock_t;
typedef struct {
	uint16_t day;
	uint16_t minute;
} timeOnline_t;
typedef struct {
	sysState_t state, stateOld;
	uint16_t cnt;
	clock_t clock;
	buzzer_t buzzState;
	led_t ledState;
	uint8_t autoDisState;
} sysCommon_t;
typedef struct {
	uint32_t disCnt;
	uint8_t checkOverCurCnt;
	uint16_t underBattVolCnt;
	uint32_t noLoadCnt;
	disState_t state;
	uint8_t errCnt;
	uint8_t errCode;
	boolean PWMflag;
	boolean PPflag;
	boolean checkPPflag;
	boolean relayFlag;
	uint8_t pushButton;
	boolean released;
} sysDis_t;
typedef struct {
	uint8_t errCode;
	uint8_t checkOverCurCnt;
	uint16_t resetChargCnt;
	uint16_t timeStartState1;
	uint16_t floatVoltageSet;
	uint8_t chargeState;
	uint8_t lineFlag;
	timeOnline_t timeOnline;
} sysCharge_t;

void buzzerUpdate(buzzer_t state,uint8_t errCode);
void ledUpdate(led_t state, uint8_t errCode);
void LED_D_UPDATE(unsigned char stateOfCharge, led_t ledState1);
void PPcontrol(boolean flag);
void RELAYcontrol(boolean flag);
uint8_t chargeVolADJ(uint16_t volSet);
void chargePIreset(void);
void tempUpdate(void);
int16_t battTempX10(void);
int16_t __near battTempCompX10(void);
uint16_t tempCompVol(uint16_t v25, uint8_t kx10);
uint16_t vAbsSet(void);
uint16_t vFloatSet(void);
void backToChargeSystem(void);
void timeOnlineContinuos(void);
/* End user code. Do not edit comment generated here */
#endif
