/***********************************************************************************************************************
* File Name    : r_log.c
* Description  : Log loi vao data flash (thu vien PFDL Type04). Xem Document/ke_hoach_log_flash.md
*
* Bo tri 4 KB (index PFDL 0..0xFFF, CPU doc truc tiep tai 0xF1000):
*   Block 0-2: vong su kien, ban ghi 64 B (16 ban/block, 48 ban). Block ke tiep duoc xoa san luc ranh.
*   Block 3  : bo dem tich luy, ban ghi 64 B (16 ban; FW truoc 32 B). Day thi xoa khi PWM khong chay (tru SYS_OFF).
* Ban ghi su kien: [0] loai (ghi sau cung = commit) [1-2] seq [3-5] phut chay [6] state [7] checksum header
*                  [8-61] du lieu [62-63] CRC16. Ban ghi phien xa / ngan mach ghi dan tung byte, CRC ghi khi dong.
* Moi thao tac flash chay nen: main goi logTask() moi 1ms, moi lan toi da 1 lenh PFDL.
***********************************************************************************************************************/
#include "r_cg_macrodriver.h"
#include "r_cg_serial.h"
#include "r_cg_adc.h"
#include "r_cg_wdt.h"
#include <string.h>
#include "r_cg_userdefine.h"
#include "r_log.h"
#include "pfdl.h"

/* RESF: ghi trong hdwinit (truoc khi cstart xoa .bss) nen dat o section khong khoi tao */
#pragma section bss LOG_NOINIT
uint8_t logResf;
/* dau "da tat may": dat o SYS_OFF (sau clearPowerMCU_ON 5V tut tu tu -> reset LVD la binh thuong).
 * LVIRF = 1 nghia la VDD chua xuong duoi POR nen RAM con giu -> dau con doc duoc */
uint16_t logOffMark;
/* giu nguon khi reset luc dang xa (r_main.c): dau dang xa + so lan tu chay lai (kem ban dao chong RAM rac) */
uint16_t disMark;
uint8_t disRsCnt, disRsCntN;
#pragma section

/* RAM khong khoi tao: sau POR la rac. RL78 doc o RAM chua tung ghi -> loi parity -> RESET (RESF 0x04).
 * Goi 1 lan, dau R_MAIN_UserInit, truoc moi lan doc cac bien tren (logResf da ghi trong hdwinit):
 * tam tat reset parity, doc thu du moi byte, RPEF bat = co o rac -> ghi lai mac dinh (ghi xong parity dung),
 * roi bat lai reset parity. Kiem magic / cap dao bit van giu de bat RAM rac co parity tinh co dung */
void __near logNoinitCheck(void) {
	volatile uint16_t t;
	RPECTL = 0x80;		/* RPERDIS = 1, RPEF = 0 */
	t = *(volatile uint16_t *) &logOffMark;
	t = *(volatile uint16_t *) &disMark;
	t = *(volatile uint8_t *) &disRsCnt;
	t = *(volatile uint8_t *) &disRsCntN;
	if (RPEF) {
		logOffMark = 0;
		disMark = 0;
		disRsCnt = 0;
		disRsCntN = 0xFF;
	}
	RPECTL = 0x00;		/* RPEF = 0, RPERDIS = 0: bat lai reset parity */
}

/* ------------------------------------------------------------------ hang so */
#define EV_PER_BLK		16
#define EV_N			48
#define EV_LEN			64
#define CNT_BASE		3072u
#define CNT_LEN			64
#define CNT_N			16
#define CNT_LEN_OLD		32		/* FW truoc: 32 B/ban, 32 ban (logInit chuyen doi 30 byte dau) */
#ifndef DFP
#define DFP(i)			((uint8_t *) (0x1000u + (i)))	/* data flash 0xF1000 (near). Test tren PC dinh nghia lai */
#endif

#define S_SESS			0		/* slot RAM */
#define S_SHORT			1
#define S_MISC			2
#define S_CNT			3
#define SLOT_N			4

#define BLK_BLANK		0
#define BLK_USED		1
#define BLK_NEED		2		/* can xoa */
#define BLK_ER_USE		3		/* dang xoa de dung ngay */
#define BLK_ER_BLANK	4		/* dang xoa san */

#define LOG_HV_OK		250		/* HV_data.RMS (V) coi la PP da len ap */
#define SHORT_HOLD_MIN	60		/* ngan mach cung ket qua chi ghi chi tiet 1 lan / 60 phut */
#define CNT_SAVE_MIN	360		/* luu bo dem dinh ky 6h */
#define CNT_GAP_MIN		10		/* luu bo dem do su kien cach nhau >= 10 phut (mon flash khi loi lap); co doi / SYS_STOP: luu ngay */
#define BURST_QUIET_MS	1000

/* offset ban ghi ngan mach */
#define SH_MODE		8
#define SH_LEVEL	9
#define SH_DELAY	10
#define SH_PEAK		11
#define SH_PWMMS	13
#define SH_RELAYMS	15
#define SH_VBAT		17
#define SH_HVPRE	19
#define SH_HVPOST	21
#define SH_RMS		23
#define SH_TRD		25
#define SH_PRE		27
#define SH_CONF		43
#define SH_POST		46
#define SH_NPULSE	54
#define SH_P2		55
#define SH_RESULT	59
/* offset ban ghi phien xa */
#define SE_KIND		8
#define SE_VBAT		9
#define SE_TEMP		11
#define SE_MIL		13		/* 6 moc */
#define SE_HV		19		/* 6 diem */
#define SE_VB		25		/* 6 diem */
#define SE_REASON	31
#define SE_DUR		32
#define SE_VBMIN	34
#define SE_HVMIN	36
#define SE_HVMAX	38
#define SE_RMSMAX	40
#define SE_NREC		42
/* so lieu binh (Document/phan_tich_binh_yeu.md muc 11): chi ghi so tho, R* tinh tren PC */
#define SE_AS		43		/* 16 bit: tong dong AC x thoi gian, A.s AC */
#define SE_NRUN		45		/* so lan motor chay (Iac trung binh > 1.5A luc 0.9s) */
#define SE_VEND		46		/* ma Vbat luc dong nho cuoi phien */
#define SE_RUN1		47		/* lan chay dau sau >= 2 phut: Vtruoc, Vtai, Iac/0.02A, nghi (x5.1s), phut trong phien */
#define SE_RUNL		52		/* lan chay cuoi: 5 byte nhu tren + A.s luc do (16 bit) */
#define SE_FLAG		59		/* co LOG_F_* luc dong phien */
#define SE_BRES		60		/* ket qua xet AQ trong phien: BR_* (0xFF: khong ket luan) */
#define BR_WEAK		1		/* cat 0x03 som (< BATT_WEAK_AS) -> dat co AQ yeu */
#define BR_CUT_OK	2		/* cat 0x03 nhung khong ket luan (da xa du / binh chua day / dong lon / C750 = 0) */
#define BR_PASS		3		/* xa >= BATT_WEAK_AS, co motor chay, khong cat: dat */
#define RUN_CAP_W	45		/* chup lan chay o cua so thu 45 (0.9s): binh hong nang sut < 19.2V bi cat 0x03 sau ~1s */
#define RUN_AVG_W	25		/* Vtai / Iac = trung binh cua so 21..45 (0.4-0.9s, bo dong khoi dong ~0.2s) */
#define MIL_N		6
/* offset ban ghi bo dem (RAM giu dung dinh dang flash) */
#define C_SEQ		1
#define C_RUN		3		/* 24 bit */
#define C_DIS		6		/* 24 bit */
#define C_PP		9		/* 16 bit */
#define C_SREC		11		/* 16 bit */
#define C_SCHG		13
#define C_LATCH		14
#define C_STOP		15
#define C_BRIDGE	16		/* 16 bit */
#define C_REJ		18		/* 16 bit */
#define C_PPF		20
#define C_OV01		21
#define C_UV03		22
#define C_TO06		23
#define C_OVG		24
#define C_RWDT		25
#define C_RLVD		26
#define C_ROTH		27
#define C_DEAD		28
#define C_PEAK		29
/* bao AQ yeu / inverter hong (ban 64 B) */
#define C_FLAG		30		/* LOG_F_* (byte 31-61 du phong) */

