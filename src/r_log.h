/***********************************************************************************************************************
* File Name    : r_log.h
* Description  : Log loi vao data flash (4 KB). Xem Document/ke_hoach_log_flash.md
*                Block 0-2: vong su kien 64 B/ban (48 ban). Block 3: bo dem tich luy 64 B/ban (16 ban;
*                FW truoc 32 B/ban, logInit chuyen doi).
***********************************************************************************************************************/
#ifndef R_LOG_H
#define R_LOG_H

#include "r_cg_macrodriver.h"

//#define LOG_DISABLE				//ban build chi de test: khong ghi gi vao flash. BAN PHAT HANH PHAI TAT
#define LOG_DUMP_P40				//dump log ra P40/TOOL0 (115200 8N1, chi TX) luc cap nguon (logDumpBoot) + khi co lenh F1; tat = dump qua UART0
#ifdef LOG_DUMP_P40
void __far logDumpBoot(void);
#define LOG_CLR_BTN_S	6		//co luoi giu nut 5-6s: xoa log, coi tit 1 tieng (thay lenh xoa UART khi chi co TOOL0)
#endif

/* loai ban ghi (byte 0, ghi sau cung = commit) */
#define LOG_T_SHORT		0x51
#define LOG_T_SESSION	0x52
#define LOG_T_PP		0x53
#define LOG_T_BOOT		0x54
#define LOG_T_FAULT		0x55
#define LOG_T_CNT		0xC5

/* ket qua dot ngan mach */
#define LOG_SR_RECOVER	1		//retry phuc hoi
#define LOG_SR_LATCH	2		//chot loi 0x04 (SYS_DIS_ERR)
#define LOG_SR_STOP		3		//chot lan thu SHORT_LATCH_MAX -> SYS_STOP
#define LOG_SR_CHARGE	4		//che do nap -> SYS_CHARGE_ERR
#define LOG_SR_AUTODIS	5		//tu xa -> ve nap
#define LOG_SR_OTHER	6		//dot dang mo thi roi che do (vd co luoi)

/* ly do ket thuc tu xa (logAutoDisEnd) */
#define LOG_AD_TIME		1		//het AUTO_DIS_MAX_MIN
#define LOG_AD_VEND		2		//tai nho + ap thap lien tuc (ket thuc binh thuong)
#define LOG_AD_VMIN		3		//longRMS < AUTO_DIS_VMIN_LOAD
#define LOG_AD_OVERLOAD	4
#define LOG_AD_SHORT	5
#define LOG_AD_PP		6

/* kich thuoc vong chup du lieu (ISR) */
#define LOG_PRE_N		16		//phai la 2^n
#define LOG_POST_N		8
#define LOG_CYC_N		16		//phai la 2^n

/* ma Vbat 1 byte: (Vbat_data.RMS - 1800) / 5, don vi 10mV -> 50mV/buoc, 18.00..30.75V */
uint8_t __near logVbNow(void);
/* dong ra 1 byte: out_curr_data.RMS / 4 (0.04A/buoc), kep 255 */
uint8_t __near logRmsNow(void);

/* bien ISR (r_cg_adc_user.c) */
extern volatile int8_t logPre[LOG_PRE_N];
extern volatile uint8_t logPreIdx;
extern volatile int8_t logConf[3];
extern volatile uint8_t logConfN;
extern volatile int8_t logPost[LOG_POST_N];
extern volatile uint8_t logPostN;
extern volatile uint8_t logCap;
extern volatile uint8_t logCapLevel, logCapDelay;
extern volatile uint16_t logCapTRD, logCapHVpre, logCapHVpost;
extern volatile uint16_t logCutTotal, logRejectTotal;
extern volatile uint8_t logRms[LOG_CYC_N], logVb[LOG_CYC_N], logCycIdx;

/* lenh UART (r_cg_serial_user.c dat, main xu ly) */
#define LOG_CMD_DUMP	1
#define LOG_CMD_CLEAR	2
extern volatile uint8_t logCmd;

/* RESF doc trong R_CGC_Get_ResetSource (truoc khi khoi tao RAM) */
extern uint8_t logResf;
/* dau "da tat may" (RAM khong khoi tao): reset LVD sau SYS_OFF khong tinh la bat thuong */
#define LOG_OFF_MAGIC	0x0FF5u
extern uint16_t logOffMark;
/* giu nguon khi reset luc dang xa (RAM khong khoi tao, r_main.c dat / xoa / doc):
 * disMark = DIS_MARK_MAGIC khi dang chay bang binh; disRsCnt / disRsCntN = so lan da tu chay lai va ban dao */
#define DIS_MARK_MAGIC	0xD15Au
extern uint16_t disMark;
extern uint8_t disRsCnt, disRsCntN;
/* kiem RAM khong khoi tao luc khoi dong (chong reset parity RAM), goi dau R_MAIN_UserInit */
void __near logNoinitCheck(void);
/* bit them vao byte RESF cua ban ghi khoi dong (RESF khong dung bit 6): may da tu chay lai che do xa */
#define LOG_RESF_RESUME	0x40
extern uint8_t disResumeBoot;

void __near logInit(void);					//goi 1 lan truoc vong main
void __near logTask(void);					//goi moi vong main 1ms
void __near logAutoDisEnd(uint8_t reason);	//goi truoc backToChargeSystem() trong SYS_AUTO_DIS
uint8_t __near logBusy(void);				//1: flash dang chay lenh -> khong __halt()
uint8_t __near logCntPend(void);			//1: bo dem chua luu xong -> SYS_STOP chua tat nguon
#ifdef LOG_DUMP_P40
#define logDumping()	0						//dump chi luc cap nguon, khong chen khung test
#else
uint8_t __near logDumping(void);			//1: dang dump -> khong gui khung test
#endif
#if defined(UART_MONITOR) || defined(CURR_DIAG) || defined(LOG_SIM)
uint8_t __near logStatus(void);			//byte trang thai cho khung UART (chi ban test)
#endif

/* co bao khach (luu trong ban ghi bo dem, Document/phan_tich_binh_yeu.md muc 12) */
#define LOG_F_WEAK		0x01		//AQ yeu: trung vi 3 lan R* hop le >= RS_WEAK_X x so goc
#define LOG_F_INV		0x02		//inverter hong: PP chet / ngan mach chot ngay luc bat PWM
uint8_t logWarn(void);						//co hien tai (LOG_F_*)

#endif
