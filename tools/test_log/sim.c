/* Test r_log.c tren PC: flash gia lap 4 KB, PFDL gia lap, mo phong trang thai may.
 * Moi lan chay = 1 lan bat may. Flash doc/ghi tu file giua cac lan chay.
 * Dung: sim <flash.bin> <kich_ban> */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "r_cg_macrodriver.h"
#include "r_cg_adc.h"
#include "r_cg_userdefine.h"
#include "r_log.h"
#include "pfdl.h"

uint8_t simFlash[4096];
sysCommon_t sysCom;
sysDis_t sysDis;
sysCharge_t sysCharg;
uint8_t timeOfChargeState = ABS_TIME_20MIN;
analogData_t HV_data, Vbat_data, out_curr_data;
uint8_t overRMScnt[8];
battMin_t battMinCal;
volatile uint16_t g_uart0_tx_count;
const uint8_t overRMScntMAX[8] = { 2, 4, 6, 7, 8, 9, 11, 12 };
int16_t battTempX10(void) { return 315; }
uint8_t disResumeBoot;
/* bien ISR (ban that o r_cg_adc_user.c) */
volatile int8_t logPre[LOG_PRE_N];
volatile uint8_t logPreIdx;
volatile int8_t logConf[3];
volatile uint8_t logConfN;
volatile int8_t logPost[LOG_POST_N];
volatile uint8_t logPostN;
volatile uint8_t logCap;
volatile uint8_t logCapLevel, logCapDelay;
volatile uint16_t logCapTRD, logCapHVpre, logCapHVpost;
volatile uint16_t logCutTotal, logRejectTotal;
volatile uint8_t logRms[LOG_CYC_N], logVb[LOG_CYC_N], logCycIdx;

static const char *flashFile;
static long loops = 0, cutAt = -1;
static int violations = 0, writes = 0, erases = 0;

static void save(void) {
	FILE *f = fopen(flashFile, "wb");
	fwrite(simFlash, 1, 4096, f);
	fclose(f);
}
static void fail(const char *m) {
	printf("VIOLATION: %s (loop %ld)\n", m, loops);
	violations++;
}

/* ---------------- PFDL gia lap: ghi chi vao byte trong, xoa 20 ms */
static pfdl_request_t cur;
static int busyLeft = 0, opActive = 0;
pfdl_status_t PFDL_Open(pfdl_descriptor_t *d) {
	if (d->fx_MHz_u08 != 16)
		fail("fx_MHz != 16");
	return PFDL_OK;
}
void PFDL_Close(void) {}
pfdl_status_t PFDL_Execute(pfdl_request_t *r) {
	if (opActive)
		fail("Execute khi lenh truoc chua xong");
	cur = *r;
	if (cur.command_enu == PFDL_CMD_WRITE_BYTES) {
		if ((cur.index_u16 + cur.bytecount_u16) > 4096 || cur.bytecount_u16 == 0)
			fail("ghi ngoai vung");
		busyLeft = 1;
	} else if (cur.command_enu == PFDL_CMD_ERASE_BLOCK) {
		if (cur.index_u16 > 3)
			fail("xoa block > 3");
		busyLeft = 20;
	} else
		fail("lenh la");
	opActive = 1;
	return PFDL_BUSY;
}
pfdl_status_t PFDL_Handler(void) {
	int i;
	if (!opActive) {
		fail("Handler khi khong co lenh");
		return PFDL_IDLE;
	}
	if (--busyLeft > 0)
		return PFDL_BUSY;
	opActive = 0;
	if (cur.command_enu == PFDL_CMD_WRITE_BYTES) {
		writes++;
		for (i = 0; i < cur.bytecount_u16; i++) {
			if (simFlash[cur.index_u16 + i] != 0xFF) {
				char m[80];
				sprintf(m, "ghi de byte chua xoa @%d", cur.index_u16 + i);
				fail(m);
			}
			simFlash[cur.index_u16 + i] = cur.data_pu08[i];
		}
	} else {
		erases++;
		memset(&simFlash[cur.index_u16 * 1024], 0xFF, 1024);
	}
	return PFDL_OK;
}

/* ---------------- UART gia lap */
static uint8_t dumpBuf[8 + 4096];
static int dumpLen = 0, sentBytes = 0;
static uint8_t dumpSnap[4096];
MD_STATUS R_UART0_Send(uint8_t * const tx_buf, uint16_t tx_num) {
	if (opActive)
		fail("UART doc flash khi dang chay lenh");
	if (dumpLen + tx_num <= (int) sizeof(dumpBuf))
		memcpy(&dumpBuf[dumpLen], tx_buf, tx_num);
	if (tx_num == 4096)
		memcpy(dumpSnap, simFlash, 4096);	/* flash luc bat dau gui */
	dumpLen += tx_num;
	g_uart0_tx_count = tx_num;		/* gui dan ~11 byte/ms (115200) trong tick() */
	return MD_OK;
}