/* ------------------------------------------------------------------ bien ngoai */
extern sysCommon_t sysCom;
extern sysDis_t sysDis;
extern sysCharge_t sysCharg;
extern uint8_t timeOfChargeState;
extern analogData_t HV_data, Vbat_data, out_curr_data;
extern uint8_t overRMScnt[8];
extern battMin_t battMinCal;
extern volatile uint16_t g_uart0_tx_count;

volatile uint8_t logCmd = 0;

/* ------------------------------------------------------------------ slot + flash */
typedef struct {
	uint8_t img[EV_LEN];	/* anh ban ghi trong RAM, 0xFF = chua co du lieu */
	uint8_t wr[EV_LEN / 8];	/* bit: byte da ghi xuong flash */
	uint16_t addr;			/* index PFDL */
	uint8_t len;
	uint8_t st;				/* 0 trong, 1 dang mo, 2 dong (giai phong khi ghi xong) */
} slot_t;
static slot_t sl[SLOT_N];

static pfdl_descriptor_t fdlDesc;
static pfdl_request_t fdlReq;
static slot_t *fdlQ;
static uint8_t fdlBusy = 0, fdlIdx, fdlLen;	/* fdlLen = 0: dang xoa */
static uint8_t erasePend = 0, eraseBlk;		/* erasePend: bit b = block b can xoa */
static uint8_t cntErasing = 0;				/* dang xoa block bo dem (chi yeu cau 1 lan) */
static uint8_t blkSt[3];
static uint8_t logErr = 0;
static uint8_t nextPos = 0, cntPos = 0;
static uint16_t evSeq = 0;

static uint8_t cnt[CNT_LEN];		/* bo dem, dung dinh dang ban ghi flash */
static uint8_t cntReq = 0;	/* 1: luu khi cach lan truoc >= CNT_GAP_MIN; 2: co bao doi, luu ngay */

/* ------------------------------------------------------------------ trang thai quan sat */
static uint8_t startupDone = 0, clearSt = 0;
#ifndef LOG_DUMP_P40
static uint8_t dumpSt = 0, dumpWait = 0;
#endif
static uint8_t prevState = SYS_STARTUP;
static uint16_t msRun = 0, msDis = 0, minSave = CNT_GAP_MIN, bootMin = 0;	/* minSave: phut tu lan luu bo dem truoc */
static uint16_t pwmMs = 0, relayMs = 0, sinceCut = 0xFFFF, ppMs = 0, ppSec = 0, ppMs1000 = 0;
static uint8_t prevRelay = 0;
static uint16_t lastCut = 0, lastRej = 0;
static uint8_t ring10[15 * 3], ring10Idx = 0, tick10 = 0;
/* dot ngan mach */
static uint8_t burstOpen = 0, burstHold = 0, adShort = 0, lastShortRes = 0;
static uint16_t burstMs = 0, burstCut0 = 0, lastShortMin = 0;
/* phien xa */
static uint8_t sessOpen = 0, sessErr = 0, adReason = 0, adPending = 0, sessNrec;
static uint16_t sessMs = 0, sessMin0, sessVbMin, sessHvMin, sessHvMax, sessRmsMax;
/* so lieu binh trong phien, dem theo cua so RMS 20ms (logCycIdx). Lan cuoi / tong giu RAM, chep luc dong phien */
static uint8_t bCyc, bN, bVend, bRunW, bLast[7], bFloat, bCut, bRes;
static uint16_t bAcc, bAs, bIdleW, bVsum, bIsum;
/* inverter hong: thoi diem bat dau dot ngan mach; tu xa chot ngan mach luc bat PWM -> cho phan xu phia luoi */
static uint16_t burstPwm, invPendMs;
static uint8_t invPend = 0;
/* phien xa chet dot ngot phat hien luc khoi dong */
static uint8_t deadPos = 0xFF;

static const uint8_t ppCurveMs[6] = { 5, 10, 20, 50, 100, 150 };

/* ================================================================== tien ich */
static uint16_t __near crc16(const uint8_t *p, uint8_t n) {
	uint16_t c = 0xFFFF;
	uint8_t i;
	while (n--) {
		c ^= (uint16_t) (*p++) << 8;
		for (i = 0; i < 8; i++)
			c = (c & 0x8000) ? (uint16_t) ((c << 1) ^ 0x1021) : (uint16_t) (c << 1);
	}
	return c;
}
static void __near put16(uint8_t *p, uint16_t v) {
	p[0] = (uint8_t) v;
	p[1] = (uint8_t) (v >> 8);
}
static uint16_t __near get16(const uint8_t *p) {
	return (uint16_t) (p[0] | ((uint16_t) p[1] << 8));
}
static uint8_t __near sat8(uint16_t v) {
	return (v > 254) ? 254 : (uint8_t) v;	/* 255 = 0xFF = "khong co" */
}
static void __near cInc(uint8_t o) {		/* bo dem 8 bit, dung o 254 */
	if (cnt[o] < 254)
		cnt[o]++;
}
static void __near cAdd16(uint8_t o, uint16_t d) {	/* bo dem 16 bit, dung o 65534 */
	uint16_t v = get16(&cnt[o]);
	put16(&cnt[o], (d > (uint16_t) (65534u - v)) ? 65534u : (uint16_t) (v + d));
}
static void __near cInc24(uint8_t o) {
	if (++cnt[o] == 0)
		if (++cnt[o + 1] == 0)
			++cnt[o + 2];
}
static void __near setOnce(uint8_t *p, uint8_t v) {	/* byte chi ghi 1 lan */
	if (*p == 0xFF)
		*p = v;
}
static uint8_t __near isDis(uint8_t s) {
	return (s == SYS_DIS) || (s == SYS_DIS_ERR) || (s == SYS_AUTO_DIS);
}
static uint8_t __near logOn(void) {
#ifdef LOG_DISABLE
	return 0;
#else
	return startupDone && (timeOfChargeState != 0) && (clearSt == 0);
#endif
}
static uint8_t __near hvByte(void) {
	return (HV_data.RMS >= 510) ? 255 : (uint8_t) (HV_data.RMS >> 1);
}
static uint8_t __near blankAt(uint16_t a, uint16_t n) {
	const uint8_t *p = DFP(a);
	while (n--)
		if (*p++ != 0xFF)
			return 0;
	return 1;
}
static uint8_t __near slotInBlk(uint8_t b) {	/* slot su kien dang dung block b */
	uint8_t s;
	for (s = 0; s < S_CNT; s++)
		if (sl[s].st && ((sl[s].addr >> 10) == b))
			return 1;
	return 0;
}

