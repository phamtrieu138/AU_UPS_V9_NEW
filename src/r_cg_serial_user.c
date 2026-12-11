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
* File Name    : r_cg_serial_user.c
* Version      : CodeGenerator for RL78/G14 V2.05.09.01 [28 Apr 2025]
* Device(s)    : R5F104AA
* Tool-Chain   : CCRL
* Description  : This file implements device driver for Serial module.
* Creation Date: 6/2/2026
***********************************************************************************************************************/

/***********************************************************************************************************************
Includes
***********************************************************************************************************************/
#include "r_cg_macrodriver.h"
#include "r_cg_serial.h"
/* Start user code for include. Do not edit comment generated here */
#include "r_cg_adc.h"
#include "r_log.h"
/* End user code. Do not edit comment generated here */
#include "r_cg_userdefine.h"

/***********************************************************************************************************************
Pragma directive
***********************************************************************************************************************/
#pragma interrupt r_uart0_interrupt_send(vect=INTST0)
#pragma interrupt r_uart0_interrupt_receive(vect=INTSR0)
/* Start user code for pragma. Do not edit comment generated here */
/* End user code. Do not edit comment generated here */

/***********************************************************************************************************************
Global variables and functions
***********************************************************************************************************************/
extern volatile uint8_t * gp_uart0_tx_address;         /* uart0 send buffer address */
extern volatile uint16_t  g_uart0_tx_count;            /* uart0 send data number */
extern volatile uint8_t * gp_uart0_rx_address;         /* uart0 receive buffer address */
extern volatile uint16_t  g_uart0_rx_count;            /* uart0 receive data number */
extern volatile uint16_t  g_uart0_rx_length;           /* uart0 receive data length */
/* Start user code for global. Do not edit comment generated here */
uint8_t uartBlockReadFlag = 4;
uint8_t dataOut[16];
uint8_t dataReadOut[10][4];
uint8_t receiveArray[8];
uint8_t RXdataReceiver;
extern uint8_t timeOfChargeState;
#ifdef TEMP_TEST_OVERRIDE
extern volatile int8_t tempTestC;
extern volatile uint8_t tempTestValid;
#endif
#ifdef TEST_RELAY
extern volatile uint8_t testFakeLine, testAutoDisNow;
#endif
#ifdef TEST_WDT_RESET
extern volatile uint8_t testWdtHang;
#endif
#ifdef TEST_FORCE_FLOAT
extern volatile uint8_t testForceState;
extern volatile uint8_t testKpDiv, testKiDiv, testPIreset;
#endif
/* End user code. Do not edit comment generated here */

/***********************************************************************************************************************
* Function Name: r_uart0_interrupt_receive
* Description  : This function is INTSR0 interrupt service routine.
* Arguments    : None
* Return Value : None
***********************************************************************************************************************/
static void __near r_uart0_interrupt_receive(void)
{
    volatile uint8_t rx_data;
    volatile uint8_t err_type;
    
    err_type = (uint8_t)(SSR01 & 0x0007U);
    SIR01 = (uint16_t)err_type;
    rx_data = RXD0;

    if (g_uart0_rx_length > g_uart0_rx_count)
    {
        *gp_uart0_rx_address = rx_data;
        gp_uart0_rx_address++;
        g_uart0_rx_count++;

        if (g_uart0_rx_length == g_uart0_rx_count)
        {
            r_uart0_callback_receiveend();
        }
    }
}

/***********************************************************************************************************************
* Function Name: r_uart0_interrupt_send
* Description  : This function is INTST0 interrupt service routine.
* Arguments    : None
* Return Value : None
***********************************************************************************************************************/
static void __near r_uart0_interrupt_send(void)
{
    if (g_uart0_tx_count > 0U)
    {
        TXD0 = *gp_uart0_tx_address;
        gp_uart0_tx_address++;
        g_uart0_tx_count--;
    }
}

/***********************************************************************************************************************
* Function Name: r_uart0_callback_receiveend
* Description  : This function is a callback function when UART0 finishes reception.
* Arguments    : None
* Return Value : None
***********************************************************************************************************************/
static void r_uart0_callback_receiveend(void)
{
    /* Start user code. Do not edit comment generated here */
	uartReceiveHandle(RXdataReceiver);
	R_UART0_Receive(&RXdataReceiver, 1);
	/* End user code. Do not edit comment generated here */
}