/* ---------------- mo phong may */
static uint8_t prevSt = 0xFF;
static void tick(void) {
	sentBytes += (g_uart0_tx_count > 11) ? 11 : g_uart0_tx_count;
	g_uart0_tx_count = (g_uart0_tx_count > 11) ? (uint16_t) (g_uart0_tx_count - 11) : 0;
	if (sysCom.state != prevSt) {
		prevSt = (uint8_t) sysCom.state;
		sysCom.cnt = 0;
	} else if (sysCom.cnt < 65000)
		sysCom.cnt++;
	logTask();
	loops++;
	if (loops == cutAt) {
		printf("MAT NGUON tai loop %ld (lenh flash dang do: %d)\n", loops, opActive);
		save();
		printf("violations=%d writes=%d erases=%d\n", violations, writes, erases);
		exit(violations ? 1 : 0);
	}
}
static void run(int ms) {
	while (ms--)
		tick();
}
static void setState(sysState_t s) {
	sysCom.state = s;
}
static void boot(uint8_t resf) {
	logResf = resf;
	logInit();
	Vbat_data.RMS = 2650;
	Vbat_data.longRMS = 2650;
	HV_data.RMS = 0;
	setState(SYS_STARTUP);
	run(500);
	setState(SYS_INIT);
	run(5);
}
static void charge(int ms) {
	setState(SYS_CHARGE);
	sysCharg.lineFlag = 1;
	sysCharg.errCode = 0;
	sysDis.relayFlag = TRUE;
	sysDis.PPflag = FALSE;
	sysDis.PWMflag = FALSE;
	sysDis.errCode = 0;
	sysDis.errCnt = 0;
	HV_data.RMS = 0;
	run(ms);
}
/* mot ms cua che do xa: dong thoi gian rele/PP/PWM theo sysCom.cnt nhu r_main */
static void disMs(uint16_t load) {
	uint16_t t = sysCom.cnt;
	if (sysCom.state == SYS_DIS) {
		if (t >= 800) {
			sysDis.relayFlag = FALSE;
			sysDis.state = DIS_RELAY_ON;
		}
		if (t > 2200) {
			sysDis.PPflag = TRUE;
			sysDis.state = DIS_PP_ON;
		}
		if (t > 2800) {
			sysDis.PWMflag = TRUE;
			sysDis.state = DIS_PWM_ON;
		}
	}
	if (sysDis.PPflag) {
		HV_data.RMS = (HV_data.RMS + 16 > 320) ? 320 : HV_data.RMS + 16;
		Vbat_data.RMS = (HV_data.RMS < 300) ? 2450 : 2560;
	} else
		HV_data.RMS = 0;
	out_curr_data.RMS = sysDis.PWMflag ? load : 0;
	tick();
}
static void dis(int ms, uint16_t load) {
	while (ms--)
		disMs(load);
}
static void disStart(void) {
	setState(SYS_DIS);
	sysCharg.lineFlag = 0;
	sysDis.state = DIS_WAIT;
	sysDis.relayFlag = TRUE;
	sysDis.PPflag = FALSE;
	sysDis.PWMflag = FALSE;
	sysDis.errCode = 0;
	tick();
}
/* ISR chup mot xung ngan mach */
static void cut(uint8_t level, int peak, int tail) {
	int i;
	for (i = 0; i < LOG_PRE_N; i++)
		logPre[(logPreIdx + i) & (LOG_PRE_N - 1)] = (int8_t) ((peak * (i + 1) / LOG_PRE_N) / 4);
	logConfN = 3;
	for (i = 0; i < 3; i++)
		logConf[i] = (int8_t) (peak / 4);
	for (i = 0; i < LOG_POST_N; i++)
		logPost[i] = (int8_t) ((peak - (peak - tail) * (i + 1) / LOG_POST_N) / 4);
	logCapLevel = level;
	logCapDelay = (uint8_t) (peak > 400 ? 3 : 0);
	logCapTRD = 1000;
	logCapHVpre = 560;
	logCapHVpost = (tail > 100) ? 300 : 555;
	logCutTotal++;
	logCap = 2;
	if (peak > 300)
		logRejectTotal++;
}