/* header ban ghi su kien (seq + checksum dien khi cap vi tri) */
static uint8_t * __near hdr(uint8_t s, uint8_t type) {
	slot_t *q = &sl[s];
	uint8_t *p = q->img;
	uint8_t sub;
	memset(p, 0xFF, EV_LEN);
	memset(q->wr, 0, sizeof(q->wr));
	q->len = EV_LEN;
	p[0] = type;
	memcpy(&p[3], &cnt[C_RUN], 3);
	if (sysCom.state == SYS_AUTO_DIS)
		sub = sysCom.autoDisState;
	else if ((sysCom.state == SYS_CHARGE) || (sysCom.state == SYS_CHARGE_ERR))
		sub = sysCharg.chargeState;
	else
		sub = (uint8_t) sysDis.state;
	p[6] = (uint8_t) (((uint8_t) sysCom.state << 4) | (sub & 0x0F));
	return p;
}

/* cap vi tri trong vong su kien cho slot s, dien seq + checksum header */
static void __near alloc(uint8_t s) {
	slot_t *q = &sl[s];
	uint8_t b, i, sum;
	if (nextPos >= EV_N)
		nextPos = 0;
	b = (uint8_t) (nextPos / EV_PER_BLK);
	if ((blkSt[b] == BLK_NEED) || (blkSt[b] == BLK_ER_BLANK)) {
		if (blkSt[b] == BLK_NEED)
			erasePend |= (uint8_t) (1 << b);	/* xoa truoc khi ghi: engine xoa truoc, ghi sau */
		blkSt[b] = BLK_ER_USE;
		for (i = 0; i < S_CNT; i++)			/* ban cu con mo trong block nay (vong quay het) thi bo */
			if ((i != s) && sl[i].st && ((sl[i].addr >> 10) == b))
				sl[i].st = 0;
	} else if (blkSt[b] == BLK_BLANK)
		blkSt[b] = BLK_USED;
	q->addr = (uint16_t) nextPos * EV_LEN;
	nextPos++;
	if ((nextPos % EV_PER_BLK) == 0) {	/* vua dung o cuoi block: hen xoa san block ke tiep (cu nhat) */
		i = (uint8_t) ((b + 1) % 3);	/* -> luon giu it nhat 2 block day = 32 ban */
		if (blkSt[i] == BLK_USED)
			blkSt[i] = BLK_NEED;
	}
	evSeq++;
	put16(&q->img[1], evSeq);
	sum = 0;
	for (i = 0; i < 7; i++)
		sum += q->img[i];
	q->img[7] = sum;
	q->st = 1;
}
static void __near closeSlot(uint8_t s) {
	slot_t *q = &sl[s];
	put16(&q->img[q->len - 2], crc16(q->img, (uint8_t) (q->len - 2)));
	q->st = 2;
}
static uint8_t __near pending(slot_t *q, uint8_t i) {
	return (q->img[i] != 0xFF) && !(q->wr[i >> 3] & (uint8_t) (1 << (i & 7)));
}
static void __near markWr(slot_t *q, uint8_t i, uint8_t n) {
	while (n--) {
		q->wr[i >> 3] |= (uint8_t) (1 << (i & 7));
		i++;
	}
}

/* ================================================================== engine flash */
static void __near engine(void) {
	pfdl_status_t r;
	uint8_t s, i, n;
	slot_t *q;
	if (fdlBusy) {
		r = PFDL_Handler();
		if (r == PFDL_BUSY)
			return;
		fdlBusy = 0;
		if (r != PFDL_OK)
			logErr = 1;
		if (fdlLen)
			markWr(fdlQ, fdlIdx, fdlLen);
		else if (eraseBlk == 3) {
			cntPos = 0;
			cntErasing = 0;
		} else
			blkSt[eraseBlk] = (blkSt[eraseBlk] == BLK_ER_USE) ? BLK_USED : BLK_BLANK;
		return;
	}
#ifndef LOG_DUMP_P40
	if (dumpSt)
		return;						/* dang dump: CPU doc flash, khong chay lenh */
#endif
	if (erasePend) {
		for (i = 0; !(erasePend & (1 << i)); i++)
			;
		erasePend &= (uint8_t) ~(1 << i);
		eraseBlk = i;
		fdlLen = 0;
		fdlReq.index_u16 = i;
		fdlReq.command_enu = PFDL_CMD_ERASE_BLOCK;
	} else {
		for (s = 0; s < SLOT_N; s++) {
			q = &sl[s];
			if (q->st == 0)
				continue;
			if ((s != S_CNT) && (blkSt[q->addr >> 10] == BLK_ER_USE))
				continue;				/* cho xoa xong */
			/* byte 1..len-1 truoc, byte 0 (loai = commit) sau cung */
			for (i = 1; (i < q->len) && !pending(q, i); i++)
				;
			if (i < q->len)
				break;
			if (pending(q, 0)) {
				i = 0;
				break;
			}
			if (q->st == 2)
				q->st = 0;			/* da ghi het */
		}
		if (s >= SLOT_N)
			return;
		n = 1;
		if (i != 0)
			while (((uint8_t) (i + n) < q->len) && (n < 16) && pending(q, (uint8_t) (i + n)))
				n++;
		fdlQ = q;
		fdlIdx = i;
		fdlLen = n;
		fdlReq.index_u16 = q->addr + i;
		fdlReq.data_pu08 = &q->img[i];
		fdlReq.bytecount_u16 = n;
		fdlReq.command_enu = PFDL_CMD_WRITE_BYTES;
	}
	r = PFDL_Execute(&fdlReq);
	if (r == PFDL_BUSY)
		fdlBusy = 1;
	else {							/* ket thuc ngay (loi tham so...): coi nhu xong, bao loi */
		if (r != PFDL_OK)
			logErr = 1;
		if (fdlLen)
			markWr(fdlQ, fdlIdx, fdlLen);
		else if (eraseBlk < 3)
			blkSt[eraseBlk] = BLK_USED;
		else
			cntErasing = 0;
	}
}

/* ================================================================== bo dem */
static void __near cntSave(void) {
	slot_t *q = &sl[S_CNT];
	if ((q->st != 0) || cntErasing)
		return;						/* ban truoc chua ghi xong / dang xoa: de lan sau */
	/* block day: xoa roi ghi lai khi PWM khong chay (MCU duoc giu nguon o moi trang thai tru SYS_OFF). Cu: chi khi dang
	 * nap -> binh yeu cat 0x03 -> STOP -> tat nguon truoc khi luu, mat co (thu cap AQ 2, 2026-12-10) */
	if (cntPos >= CNT_N) {
		if (!sysDis.PWMflag && (sysCom.state != SYS_OFF)) {
			erasePend |= 0x08;
			cntErasing = 1;
		}
		return;
	}
	cnt[0] = LOG_T_CNT;
	put16(&cnt[C_SEQ], (uint16_t) (get16(&cnt[C_SEQ]) + 1));
	memcpy(q->img, cnt, CNT_LEN);
	memset(q->wr, 0, sizeof(q->wr));
	q->len = CNT_LEN;
	q->addr = CNT_BASE + (uint16_t) cntPos * CNT_LEN;
	cntPos++;
	closeSlot(S_CNT);
	cntReq = 0;
	minSave = 0;
}

