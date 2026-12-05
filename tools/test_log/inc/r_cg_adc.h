#ifndef ADC_H
#define ADC_H
#include "r_cg_macrodriver.h"
typedef struct { uint8_t channel; uint16_t counter; uint32_t sum; uint16_t ADC; uint16_t RMS; uint32_t longSum; uint16_t longRMS; } analogData_t;
typedef struct { uint8_t battMinCalState; uint32_t noLoadCnt; uint16_t currentRMSold; } battMin_t;
extern const uint8_t overRMScntMAX[8];
#endif