/* ---------------- kich ban */
static void s_normal(void) {
	boot(0);
	charge(3500);
	disStart();
	dis(2840, 30);					/* PWM bat tu 2800 */
	cut(0, 248, 0);					/* ngan mach gia 40ms sau PWM */
	dis(3000, 30);
	charge(4000);
}
static void burstLatch(uint8_t errCnt, uint8_t toStop) {
	int k;
	for (k = 0; k < 3; k++) {
		cut(0, 508, 400);
		dis(5, 300);
	}
	setState(SYS_DIS_ERR);
	sysDis.errCode = 4;
	sysDis.errCnt = errCnt;
	sysDis.PPflag = FALSE;
	sysDis.PWMflag = FALSE;
	run(toStop ? 7002 : 7002);
}
static void s_latch(void) {
	boot(0);
	charge(3500);
	disStart();
	dis(3000, 50);
	burstLatch(1, 0);
	disStart();
	dis(3000, 50);
	burstLatch(2, 0);
	disStart();
	dis(3000, 50);
	burstLatch(4, 1);
	setState(SYS_STOP);
	run(301);
	setState(SYS_OFF);
	run(100);
}
static void s_deadpp(void) {
	boot(0);
	charge(3500);
	disStart();
	cutAt = loops + 2205;			/* 4 ms sau khi bat PP (2201) */
	dis(5000, 0);
}
static int countBoot(void) {		/* so ban ghi khoi dong bat thuong trong flash */
	int i, n = 0;
	for (i = 0; i < 48; i++)
		if (simFlash[i * 64] == LOG_T_BOOT)
			n++;
	return n;
}
static void s_boot_lvd(void) {			/* LVD khong co dau tat may (sut nguon that): phai ghi */
	int n0 = countBoot();
	logOffMark = 0;
	boot(0x01);
	charge(4000);
	run(500);
	if (countBoot() != n0 + 1)
		fail("LVD that khong ghi ban khoi dong");
}
/* tat bang nut -> 5V tut -> LVD: khong ghi; dau giu qua STARTUP/INIT, xoa khi chay, dat lai o SYS_OFF */
static void s_off_lvd(void) {
	int n0 = countBoot();
	logOffMark = LOG_OFF_MAGIC;
	boot(0x01);
	if (logOffMark != LOG_OFF_MAGIC)
		fail("dau tat may bi xoa o STARTUP/INIT");
	charge(4000);
	if (logOffMark != 0)
		fail("dau tat may khong xoa khi nap");
	disStart();
	dis(3000, 50);
	setState(SYS_STOP);
	run(301);
	setState(SYS_OFF);
	run(100);
	if (logOffMark != LOG_OFF_MAGIC)
		fail("SYS_OFF khong dat dau tat may");
	if (countBoot() != n0)
		fail("LVD sau tat may van ghi ban khoi dong");
}
static void s_off_wdt(void) {			/* co dau nhung RESF co WDT: van ghi */
	int n0 = countBoot();
	logOffMark = LOG_OFF_MAGIC;
	boot(0x11);
	charge(4000);
	run(500);
	if (countBoot() != n0 + 1)
		fail("WDT sau tat may khong ghi");
}
static void s_faults(void) {
	boot(0);
	charge(3500);
	/* PP chet khi dang chay */
	disStart();
	dis(3500, 100);
	HV_data.RMS = 30;
	setState(SYS_DIS_ERR);
	sysDis.errCode = 5;
	sysDis.errCnt = 1;
	run(1100);
	charge(3500);
	/* tu xa: PP loi */
	setState(SYS_AUTO_DIS);
	sysCom.autoDisState = 1;
	sysDis.PPflag = TRUE;
	run(160);
	logAutoDisEnd(LOG_AD_PP);
	setState(SYS_CHARGE);
	run(3500);
	/* qua tai */
	disStart();
	dis(3500, 400);
	overRMScnt[2] = 6;
	sysDis.errCode = 1;
	setState(SYS_DIS_ERR);
	run(2000);
	memset(overRMScnt, 0, 8);
	/* ac quy yeu, nguong khong tai */
	disStart();
	dis(3500, 5);
	battMinCal.battMinCalState = 1;
	sysDis.disCnt = 6000 * 4;
	sysDis.errCode = 3;
	setState(SYS_DIS_ERR);
	run(2000);
	charge(3500);
}
static void s_wrap(void) {
	int k;
	boot(0);
	charge(3500);
	for (k = 0; k < 70; k++) {
		disStart();
		dis(3000, 100);
		sysDis.errCode = 6;
		setState(SYS_DIS_ERR);
		run(50);
		if (k % 3 == 0)
			charge(3500);			/* co luc ranh de xoa san */
		else
			charge(100);			/* khong kip xoa san: phai xoa luc can */
	}
	charge(4000);
}
static void s_cutmid(void) {
	boot(0);
	charge(3500);
	disStart();
	dis(3000, 100);
	sysDis.errCode = 6;
	setState(SYS_DIS_ERR);
	cutAt = loops + 2;				/* mat nguon khi ban ghi loi dang ghi do */
	run(100);
}
static void s_testmode(void) {
	boot(0);
	timeOfChargeState = 0;			/* lenh EE */
	charge(3500);
	disStart();
	dis(3000, 100);
	cut(0, 508, 0);
	dis(1500, 100);
	charge(3500);
}
static void s_dump(void) {
	static uint8_t ref[4096];
	boot(0);
	charge(3500);
	memcpy(ref, simFlash, 4096);
	logCmd = LOG_CMD_DUMP;
	run(600);
	if (dumpLen != 8 + 4096 || memcmp(dumpBuf, "ULOG", 4) || memcmp(&dumpBuf[8], ref, 4096))
		fail("dump sai");
	else
		printf("dump OK: 8 + 4096 byte, FW %d\n", dumpBuf[4] | dumpBuf[5] << 8);
	if (logDumping())
		fail("dump chua ket thuc");
}
/* doc duoc moi luc PWM khong chay; PWM chay thi tu choi; PWM bat giua chung thi dung dump */
static int dumpOnce(void (*step)(int), int ms) {
	dumpLen = 0;
	sentBytes = 0;
	logCmd = LOG_CMD_DUMP;
	step(ms);
	return (dumpLen == 8 + 4096) && (sentBytes == 8 + 4096) && !memcmp(dumpBuf, "ULOG", 4)
			&& !memcmp(&dumpBuf[8], dumpSnap, 4096) && !logDumping();
}
static void disStep(int ms) { dis(ms, 50); }
static void s_dumppwm(void) {
	boot(0);
	charge(3500);
	disStart();
	dis(1000, 50);						/* dang xa, chua bat PWM */
	if (!dumpOnce(disStep, 500)) fail("dump luc xa chua bat PWM phai duoc");
	else printf("dump luc xa chua bat PWM: OK\n");
	dis(1500, 50);						/* PWM dang chay */
	if (!sysDis.PWMflag) fail("kich ban: PWM chua bat");
	if (dumpOnce(disStep, 600) || dumpLen) fail("PWM dang chay ma van dump");
	else printf("PWM dang chay: tu choi dump OK\n");
	if (logCmd) fail("lenh dump bi treo khi PWM chay");
	sysDis.errCode = 5;
	setState(SYS_DIS_ERR);
	sysDis.PWMflag = FALSE;
	sysDis.PPflag = FALSE;
	run(5);
	if (!dumpOnce(run, 600)) fail("dump luc xa loi phai duoc");
	else printf("dump luc xa loi: OK\n");
	charge(3500);
	disStart();
	dis(2500, 50);
	dumpLen = 0;
	sentBytes = 0;
	logCmd = LOG_CMD_DUMP;
	dis(600, 50);						/* PWM bat o 2800 khi dump chua xong */
	if (dumpLen == 8 + 4096 && !g_uart0_tx_count && !logDumping() && sysDis.PWMflag) {
		/* da gui het truoc khi PWM bat thi khong sao; con khong thi phai dung */
	}
	if (logDumping() || g_uart0_tx_count || sentBytes >= 8 + 4096) fail("PWM bat giua chung ma dump chua dung");
	else printf("PWM bat giua luc dump: dung dump OK (gui duoc %d / 4104 byte)\n", sentBytes);
	charge(3500);
	logCmd = LOG_CMD_CLEAR;				/* xoa luc dang nap */
	run(300);
	disStart();
	dis(1000, 50);
	logCmd = LOG_CMD_CLEAR;				/* xoa luc xa chua bat PWM */
	dis(300, 50);
	charge(3500);
}
static void s_clear(void) {
	boot(0);
	charge(3500);
	logCmd = LOG_CMD_CLEAR;
	run(300);
	charge(100);
}
static void s_reboot(void) {
	boot(0);
	charge(4000);
}