/* ================================================================== khoi dong */
/* ban bo dem hop le (loai + CRC) co seq moi nhat trong block 3, ban dai len byte; 0xFF: khong co */
static uint8_t __near cntFind(uint8_t len, uint8_t n) {
	uint8_t i, best = 0xFF;
	uint16_t sq, bestSq = 0;
	const uint8_t *p;
	for (i = 0; i < n; i++) {
		p = DFP(CNT_BASE + (uint16_t) i * len);
		if ((p[0] != LOG_T_CNT) || (crc16(p, (uint8_t) (len - 2)) != get16(&p[len - 2])))
			continue;
		sq = get16(&p[C_SEQ]);
		if ((best == 0xFF) || ((int16_t) (sq - bestSq) > 0)) {
			best = i;
			bestSq = sq;
		}
	}
	return best;
}
void __near logInit(void) {
	uint8_t i, best = 0xFF, bestSess = 0xFF, b, sum;
	uint16_t sq, bestSq = 0, sessSq = 0;
	const uint8_t *p;
	fdlDesc.fx_MHz_u08 = 16;			/* HOCO 16 MHz (option byte E9) */
	fdlDesc.wide_voltage_mode_u08 = 0;	/* full speed mode */
	if (PFDL_Open(&fdlDesc) != PFDL_OK)
		logErr = 1;
	for (i = 0; i < 100; i++)			/* cho data flash san sang doc truc tiep sau DFLEN = 1 */
		NOP();
	/* bo dem: ban hop le co seq moi nhat. Chua co ban 64 B thi lay ban 32 B cua FW truoc (30 byte dau
	 * cung dinh dang), danh dau block day -> xoa luc nap on dinh roi ghi dinh dang moi */
	cntPos = 0;
	best = cntFind(CNT_LEN, CNT_N);
	if (best != 0xFF) {
		memcpy(cnt, DFP(CNT_BASE + (uint16_t) best * CNT_LEN), CNT_LEN);
		cntPos = (uint8_t) (best + 1);
	} else if ((best = cntFind(CNT_LEN_OLD, 1024 / CNT_LEN_OLD)) != 0xFF) {
		memcpy(cnt, DFP(CNT_BASE + (uint16_t) best * CNT_LEN_OLD), CNT_LEN_OLD - 2);
		cntPos = CNT_N;
	}
	while ((cntPos < CNT_N) && !blankAt(CNT_BASE + (uint16_t) cntPos * CNT_LEN, CNT_LEN))
		cntPos++;
	/* su kien: header hop le, seq moi nhat; phien xa moi nhat */
	best = 0xFF;
	for (i = 0; i < EV_N; i++) {
		p = DFP((uint16_t) i * EV_LEN);
		if ((p[0] < LOG_T_SHORT) || (p[0] > LOG_T_FAULT))
			continue;
		sum = 0;
		for (b = 0; b < 7; b++)
			sum += p[b];
		if (sum != p[7])
			continue;
		sq = get16(&p[1]);
		if ((best == 0xFF) || ((int16_t) (sq - bestSq) > 0)) {
			best = i;
			bestSq = sq;
		}
		if ((p[0] == LOG_T_SESSION) && ((bestSess == 0xFF) || ((int16_t) (sq - sessSq) > 0))) {
			bestSess = i;
			sessSq = sq;
		}
	}
	for (b = 0; b < 3; b++)
		blkSt[b] = blankAt((uint16_t) b * 1024, 1024) ? BLK_BLANK : BLK_USED;
	nextPos = 0;
	if (best != 0xFF) {
		evSeq = bestSq;
		nextPos = (uint8_t) ((best + 1) % EV_N);
		/* bo qua vi tri do (ghi do dang luc mat dien) trong cung block */
		while (((nextPos % EV_PER_BLK) != 0) && !blankAt((uint16_t) nextPos * EV_LEN, EV_LEN))
			nextPos = (uint8_t) (nextPos + 1);
	}
	b = (uint8_t) (nextPos / EV_PER_BLK);
	if (((nextPos % EV_PER_BLK) == 0) && (blkSt[b] == BLK_USED))
		blkSt[b] = BLK_NEED;			/* vi tri ke tiep o dau block cu: xoa truoc khi dung */
	/* phien xa moi nhat chua dong (CRC trong) = may chet giua phien */
	if ((bestSess != 0xFF) && (get16(DFP((uint16_t) bestSess * EV_LEN + EV_LEN - 2)) == 0xFFFF))
		deadPos = bestSess;
	/* co bao: ban bo dem chi ghi duoc khi block con cho / dang nap (xoa block). Binh yeu lam may cat 0x03 -> STOP -> tat
	 * nguon truoc khi luu thi co mat. Ban phien xa (ghi ngay khi dong) giu co luc dong (SE_FLAG): AQ yeu chi doi trong
	 * phien nen lay theo phien moi nhat; inverter gop ca hai (dat ngoai phien khi phan xu phia luoi) */
	if (bestSess != 0xFF) {
		b = *DFP((uint16_t) bestSess * EV_LEN + SE_FLAG);
		if (b != 0xFF)
			cnt[C_FLAG] = (uint8_t) ((cnt[C_FLAG] & LOG_F_INV) | b);
	}
}

/* goi khi het SYS_STARTUP: dem nguyen nhan reset, ghi ban khoi dong bat thuong, dong phien chet */
static void __near bootEvent(uint8_t resf) {
	uint8_t *p, i, lastMil = 0xFF;
	const uint8_t *d;
	slot_t *q;
	if (resf & 0x10)
		cInc(C_RWDT);
	else if (resf & 0x01)
		cInc(C_RLVD);
	else if (resf & 0x86)
		cInc(C_ROTH);
	if ((resf == 0) && (deadPos == 0xFF))
		return;
	p = hdr(S_MISC, LOG_T_BOOT);
	p[8] = resf;
	put16(&p[12], Vbat_data.RMS);
	p[14] = sysCharg.lineFlag;
	if (deadPos != 0xFF) {
		cInc(C_DEAD);
		q = &sl[S_SESS];
		d = DFP((uint16_t) deadPos * EV_LEN);
		for (i = 0; i < MIL_N; i++)
			if (d[SE_MIL + i] != 0xFF)
				lastMil = i;
		p[9] = d[1];
		p[10] = d[2];
		p[11] = lastMil;
		p[15] = d[SE_KIND];
		/* nap lai ban phien vao slot, danh dau byte da co, them ly do 0xFD + CRC de dong */
		q->len = EV_LEN;
		q->addr = (uint16_t) deadPos * EV_LEN;
		memcpy(q->img, d, EV_LEN);
		memset(q->wr, 0, sizeof(q->wr));
		for (i = 0; i < EV_LEN; i++)
			if (q->img[i] != 0xFF)
				markWr(q, i, 1);
		setOnce(&q->img[SE_REASON], 0xFD);
		closeSlot(S_SESS);
		deadPos = 0xFF;
	}
	alloc(S_MISC);
	closeSlot(S_MISC);
	cntReq |= 1;
}

