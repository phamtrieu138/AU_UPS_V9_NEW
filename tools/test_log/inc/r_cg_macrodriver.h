/* shim PC cho test r_log.c */
#ifndef MACRODRIVER_H
#define MACRODRIVER_H
#include <stdint.h>
#define __near
#define __far
#define NOP() ((void)0)
#define DI() ((void)0)
#define EI() ((void)0)
typedef unsigned short MD_STATUS;
#define MD_OK 0
/* RAM parity (logNoinitCheck): PC khong co parity, RPEF luon 0 */
static volatile uint8_t RPECTL;
#define RPEF (RPECTL & 1)
/* dump P40 (logDumpBoot): sim khong goi, chi can bien dich duoc */
static struct { uint8_t no0; } P4_bit, PM4_bit;
static volatile uint16_t TCR00;
#endif