static uint16_t crcPC(const uint8_t *p, int n);
/* ---------------- bao AQ yeu (R*) / inverter hong */
/* ban bo dem 64 B moi nhat trong flash (NULL: khong co) */
static const uint8_t *cntRec(void) {
	const uint8_t *best = NULL, *p;
	int i;
	uint16_t sq, bsq = 0;
	for (i = 0; i < 16; i++) {
		p = &simFlash[3072 + i * 64];
		if (p[0] != LOG_T_CNT)
			continue;
		sq = (uint16_t) (p[1] | p[2] << 8);
		if (!best || (int16_t) (sq - bsq) > 0) {
			best = p;
			bsq = sq;
		}
	}
	return best;
}
static void showR(const char *tag) {
	const uint8_t *c = cntRec();
	printf("%s: co trong ban bo dem 0x%02X, logWarn 0x%02X\n", tag, c ? c[30] : 0xFF, logWarn());
}
static void expect(int ok, const char *m) {
	if (!ok)
		fail(m);
}
/* 1 cua so RMS 20 ms: Vbat, dong ra giu nguyen, roi doi logCycIdx nhu ISR */
static void win(uint16_t vb, uint16_t cur) {
	int k;
	for (k = 0; k < 20; k++) {
		Vbat_data.RMS = vb;
		out_curr_data.RMS = cur;
		tick();
	}
	logCycIdx = (uint8_t) ((logCycIdx + 1) & (LOG_CYC_N - 1));
}
/* vao xa tu float, cho PWM bat, nghi tai nho idleS giay */
static void rsSession(int idleS) {
	sysCharg.chargeState = 2;
	disStart();
	dis(3000, 0);
	while (idleS--) {
		int k;
		for (k = 0; k < 50; k++)
			win(2610, 10);
	}
}
/* nghi restW cua so (Vbat vpre), motor chay runW cua so (Vbat vtai, dong iac 0.01A) */
static void motor(int restW, uint16_t vpre, uint16_t vtai, uint16_t iac, int runW) {
	while (restW--)
		win(vpre, 10);
	while (runW--)
		win(vtai, iac);
	win(vpre, 10);
}
static void endSession(void) {
	charge(4000);
	run(500);
}
/* phien xa tu float (hoac khong), PWM bat, tai nho idleS giay */
static void batSession(int fromFloat, int idleS) {
	rsSession(idleS);			/* rsSession dat chargeState = 2 truoc khi vao xa */
	if (!fromFloat) {			/* lam lai: vao xa khi chargeState = 0 */
		charge(3500);
		sysCharg.chargeState = 0;
		disStart();
		dis(3000, 0);
	}
}
/* bi cat 0x03 voi dong luc cat cur (0.01A), roi ve nap */
static void cut03(uint16_t cur) {
	out_curr_data.RMS = cur;
	Vbat_data.RMS = 1910;
	sysDis.errCode = 3;
	setState(SYS_DIS_ERR);
	sysDis.PWMflag = FALSE;
	run(200);
	endSession();
}
/* n lan motor 3.6A x 20s, nghi 60s: moi lan ~72 A.s AC */
static void motors(int n) {
	while (n--)
		motor(3000, 2550, 2300, 360, 1000);
}
/* AQ yeu: tu float, moi xa ~5 lan motor (~360 A.s < 568) da bi cat 0x03 -> co */
static void s_bweak(void) {
	boot(0);
	charge(3500);
	batSession(1, 10);
	motors(5);
	cut03(320);
	showR("cat 0x03 sau ~360 A.s");
	expect(logWarn() == LOG_F_WEAK, "cat 0x03 som khong bao AQ yeu");
}
/* block bo dem day (ban cu 32 B) + binh yeu cat 0x03: ban bo dem (co co) phai ghi duoc trong luc dung loi, chua co luoi */
static void s_cntdis(void) {
	int k;
	uint8_t *p;
	const uint8_t *c;
	memset(&simFlash[3072], 0xFF, 1024);
	for (k = 0; k < 32; k++) {			/* block day: 32 ban cu */
		p = &simFlash[3072 + k * 32];
		memset(p, 0, 32);
		p[0] = LOG_T_CNT;
		p[1] = (uint8_t) k;
		{ uint16_t r = crcPC(p, 30); p[30] = (uint8_t) r; p[31] = (uint8_t) (r >> 8); }
	}
	boot(0);
	charge(1000);						/* nap < 3s: cach cu chua xoa block */
	batSession(1, 10);
	motors(3);
	out_curr_data.RMS = 320;
	sysDis.errCode = 3;
	setState(SYS_DIS_ERR);
	sysDis.PWMflag = FALSE;
	run(2000);							/* may dung loi, chua co luoi */
	c = cntRec();
	showR("dung loi 0x03, block bo dem day");
	expect(c && (c[30] == LOG_F_WEAK), "block bo dem day: co khong luu duoc luc dung loi");
}
/* gioi han tan suat luu bo dem: qua tai luoi lap moi 2s -> chi 1 lan / 10 phut; tat bang nut -> luu ngay roi moi tat */
static uint16_t cntSeq(void) {
	const uint8_t *c = cntRec();
	return c ? (uint16_t) (c[1] | c[2] << 8) : 0;
}
static void ovGrid(int n) {
	while (n--) {
		sysCharg.errCode = 1;
		setState(SYS_CHARGE_ERR);
		run(1000);
		charge(1000);
	}
}
static void s_cntrate(void) {
	uint16_t s0;
	boot(0);
	charge(3500);
	ovGrid(1);
	s0 = cntSeq();
	ovGrid(20);						/* 40 s */
	printf("qua tai luoi x21 trong 42 s: %d ban bo dem\n", (int) (cntSeq() - s0) + 1);
	expect(cntSeq() == s0, "loi lap van luu bo dem moi lan");
	charge(600000);					/* du 10 phut tu lan luu truoc */
	expect((cntSeq() == (uint16_t) (s0 + 1)) && (cntRec()[24] == 21), "qua 10 phut khong luu / so lan sai");
	ovGrid(3);
	expect(cntSeq() == (uint16_t) (s0 + 1), "luu som");
	sysDis.errCode = 5;					/* loi PP, Vbat 26,5V -> co inverter: luu ngay du chua du 10 phut */
	setState(SYS_DIS_ERR);
	run(50);
	expect((cntSeq() == (uint16_t) (s0 + 2)) && (cntRec()[30] == LOG_F_INV) && (cntRec()[24] == 24),
			"co doi khong luu ngay");
	charge(1000);
	ovGrid(2);
	expect(cntSeq() == (uint16_t) (s0 + 2), "luu som sau co");
	setState(SYS_STOP);
	run(301);
	expect((cntSeq() == (uint16_t) (s0 + 3)) && (cntRec()[24] == 26), "SYS_STOP khong luu ngay");
	expect(!logCntPend(), "SYS_STOP: bo dem chua ghi xong sau 301 ms");
	printf("tat may: ban bo dem seq %u, qua tai luoi %d\n", cntSeq(), cntRec()[24]);
	setState(SYS_OFF);
	run(100);
}
/* bweak roi mat nguon truoc khi luu ban bo dem (block bo dem day / chua xoa): co phai lay lai tu ban phien xa */
static void s_brestore(void) {
	memset(&simFlash[3072], 0xFF, 1024);	/* mat ban bo dem co co */
	boot(0);
	showR("khoi dong, ban bo dem mat");
	expect(logWarn() == LOG_F_WEAK, "co AQ yeu khong lay lai tu ban phien xa");
	charge(3500);
}
/* binh tot: xa ~10 lan (> 568 A.s) roi moi bi cat -> khong; khoi dong lai van giu co cu (bweak) */
static void s_bdeep(void) {
	boot(0);
	charge(3500);
	expect(logWarn() == LOG_F_WEAK, "co AQ yeu mat sau khoi dong lai");
	batSession(1, 10);
	motors(10);
	showR("da xa > 568 A.s, co motor");
	expect(logWarn() == 0, "dat (>= 1.5 Ah, co motor) khong xoa co");
	cut03(320);
	expect(logWarn() == 0, "cat 0x03 sau khi xa du van bao");
}
/* tai nho 0.8A (thu tren bo 2026-12-10): lan chay >= 0.5A van tinh, du 568 A.s khong cat -> xoa co (sau bweak) */
static void s_bsmall(void) {
	int n;
	boot(0);
	charge(3500);
	expect(logWarn() == LOG_F_WEAK, "chua co co AQ yeu truoc khi thu");
	batSession(1, 10);
	for (n = 0; n < 15; n++)
		motor(1500, 2550, 2450, 80, 2500);	/* 0.8A x 50s = 40 A.s / lan */
	showR("tai 0.8A, xa > 568 A.s");
	expect(logWarn() == 0, "tai 0.8A du 568 A.s khong xoa co");
	endSession();
}
/* cac truong hop khong ket luan: binh chua day, dong luc cat lon (cua ket), che do test */
static void s_bexcl(void) {
	boot(0);
	charge(3500);
	batSession(0, 10);
	motors(2);
	cut03(320);
	expect(logWarn() == 0, "phien khong tu float ma cat som van bao");
	batSession(1, 10);
	motors(2);
	cut03(480);
	expect(logWarn() == 0, "dong luc cat > 120% (cua ket) van bao");
	timeOfChargeState = 0;			/* lenh EE / P1.0 */
	batSession(1, 10);
	motors(2);
	cut03(320);
	expect(logWarn() == 0, "che do test van bao AQ yeu");
	timeOfChargeState = ABS_TIME_20MIN;
	showR("khong ket luan");
}
/* tu xa: ap tut (VMIN) khi moi xa it -> co; xa nhieu ma khong co motor -> khong xoa co */
static void s_bauto(void) {
	int k;
	boot(0);
	charge(3500);
	sysCharg.chargeState = 2;
	setState(SYS_AUTO_DIS);
	sysCom.autoDisState = 3;
	sysDis.relayFlag = FALSE;
	sysDis.PPflag = TRUE;
	sysDis.PWMflag = TRUE;
	HV_data.RMS = 320;
	for (k = 0; k < 600; k++)
		win(2350, 15);
	logAutoDisEnd(LOG_AD_VMIN);
	setState(SYS_CHARGE);
	sysDis.relayFlag = TRUE;
	sysDis.PWMflag = FALSE;
	sysDis.PPflag = FALSE;
	run(4000);
	showR("tu xa VMIN som");
	expect(logWarn() == LOG_F_WEAK, "tu xa ap tut som khong bao AQ yeu");
	batSession(1, 10);
	for (k = 0; k < 64000; k++)		/* 0.45A x 1280s = 576 A.s, khong co lan tai chay (< 0.5A) */
		win(2550, 45);
	endSession();
	expect(logWarn() == LOG_F_WEAK, "xa du A.s ma khong co lan tai chay (>= 0.5A) van xoa co");
}
/* inverter: PP chet (Vbat du) -> co; PWM chay 60s -> xoa; PP chet khi Vbat < 20V -> khong;
 * ngan mach chot ngay luc bat PWM -> co; ngan mach chot khi relay con hut luoi (PWM tat) -> khong */
