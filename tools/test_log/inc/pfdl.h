#ifndef PFDL_H
#define PFDL_H
#include <stdint.h>
typedef uint8_t pfdl_u08; typedef uint16_t pfdl_u16;
typedef enum { PFDL_CMD_READ_BYTES=0, PFDL_CMD_IVERIFY_BYTES=6, PFDL_CMD_BLANKCHECK_BYTES=8, PFDL_CMD_WRITE_BYTES=4, PFDL_CMD_ERASE_BLOCK=3 } pfdl_command_t;
typedef enum { PFDL_IDLE=0x30, PFDL_OK=0, PFDL_BUSY=0xFF, PFDL_ERR_PROTECTION=0x10, PFDL_ERR_ERASE=0x1A, PFDL_ERR_MARGIN=0x1B, PFDL_ERR_WRITE=0x1C, PFDL_ERR_PARAMETER=5 } pfdl_status_t;
typedef struct { pfdl_u16 index_u16; pfdl_u08 *data_pu08; pfdl_u16 bytecount_u16; pfdl_command_t command_enu; } pfdl_request_t;
typedef struct { pfdl_u08 fx_MHz_u08; pfdl_u08 wide_voltage_mode_u08; } pfdl_descriptor_t;
pfdl_status_t PFDL_Open(pfdl_descriptor_t *d); void PFDL_Close(void);
pfdl_status_t PFDL_Execute(pfdl_request_t *r); pfdl_status_t PFDL_Handler(void);
#endif