/* Start user code for adding. Do not edit comment generated here */
void uartReceiveHandle(uint8_t dataIn) {
	uint8_t inputData = dataIn;
	static uint8_t uartState = 0;
	switch (uartState) {
	case 0:
		if (inputData == 0xAA)
			uartState++;
		break;
	case 1:
		if (inputData == 0xBB)
			uartState++;
		else
			uartState = 0;
		break;
	case 2:
		if (inputData == 0xCC)
			uartState++;
		else
			uartState = 0;
		break;
	case 3:
		if (inputData == 0xDD)
			uartState++;
		else
			uartState = 0;
		break;
	case 4:
		if (inputData == 0xEE) {
			timeOfChargeState = 0;
		}
#ifndef LOG_DUMP_P40
		else if (inputData == 0xF1) {	//AA BB CC DD F1: dump 4 KB log data flash
			logCmd = LOG_CMD_DUMP;
		}
#endif
		else if (inputData == 0xF2) {	//AA BB CC DD F2 5A: xoa toan bo log
			uartState = 10;
			break;
		}
#ifdef TEMP_TEST_OVERRIDE
		else if (inputData == 0xE1) {	//AA BB CC DD E1 <T>: gia lap nhiet do (do C, int8)
			uartState = 5;
			break;
		}
#endif
#ifdef TEST_FORCE_FLOAT
		else if (inputData == 0xE2) {	//AA BB CC DD E2 <n>: ep chargeState (test)
			uartState = 6;
			break;
		} else if (inputData == 0xE3) {	//AA BB CC DD E3 <n>: Kp = 1/n (test)
			uartState = 7;
			break;
		} else if (inputData == 0xE4) {	//AA BB CC DD E4 <n>: Ki = 1/n moi 100ms (test)
			uartState = 8;
			break;
		}
#endif
#ifdef TEST_RELAY
		else if (inputData == 0xE5) {	//AA BB CC DD E5 <n>: n = 1 gia mat luoi, 0 bo (test bao ve relay)
			uartState = 11;
			break;
		} else if (inputData == 0xE6) {	//AA BB CC DD E6 <x>: ep tu xa (test bao ve relay)
			uartState = 12;
			break;
		}
#endif
#ifdef TEST_WDT_RESET
		else if (inputData == 0xE7) {	//AA BB CC DD E7: treo main -> reset WDT (test giu nguon khi reset luc xa)
			testWdtHang = 1;
		}
#endif
		uartState = 0;
		break;
#ifdef TEST_RELAY
	case 11:
		testFakeLine = inputData ? 1 : 0;
		uartState = 0;
		break;
	case 12:
		testAutoDisNow = 1;
		uartState = 0;
		break;
#endif
#ifdef TEMP_TEST_OVERRIDE
	case 5:
		tempTestC = (int8_t) inputData;
		tempTestValid = 1;
		uartState = 0;
		break;
#endif
#ifdef TEST_FORCE_FLOAT
	case 6:
		testForceState = inputData;
		uartState = 0;
		break;
	case 7:
		if (inputData)
			testKpDiv = inputData;
		testPIreset = 1;
		uartState = 0;
		break;
	case 8:
		if (inputData)
			testKiDiv = inputData;
		testPIreset = 1;
		uartState = 0;
		break;
#endif
	case 10:
		if (inputData == 0x5A)
			logCmd = LOG_CMD_CLEAR;
		uartState = 0;
		break;
	default:
		uartState = 0;
		break;
	}
}
/***********************************************************************************************************************
 * Function Name: checkSumCalcu
 * Description  : This function calculate check sum of data in array with length.
 * Arguments    :
 1.arr: pointer to array to calcu checksum
 2.length: num of bytes to calcu checksum
 * Return Value : checksum of bytes
 ***********************************************************************************************************************/
uint8_t checkSumCalcu(uint8_t *arr, uint16_t length) {
	uint8_t *ptr;
	uint8_t checkSum = 0;
	uint16_t i = 0;
	ptr = arr;
	for (i = 0; i < length; i++) {
		checkSum ^= (*ptr);
		ptr++;
	}
	return checkSum;
}
/* End user code. Do not edit comment generated here */
