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
#endif