/* ================================================================== su kien */
static uint8_t __near peakOf(const volatile int8_t *v, uint8_t n, uint8_t pk) {
	int8_t x;
	while (n--) {
		x = *v++;
		if (x < 0)
			x = (int8_t) (-(x + 1));	/* -128 -> 127 */
		if ((uint8_t) x > pk)
			pk = (uint8_t) x;
	}
	return pk;
}

/* lay du lieu ISR chup (logCap == 2) */
static void __near takeCapture(void) {
	uint8_t *p = sl[S_SHORT].img;
	uint8_t i, pk;
	pk = peakOf(logPre, LOG_PRE_N, 0);
	pk = peakOf(logConf, logConfN, pk);
	pk = peakOf(logPost, LOG_POST_N, pk);		/* pk = |ADC-currZero|/4 */
	if ((uint8_t) (pk * 2) > cnt[C_PEAK])		/* luu ADC/2 (pk <= 127 -> <= 254) */
		cnt[C_PEAK] = (uint8_t) (pk * 2);
	if (burstOpen) {				/* xung retry: ghi xung 2, 3 */
		i = (uint8_t) (logCutTotal - burstCut0);
		if ((burstHold != 2) && (i >= 2) && (i <= 3)) {
			p += SH_P2 + (i - 2) * 2;
			setOnce(p, sat8(burstMs));
			setOnce(p + 1, pk);
		}
		return;
	}
	burstOpen = 1;
	burstMs = 0;
	burstCut0 = (uint16_t) (logCutTotal - 1);
	/* relay con hut luoi: dong cua tai qua luoi, khong phai cau H (0xFFFF). Relay nha, PWM chua bat (cau H tat) ma co
	 * dong ra: cau H da chet (0). Dang chay PWM: so ms tu luc bat */
	burstPwm = sysDis.relayFlag ? 0xFFFF : (sysDis.PWMflag ? pwmMs : 0);
	if (sessOpen)
		setOnce(&sl[S_SESS].img[SE_MIL + 5], sat8(sessMs / 50));
	if (sl[S_SHORT].st != 0) {		/* ban truoc chua ghi xong: dot nay chi dem */
		burstHold = 2;
		return;
	}
	hdr(S_SHORT, LOG_T_SHORT);
	p[SH_MODE] = (uint8_t) sysCom.state;
	p[SH_LEVEL] = logCapLevel;
	p[SH_DELAY] = logCapDelay;
	put16(&p[SH_PEAK], (uint16_t) pk * 4);
	put16(&p[SH_PWMMS], pwmMs);
	put16(&p[SH_RELAYMS], relayMs);
	put16(&p[SH_VBAT], Vbat_data.RMS);
	put16(&p[SH_HVPRE], logCapHVpre);
	put16(&p[SH_HVPOST], logCapHVpost);
	put16(&p[SH_RMS], out_curr_data.RMS);
	put16(&p[SH_TRD], logCapTRD);
	for (i = 0; i < LOG_PRE_N; i++)		/* theo thu tu thoi gian: cu nhat truoc */
		p[SH_PRE + i] = (uint8_t) logPre[(logPreIdx + i) & (LOG_PRE_N - 1)];
	for (i = 0; i < 3; i++)
		p[SH_CONF + i] = (i < logConfN) ? (uint8_t) logConf[i] : 0;
	for (i = 0; i < LOG_POST_N; i++)
		p[SH_POST + i] = (uint8_t) logPost[i];
	/* cung ket qua voi ban gan nhat trong SHORT_HOLD_MIN: giu RAM, quyet dinh luc ket thuc */
	burstHold = (lastShortRes != 0) && ((uint16_t) (bootMin - lastShortMin) < SHORT_HOLD_MIN);
	if (!burstHold)
		alloc(S_SHORT);
}

static void __near burstEnd(uint8_t res) {
	uint8_t *p = sl[S_SHORT].img;
	burstOpen = 0;
	cntReq |= 1;
	/* tu xa chot ngan mach (sau retry) luc bat PWM: chua dat co, ve luoi 10s khong cat moi dat (logTask) */
	if ((res == LOG_SR_AUTODIS) && (burstPwm < INV_SHORT_PWM_MS)) {
		invPend = 1;
		invPendMs = 0;
	}
	if (res == LOG_SR_CHARGE)
		cInc(C_SCHG);
	else if (res >= LOG_SR_AUTODIS || res == LOG_SR_RECOVER) {
		cAdd16(C_SREC, 1);
		if (sessOpen && (sessNrec < 254))
			sessNrec++;
	} else {
		cInc(C_LATCH);
		if (res == LOG_SR_STOP)
			cInc(C_STOP);
		/* xa chot loi sau du retry, bat dau < 500ms sau khi bat PWM (chua kip co tai) hoac luc PWM chua bat = cau H hong */
		if (burstPwm < INV_SHORT_PWM_MS)
			cnt[C_FLAG] |= LOG_F_INV;
	}
	if (burstHold == 2)
		return;
	if (burstHold) {
		if (res == lastShortRes)
			return;					/* cung loai, moi ghi gan day: chi dem */
		alloc(S_SHORT);
	}
	if (sl[S_SHORT].st == 0)
		return;						/* slot bi bo (xoa block) */
	p[SH_NPULSE] = sat8((uint16_t) (logCutTotal - burstCut0));
	p[SH_RESULT] = res;
	closeSlot(S_SHORT);
	lastShortRes = res;
	lastShortMin = bootMin;
}

static void __near ppEvent(uint8_t mode) {
	uint8_t *p, i;
	cInc(C_PPF);
	cntReq |= 1;
	if (Vbat_data.RMS >= INV_PP_VBAT_MIN) {
		cnt[C_FLAG] |= LOG_F_INV;	/* PP khong len ap (HV < 35V) du Vbat con: xa that va tu xa deu tinh */
		cntReq |= 2;
	}
	if (sl[S_MISC].st != 0)
		return;
	p = hdr(S_MISC, LOG_T_PP);
	put16(&p[8], ppSec);
	put16(&p[11], Vbat_data.RMS);
	put16(&p[13], HV_data.RMS);
	p[15] = (sinceCut < 1000) ? 1 : 0;
	p[16] = mode;
	for (i = 0; i < 15; i++)		/* theo thu tu thoi gian: cu nhat truoc */
		memcpy(&p[17 + i * 3], &ring10[((ring10Idx + i) % 15) * 3], 3);
	alloc(S_MISC);
	closeSlot(S_MISC);
}

static void __near faultEvent(uint8_t code, uint8_t mode, uint8_t cOff) {
	uint8_t *p, i, k;
	cInc(cOff);
	cntReq |= 1;
	if (sl[S_MISC].st != 0)
		return;
	p = hdr(S_MISC, LOG_T_FAULT);
	p[8] = code;
	p[9] = mode;
	for (i = 0; i < 8; i++)
		if (overRMScnt[i] >= overRMScntMAX[i]) {
			p[10] = i;
			break;
		}
	put16(&p[11], Vbat_data.RMS);
	put16(&p[13], HV_data.RMS);
	put16(&p[15], out_curr_data.RMS);
	k = logCycIdx;
	for (i = 0; i < LOG_CYC_N; i++) {
		p[17 + i] = logRms[(k + i) & (LOG_CYC_N - 1)];
		p[33 + i] = logVb[(k + i) & (LOG_CYC_N - 1)];
	}
	memcpy(&p[49], overRMScnt, 8);
	put16(&p[57], Vbat_data.longRMS);
	put16(&p[59], (uint16_t) (sysDis.disCnt / 6000));
	p[61] = battMinCal.battMinCalState;
	alloc(S_MISC);
	closeSlot(S_MISC);
}