static void s_inv(void) {
	boot(0);
	charge(3500);
	disStart();
	dis(2400, 0);						/* PP bat, chua PWM */
	Vbat_data.RMS = 1900;
	HV_data.RMS = 30;
	setState(SYS_DIS_ERR);
	sysDis.errCode = 5;
	sysDis.PPflag = FALSE;
	run(1100);
	charge(3500);
	expect(logWarn() == 0, "PP loi khi Vbat < 20V van bao inverter");
	disStart();
	dis(2400, 0);
	Vbat_data.RMS = 2500;
	HV_data.RMS = 30;
	setState(SYS_DIS_ERR);
	sysDis.errCode = 5;
	sysDis.PPflag = FALSE;
	run(1100);
	charge(3500);
	expect(logWarn() == LOG_F_INV, "PP chet khong bao inverter");
	disStart();
	dis(2800 + 60500, 30);				/* PWM chay 60s */
	charge(3500);
	expect(logWarn() == 0, "PWM chay 60s khong xoa co inverter");
	/* ngan mach chot khi relay con hut luoi */
	disStart();
	dis(300, 0);
	{ int k; for (k = 0; k < 3; k++) { cut(0, 508, 400); dis(5, 0); } }
	setState(SYS_DIS_ERR);
	sysDis.errCode = 4;
	sysDis.errCnt = 1;
	run(7002);
	charge(3500);
	expect(logWarn() == 0, "ngan mach luc relay con hut luoi bi tinh inverter");
	/* ngan mach chot 50ms sau khi bat PWM */
	disStart();
	dis(2850, 0);
	burstLatch(1, 0);
	charge(3500);
	expect(logWarn() == LOG_F_INV, "ngan mach chot luc bat PWM khong bao inverter");
	disStart();
	dis(2800 + 60500, 30);
	charge(3500);
	/* relay nha, PP bat, PWM chua bat (2.4s) ma ngan mach chot: cau H chet */
	disStart();
	dis(2400, 0);
	burstLatch(1, 0);
	charge(3500);
	expect(logWarn() == LOG_F_INV, "ngan mach luc PWM chua bat (relay nha) khong bao inverter");
	disStart();
	dis(2800 + 60500, 30);
	charge(3500);
	showR("inverter (xa)");
}
/* tu xa chot ngan mach luc bat PWM: ve luoi 10s khong loi -> co; luoi cung cat -> khong */
static void autoShort(void) {
	int k;
	sysCharg.chargeState = 2;
	setState(SYS_AUTO_DIS);
	sysCom.autoDisState = 3;
	sysDis.relayFlag = FALSE;
	sysDis.PPflag = TRUE;
	sysDis.PWMflag = TRUE;
	HV_data.RMS = 320;
	run(100);						/* PWM chay 100ms */
	for (k = 0; k < 3; k++) {
		cut(0, 508, 400);
		run(6);
	}
	logAutoDisEnd(LOG_AD_SHORT);
	setState(SYS_CHARGE);
	sysDis.PWMflag = FALSE;
	sysDis.PPflag = FALSE;
	run(2500);						/* relay chua hut */
	sysDis.relayFlag = TRUE;
}
static void s_invauto(void) {
	boot(0);
	charge(3500);
	autoShort();
	run(3000);
	cut(0, 508, 400);				/* luoi cung ngan mach -> loi o tai */
	setState(SYS_CHARGE_ERR);
	sysCharg.errCode = 4;
	run(6000);
	charge(12000);
	expect(logWarn() == 0, "tu xa ngan mach + luoi cung ngan mach van bao inverter");
	autoShort();
	run(9000);
	expect(logWarn() == 0, "chua du 10s da bao inverter");
	run(1500);
	showR("tu xa ngan mach, luoi khong loi");
	expect(logWarn() == LOG_F_INV, "tu xa ngan mach, ve luoi 10s khong loi khong bao inverter");
}
/* flash cua FW truoc: ban bo dem 32 B. Khoi dong phai lay lai bo dem, roi xoa block va ghi ban 64 B */
static uint16_t crcPC(const uint8_t *p, int n) {
	uint16_t c = 0xFFFF;
	int i;
	while (n--) {
		c ^= (uint16_t) (*p++) << 8;
		for (i = 0; i < 8; i++)
			c = (c & 0x8000) ? (uint16_t) ((c << 1) ^ 0x1021) : (uint16_t) (c << 1);
	}
	return c;
}
static void s_migrate(void) {
	int k;
	uint8_t *p;
	const uint8_t *c;
	memset(&simFlash[3072], 0xFF, 1024);
	for (k = 0; k < 5; k++) {			/* 5 ban cu, seq 100..104, gio chay = 1000 + k phut */
		p = &simFlash[3072 + k * 32];
		memset(p, 0, 32);
		p[0] = LOG_T_CNT;
		p[1] = (uint8_t) (100 + k);
		p[3] = (uint8_t) ((1000 + k) & 0xFF);
		p[4] = (uint8_t) ((1000 + k) >> 8);
		p[21] = 7;						/* qua tai 7 lan */
		p[29] = 0x77;
		{ uint16_t r = crcPC(p, 30); p[30] = (uint8_t) r; p[31] = (uint8_t) (r >> 8); }
	}
	boot(0);
	charge(3500);
	disStart();							/* dong phien xa -> yeu cau luu bo dem */
	dis(3000, 0);
	charge(8000);						/* block cu day: xoa luc nap on dinh roi ghi ban 64 B */
	c = cntRec();
	if (!c) {
		fail("chua ghi ban bo dem 64B sau khi chuyen doi");
		return;
	}
	printf("chuyen doi: seq %d, gio chay %d, qua tai %d, peak 0x%02X, co %d\n",
			c[1] | c[2] << 8, c[3] | c[4] << 8, c[21], c[29], c[30]);
	expect((c[3] | c[4] << 8) >= 1004 && c[21] == 7 && c[29] == 0x77 && c[30] == 0,
			"chuyen doi bo dem 32B -> 64B sai");
	expect((uint16_t) (c[1] | c[2] << 8) > 104, "seq bo dem khong tiep tuc");
}

