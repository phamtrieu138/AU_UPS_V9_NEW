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