/* ================================================================== phien xa */
static uint8_t __near vbNow(void) {
	return logVbCode(Vbat_data.RMS);
}
static void battWin(void);
static void __near sessTask(uint8_t st, uint8_t on) {
	uint8_t *p = sl[S_SESS].img;
	uint8_t i, t;
	if (!sessOpen) {
		if (!on || !isDis(st) || (sl[S_SESS].st != 0))
			return;
		hdr(S_SESS, LOG_T_SESSION);
		p[SE_KIND] = st;
		put16(&p[SE_VBAT], Vbat_data.RMS);
		p[SE_TEMP] = (uint8_t) (int8_t) (battTempX10() / 10);
		alloc(S_SESS);
		sessOpen = 1;
		sessMs = 0;
		sessErr = 0;
		sessNrec = 0;
		sessMin0 = bootMin;
		sessVbMin = 0xFFFF;
		sessHvMin = 0xFFFF;
		sessHvMax = 0;
		sessRmsMax = 0;
		bCyc = logCycIdx;
		bN = 0;
		bVend = 0xFF;
		bIdleW = 0;
		bRunW = 0;
		bAcc = 0;
		bAs = 0;
		bCut = 0;
		bRes = 0xFF;
#ifdef TEST_NO_FLOAT_CHECK
		bFloat = 1;							/* test: AQ nap day ngoai, khong can float truoc khi xa */
#else
		bFloat = (sysCharg.chargeState == 2);	/* binh day (float / tu xa) luc bat dau phien */
#endif
		memset(bLast, 0xFF, sizeof(bLast));
		return;
	}
	if (sessMs < 65535)
		sessMs++;
	if (!isDis(st)) {				/* dong phien */
		t = adReason ? adReason : sessErr;
		p[SE_REASON] = (uint8_t) ((st << 4) | (t & 0x0F));
		put16(&p[SE_DUR], (uint16_t) (bootMin - sessMin0));
		put16(&p[SE_VBMIN], sessVbMin);
		put16(&p[SE_HVMIN], sessHvMin);
		put16(&p[SE_HVMAX], sessHvMax);
		put16(&p[SE_RMSMAX], sessRmsMax);
		p[SE_NREC] = sessNrec;
		put16(&p[SE_AS], bAs);
		p[SE_NRUN] = bN;
		p[SE_VEND] = bVend;
		memcpy(&p[SE_RUNL], bLast, sizeof(bLast));
		p[SE_FLAG] = cnt[C_FLAG];
		p[SE_BRES] = bRes;
		if (sl[S_SESS].st == 1)
			closeSlot(S_SESS);
		sessOpen = 0;
		adReason = 0;
		cntReq |= 1;
		return;
	}
	/* moc (lan dau dat moc, don vi 50ms, toi da 254) */
	t = sat8(sessMs / 50);
	if (sysDis.relayFlag == FALSE)
		setOnce(&p[SE_MIL + 0], t);
	if (sysDis.PPflag) {
		setOnce(&p[SE_MIL + 1], t);
		if (HV_data.RMS >= LOG_HV_OK)
			setOnce(&p[SE_MIL + 2], t);
	}
	if (sysDis.PWMflag)
		setOnce(&p[SE_MIL + 3], t);
	if (pwmMs >= 1000)
		setOnce(&p[SE_MIL + 4], t);
	/* duong HV/Vbat sau khi bat PP (lan dau) */
	for (i = 0; i < 6; i++)
		if ((ppMs == ppCurveMs[i]) && (p[SE_HV + i] == 0xFF)) {
			p[SE_HV + i] = hvByte();
			p[SE_VB + i] = logVbCode(Vbat_data.RMS);
		}
	/* thong ke */
	if (sysDis.errCode != 0)
		sessErr = sysDis.errCode;
	if (Vbat_data.RMS < sessVbMin)
		sessVbMin = Vbat_data.RMS;
	if (pwmMs > 200) {
		if ((out_curr_data.RMS > 50) && (sinceCut > 200) && (HV_data.RMS < sessHvMin))
			sessHvMin = HV_data.RMS;
		if (out_curr_data.RMS > sessRmsMax)
			sessRmsMax = out_curr_data.RMS;
	}
	if ((ppMs > 200) && (HV_data.RMS > sessHvMax))
		sessHvMax = HV_data.RMS;
	if (logCycIdx != bCyc) {		/* so lieu binh: moi cua so RMS 20ms */
		bCyc = logCycIdx;
		battWin();
	}
}

/* AQ yeu: bi cat 0x03 (xa: Vbat < vbatMIN 1s; tu xa: longRMS < AUTO_DIS_VMIN_LOAD) khi phien dang mo.
 * Phien bat dau tu float, moi xa < BATT_WEAK_AS A.s AC, dong luc cat <= BATT_CUT_IMAX (khong phai cua ket) -> co AQ yeu */
static void battCut(void) {
	if (!sessOpen || bCut)
		return;
	bCut = 1;
	bRes = BR_CUT_OK;
#if BATT_WEAK_AS
	if (bFloat && (bAs < BATT_WEAK_AS) && (out_curr_data.RMS <= BATT_CUT_IMAX)) {
		bRes = BR_WEAK;
		cnt[C_FLAG] |= LOG_F_WEAK;
		cntReq |= 2;
	}
#endif
}
/* so lieu binh, goi moi cua so RMS 20ms khi phien xa dang mo */
static void battWin(void) {
	uint8_t *p = sl[S_SESS].img;
	uint16_t r = out_curr_data.RMS;
	bAcc += r;						/* 0.01A x 20ms; 5000 = 1 A.s */
	if (bAcc >= 5000) {
		bAcc -= 5000;
		bAs++;
	}
#if BATT_WEAK_AS
	/* dat: da xa >= BATT_WEAK_AS ma chua bi cat, co motor chay (khong can binh day) -> xoa co AQ yeu (vd da thay binh) */
	if ((bAs >= BATT_WEAK_AS) && !bCut && bN && (bRes == 0xFF)) {
		bRes = BR_PASS;
		if (cnt[C_FLAG] & LOG_F_WEAK) {
			cnt[C_FLAG] &= (uint8_t) ~LOG_F_WEAK;
			cntReq |= 2;
		}
	}
#endif
	if (r < RELAY_IDLE_CURR) {
		if (bRunW) {				/* vua het lan chay: dem nghi lai tu dau */
			bRunW = 0;
			bIdleW = 0;
		}
		bVend = vbNow();			/* cua so tai nho cuoi cung = Vtruoc cua lan chay sau */
		if (bIdleW != 0xFFFF)
			bIdleW++;
		return;
	}
	if (bRunW == 0) {
		bVsum = 0;
		bIsum = 0;
	}
	if (bRunW != 0xFF)
		bRunW++;
	if (bRunW > RUN_CAP_W - RUN_AVG_W) {	/* <= 25 x 254: khong tran */
		bVsum += vbNow();
		bIsum += sat8(r >> 1);
	}
	if (bRunW != RUN_CAP_W)			/* lan chay = Iac >= RELAY_IDLE_CURR (0.5A) lien tuc 0.9s (thong nhat voi anh) */
		return;
	bLast[0] = bVend;
	bLast[1] = (uint8_t) (bVsum / RUN_AVG_W);
	bLast[2] = (uint8_t) (bIsum / RUN_AVG_W);	/* 0.02A */
	bLast[3] = (uint8_t) (bIdleW >> 8);	/* nghi, don vi 256 cua so (5.1s) */
	bLast[4] = sat8((uint16_t) (bootMin - sessMin0));
	put16(&bLast[5], bAs);
	bN++;
	if ((p[SE_RUN1] == 0xFF) && (bLast[4] >= 2))
		memcpy(&p[SE_RUN1], bLast, 5);
}