/* phat lai log relay_watch.py (1 dong = 1 cua so 20ms) qua r_log.c that: in moi lan R* hop le */
static char simClock[32];
static void s_csv(const char *fn) {
	FILE *f = fopen(fn, "r");
	char line[256], t[40];
	int seq, rms, st, sub, bits, idle, cnt, w, ww, hd, d, er, bt, prevSeq = -1, prevSt = -1;
	long rows = 0;
	uint8_t prevW = 0;
	if (!f) {
		fail("khong mo duoc csv");
		return;
	}
	boot(0);
	if (getenv("FORCE_FLOAT"))
		sysCharg.chargeState = 2;	/* log bat dau giua phien xa: gia su phien bat dau tu float */
	fgets(line, sizeof(line), f);
	while (fgets(line, sizeof(line), f)) {
		if (sscanf(line, "%39[^,],%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d", t, &seq, &rms, &st, &sub, &bits, &idle,
				&cnt, &w, &ww, &hd, &d, &bt, &er, &bt) < 14)
			continue;
		sscanf(line, "%*[^,],%*d,%*d,%*d,%*d,%*d,%*d,%*d,%*d,%*d,%d,%d", &w, &hd);	/* vbat, hv */
		memcpy(simClock, t + 11, 8);
		simClock[8] = 0;
		sysCom.state = (sysState_t) st;
		if ((st == SYS_CHARGE) || (st == SYS_CHARGE_ERR))
			sysCharg.chargeState = (uint8_t) sub;
		else if (st == SYS_AUTO_DIS)
			sysCom.autoDisState = (uint8_t) sub;
		else
			sysDis.state = (disState_t) sub;
		sysDis.relayFlag = (bits & 1) ? TRUE : FALSE;
		sysDis.PPflag = (bits & 2) ? TRUE : FALSE;
		sysDis.PWMflag = (bits & 4) ? TRUE : FALSE;
		sysCharg.lineFlag = (bits & 16) ? 1 : 0;
		sysDis.errCode = (st == SYS_DIS_ERR) ? (uint8_t) er : 0;
		if ((st != prevSt) && (prevSt >= 0)) {
			printf("%s  state %d -> %d (sub %d, chargeState %d)\n", simClock, prevSt, st, sub, sysCharg.chargeState);
			if (getenv("FORCE_FLOAT") && (prevSt == SYS_CHARGE))
				sysCharg.chargeState = 2;	/* gia su may da float lau truoc khi mat luoi */
		}
		prevSt = st;
		/* cua so mat (seq nhay): lap lai cua so nay */
		d = (prevSeq < 0) ? 1 : (uint16_t) (seq - prevSeq);
		if ((d < 1) || (d > 50))
			d = 1;
		prevSeq = seq;
		while (d--)
			win((uint16_t) w, (uint16_t) rms);
		HV_data.RMS = (uint16_t) hd;
		if (logWarn() != prevW) {
			printf("%s  co 0x%02X -> 0x%02X\n", simClock, prevW, logWarn());
			prevW = logWarn();
		}
		rows++;
	}
	fclose(f);
	printf("%ld dong, co cuoi 0x%02X\n", rows, logWarn());
	showR("cuoi log");
}