/* ================================================================== dump / xoa */
#ifdef LOG_DUMP_P40
/* UART mem 1 day tren P40/TOOL0, 115200 8N1. Moc thoi gian = TCR00 (TAU0 kenh 0 dem lui 799..0 o fCLK 16 MHz,
 * chay suot tu luc khoi dong) -> 139 xung/bit, khong phu thuoc toc do lenh. Khoa ngat tung byte (~87us). */
#define P40_BIT		139u
#define P40_PER		800u	/* TDR00 + 1 */
static void __far p40Byte(uint8_t b) {
	uint16_t f = (uint16_t) (((uint16_t) b << 1) | 0x200u);	/* start 0, 8 bit LSB truoc, stop 1 */
	uint16_t ref, e;
	uint8_t n;
	DI();
	ref = TCR00;
	for (n = 10; n; n--) {
		P4_bit.no0 = (uint8_t) (f & 1u);
		f >>= 1;
		do {
			e = TCR00;
			e = (ref >= e) ? (uint16_t) (ref - e) : (uint16_t) (ref + P40_PER - e);
		} while (e < P40_BIT);
		ref = (ref >= P40_BIT) ? (uint16_t) (ref - P40_BIT) : (uint16_t) (ref + P40_PER - P40_BIT);
	}
	EI();
}

/* goi 1 lan khi cap nguon (R_MAIN_UserInit, sau logInit, truoc vong main): day lien "ULOG" + 4 KB, ~0.36s */
void __far logDumpBoot(void) {
	static const uint8_t hdr[8] = { 'U', 'L', 'O', 'G', (uint8_t) FIRMWARE_VER, (uint8_t) (FIRMWARE_VER >> 8), 0x00, 0x10 };
	uint16_t i;
	P4_bit.no0 = 1;
	PM4_bit.no0 = 0;
	for (i = 0; i < 8 + 4096; i++) {
		p40Byte((i < 8) ? hdr[i] : *DFP(i - 8));
		R_WDT_Restart();
	}
	PM4_bit.no0 = 1;
}
#endif

static void __near cmdTask(void) {
	uint8_t c = logCmd;
#ifdef LOG_DUMP_P40
	/* dump chi lam luc cap nguon (logDumpBoot); lenh F1 bo qua */
	if (c && !clearSt) {
		logCmd = 0;
		if (!sysDis.PWMflag && (c == LOG_CMD_CLEAR))
			clearSt = 1;
	}
#else
	static uint8_t hdrBuf[8] = { 'U', 'L', 'O', 'G', (uint8_t) FIRMWARE_VER, (uint8_t) (FIRMWARE_VER >> 8), 0x00, 0x10 };
	static uint16_t dumpMs = 0;
	/* doc / xoa duoc o moi trang thai khi PWM cau H khong chay: dump co 4096 ngat UART trong ~0.4s,
	 * khong de chen vao ngat ADC bao ve ngan mach luc cau H dang chay */
	if (c && !dumpSt && !clearSt) {
		logCmd = 0;
		if (!sysDis.PWMflag) {
			if (c == LOG_CMD_DUMP) {
				dumpSt = 1;
				dumpMs = 0;
			} else if (c == LOG_CMD_CLEAR)
				clearSt = 1;
		}
	}
	if (dumpSt && ((++dumpMs > 2000) || sysDis.PWMflag)) {	/* qua 2s / PWM sap chay: dung dump ngay */
		g_uart0_tx_count = 0;		/* ngat UART khong gui tiep */
		dumpSt = 0;
	}
	switch (dumpSt) {
	case 1:		/* cho flash ranh + UART gui xong khung truoc */
		if (fdlBusy || g_uart0_tx_count)
			dumpWait = 0;
		else if (++dumpWait >= 3) {
			R_UART0_Send(hdrBuf, 8);	/* "ULOG" + FIRMWARE_VER + 4096 */
			dumpSt = 2;
		}
		break;
	case 2:
		if (g_uart0_tx_count == 0) {
			R_UART0_Send(DFP(0), 4096);	/* doc thang data flash 0xF1000 */
			dumpSt = 3;
			dumpWait = 0;
		}
		break;
	case 3:
		if ((g_uart0_tx_count == 0) && (++dumpWait >= 3))
			dumpSt = 0;
		break;
	}
#endif
	/* xoa: bo slot, xoa 4 block lan luot, reset RAM, ghi ban bo dem so 0 */
	if (!clearSt || fdlBusy || erasePend)
		return;
	if (clearSt == 1) {
		memset(sl, 0, sizeof(sl));
		sessOpen = 0;
		burstOpen = 0;
	}
	if (clearSt <= 4) {
		erasePend = (uint8_t) (1 << (clearSt - 1));
		if (clearSt <= 3)
			blkSt[clearSt - 1] = BLK_ER_BLANK;
		else
			cntErasing = 1;
		clearSt++;
	} else {
		memset(cnt, 0, sizeof(cnt));
		nextPos = 0;
		evSeq = 0;
		lastShortRes = 0;
		logErr = 0;
		clearSt = 0;
		cntSave();
	}
}

/* ================================================================== goi tu r_main.c */
void __near logAutoDisEnd(uint8_t reason) {
	if (adReason == 0)
		adReason = reason;
	adPending = reason;
	if (reason == LOG_AD_SHORT)
		adShort = 1;
}
uint8_t logWarn(void) {
	return cnt[C_FLAG];
}
uint8_t __near logBusy(void) {
	return fdlBusy;
}
/* 1: bo dem con cho luu / dang ghi / dang xoa block -> SYS_STOP giu nguon MCU */
uint8_t __near logCntPend(void) {
	return (uint8_t) (logOn() && (cntReq | sl[S_CNT].st | cntErasing));	/* che do test: khong luu -> khong cho */
}
#ifndef LOG_DUMP_P40
uint8_t __near logDumping(void) {
	return dumpSt != 0;
}
#endif
uint8_t __near logStatus(void) {
	uint8_t s = 0;
	if (!logOn())
		s |= 0x01;
#ifdef LOG_DISABLE
	s |= 0x02;
#endif
	if (logErr)
		s |= 0x04;
#ifndef LOG_DUMP_P40
	if (dumpSt)
		s |= 0x08;
#endif
	if (clearSt)
		s |= 0x10;
	return s;
}

void __near logTask(void) {
	uint8_t st = (uint8_t) sysCom.state, on, b;
	uint16_t d;
	if (!startupDone) {
		if (st != SYS_STARTUP) {
			startupDone = 1;		/* da biet P1.0 (timeOfChargeState) */
			lastCut = logCutTotal;
			lastRej = logRejectTotal;
			/* chi LVD + co dau tat may = 5V tut sau khi tat bang nut: coi nhu bat nguon binh thuong */
			b = ((logResf == 0x01) && (logOffMark == LOG_OFF_MAGIC)) ? 0 : logResf;
			if (!(logResf & 0x01))
				logOffMark = 0;		/* POR: RAM rac */
			if (disResumeBoot)
				b |= LOG_RESF_RESUME;	/* reset luc dang xa, may da tu giu nguon va chay lai */
			if (logOn())
				bootEvent(b);
		}
		engine();
		return;
	}
	/* dau tat may: giu qua cac lan reset LVD khi 5V dang tut (may chi chay toi STARTUP/INIT roi chet tiep),
	 * xoa khi may chay that (nap / xa ...) de sut nguon that sau do van ghi */
	if (st == SYS_OFF)
		logOffMark = LOG_OFF_MAGIC;
	else if (st != SYS_INIT)
		logOffMark = 0;
	on = logOn();
	/* bo dem thoi gian */
	if (++msRun >= 60000) {
		msRun = 0;
		bootMin++;
		if (on) {
			cInc24(C_RUN);
			if (++minSave >= CNT_SAVE_MIN)
				cntReq |= 1;
		}
	}
	if (isDis(st)) {
		if (++msDis >= 60000) {
			msDis = 0;
			if (on)
				cInc24(C_DIS);
		}
		if (sysDis.PWMflag && (pwmMs < 65535))
			pwmMs++;
		if ((pwmMs == INV_OK_PWM_MS) && (cnt[C_FLAG] & LOG_F_INV) && on) {
			cnt[C_FLAG] &= (uint8_t) ~LOG_F_INV;	/* inverter chay lien tuc 60s khong loi */
			cntReq |= 2;
		}
	}
	if (!sysDis.PWMflag)
		pwmMs = 0;
	if ((uint8_t) sysDis.relayFlag != prevRelay) {
		prevRelay = (uint8_t) sysDis.relayFlag;
		relayMs = 0;
	} else if (relayMs < 65535)
		relayMs++;
	if (sysDis.PPflag) {
		if ((ppMs == 0) && on)
			cAdd16(C_PP, 1);
		if (ppMs < 65535)
			ppMs++;
		if (++ppMs1000 >= 1000) {
			ppMs1000 = 0;
			ppSec++;
		}
	} else {
		ppMs = 0;
		ppSec = 0;
		ppMs1000 = 0;
	}
	d = (uint16_t) (logCutTotal - lastCut);
	if (d) {
		lastCut += d;
		sinceCut = 0;
		if (on)
			cAdd16(C_BRIDGE, d);
	} else if (sinceCut < 65535)
		sinceCut++;
	d = (uint16_t) (logRejectTotal - lastRej);
	if (d) {
		lastRej += d;
		if (on)
			cAdd16(C_REJ, d);
	}
	if (++tick10 >= 10) {			/* vong 10ms cho ban ghi PP */
		tick10 = 0;
		b = (uint8_t) (ring10Idx * 3);
		ring10[b] = hvByte();
		ring10[b + 1] = logVbCode(Vbat_data.RMS);
		ring10[b + 2] = (out_curr_data.RMS >= 1020) ? 255 : (uint8_t) (out_curr_data.RMS >> 2);
		if (++ring10Idx >= 15)
			ring10Idx = 0;
	}
	/* ngan mach */
	if (logCap == 2) {
		if (on)
			takeCapture();
		logCap = 0;
	}
	if (burstOpen) {
		if (burstMs < 65535)
			burstMs++;
		if (!on)
			burstOpen = 0;
		else if (logCap == 0) {		/* khong ket thuc giua luc ISR dang chup */
			if ((st == SYS_DIS_ERR) && (sysDis.errCode == 4))
				burstEnd((sysDis.errCnt >= 4) ? LOG_SR_STOP : LOG_SR_LATCH);
			else if ((st == SYS_CHARGE_ERR) && (sysCharg.errCode == 4))
				burstEnd(LOG_SR_CHARGE);
			else if (adShort)
				burstEnd(LOG_SR_AUTODIS);
			else if (sinceCut >= BURST_QUIET_MS)
				burstEnd(((st == SYS_DIS) || (st == SYS_AUTO_DIS)) ? LOG_SR_RECOVER : LOG_SR_OTHER);
		}
	}
	adShort = 0;
	if (on) {
		/* loi khac + PP: theo chuyen trang thai */
		if (st != prevState) {
			if (st == SYS_DIS_ERR) {
				switch (sysDis.errCode) {
				case 1:
					faultEvent(1, prevState, C_OV01);
					break;
				case 3:
					battCut();
					faultEvent(3, prevState, C_UV03);
					break;
				case 5:
					ppEvent(prevState);
					break;
				case 6:
					faultEvent(6, prevState, C_TO06);
					break;
				}
			} else if ((st == SYS_CHARGE_ERR) && (sysCharg.errCode == 1))
				faultEvent(0x81, prevState, C_OVG);
		}
		/* tu xa ket thuc vi loi */
		if (adPending == LOG_AD_PP)
			ppEvent(SYS_AUTO_DIS);
		else if (adPending == LOG_AD_OVERLOAD)
			faultEvent(1, SYS_AUTO_DIS, C_OV01);
		else if (adPending == LOG_AD_VMIN) {
			battCut();
			faultEvent(3, SYS_AUTO_DIS, C_UV03);
		}
		/* phan xu sau khi tu xa chot ngan mach: luoi cung loi (ngan mach / qua tai) -> loi o tai; mat luoi -> bo;
		 * relay hut luoi INV_GRID_CHECK_MS khong loi -> cau H hong */
		if (invPend) {
			if ((st == SYS_CHARGE_ERR) || isDis(st))
				invPend = 0;
			else if ((st == SYS_CHARGE) && sysDis.relayFlag && (++invPendMs >= INV_GRID_CHECK_MS)) {
				invPend = 0;
				cnt[C_FLAG] |= LOG_F_INV;
				cntReq |= 2;
			}
		}
		if ((cntReq & 2) || (cntReq && ((minSave >= CNT_GAP_MIN) || (st == SYS_STOP))))
			cntSave();
		/* xoa san block su kien luc ranh (dang nap on dinh, co luoi) */
		if (!erasePend && !fdlBusy && (st == SYS_CHARGE) && (sysCom.cnt > 3000))
			for (b = 0; b < 3; b++)
				if ((blkSt[b] == BLK_NEED) && !slotInBlk(b)) {
					blkSt[b] = BLK_ER_BLANK;
					erasePend = (uint8_t) (1 << b);
					break;
				}
	}
	sessTask(st, on);				/* phien dang mo van dong binh thuong khi vua vao che do test */
	adPending = 0;
	prevState = st;
	cmdTask();
	engine();
}