int main(int argc, char **argv) {
	FILE *f;
	const char *sc;
	memset(simFlash, 0xFF, sizeof(simFlash));
	flashFile = argv[1];
	sc = argv[2];
	f = fopen(flashFile, "rb");
	if (f) {
		fread(simFlash, 1, 4096, f);
		fclose(f);
	}
	if (!strcmp(sc, "normal")) s_normal();
	else if (!strcmp(sc, "latch")) s_latch();
	else if (!strcmp(sc, "deadpp")) s_deadpp();
	else if (!strcmp(sc, "bootlvd")) s_boot_lvd();
	else if (!strcmp(sc, "offlvd")) s_off_lvd();
	else if (!strcmp(sc, "offwdt")) s_off_wdt();
	else if (!strcmp(sc, "faults")) s_faults();
	else if (!strcmp(sc, "wrap")) s_wrap();
	else if (!strcmp(sc, "cutmid")) s_cutmid();
	else if (!strcmp(sc, "testmode")) s_testmode();
	else if (!strcmp(sc, "dump")) s_dump();
	else if (!strcmp(sc, "clear")) s_clear();
	else if (!strcmp(sc, "dumppwm")) s_dumppwm();
	else if (!strcmp(sc, "reboot")) s_reboot();
	else if (!strcmp(sc, "bweak")) s_bweak();
	else if (!strcmp(sc, "bdeep")) s_bdeep();
	else if (!strcmp(sc, "brestore")) s_brestore();
	else if (!strcmp(sc, "cntdis")) s_cntdis();
	else if (!strcmp(sc, "cntrate")) s_cntrate();
	else if (!strcmp(sc, "bsmall")) s_bsmall();
	else if (!strcmp(sc, "bexcl")) s_bexcl();
	else if (!strcmp(sc, "bauto")) s_bauto();
	else if (!strcmp(sc, "invauto")) s_invauto();
	else if (!strcmp(sc, "inv")) s_inv();
	else if (!strcmp(sc, "migrate")) s_migrate();
	else if (!strcmp(sc, "csv") && (argc > 3)) s_csv(argv[3]);
	else {
		printf("kich ban la\n");
		return 2;
	}
	/* cho ghi xong roi tat may binh thuong */
	run(500);
	if (logStatus() & 0x04)
		fail("logErr");
	save();
	printf("violations=%d writes=%d erases=%d status=0x%02X\n", violations, writes, erases, logStatus());
	return violations ? 1 : 0;
}
