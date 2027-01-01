// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      trs80_serial.c
//      Purpose :   The RS-232 board, and the printer
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The serial port's UART is at $E8, on all of the models :
//
//              Read                                                    Written
//          0   The modem's lines : all there                           Reset it
//          1                                                           How fast : receiving in bits 0-3, sending in 4-7
//          2   7 a byte has come, 6 there is room for another          7 even parity, 6-5 bits, 3 no parity
//          3   It                                                      Send one
//
//      It is the board's UEXT connector, or a TCP port on the PC (-uart). The printer's output is added to a file.
//

#include <string.h>
#include "common_module.h"
#include "storage_module.h"
#include "trs80_module.h"

#ifdef RUNTIME
#define PRINTER_FILE    "/printer.txt"
#else
#define PRINTER_FILE    "/software/trs-80/printer.txt"                              // The rest of the card is for other things.
#endif
#define SAVE_FRAMES     (60)                                                        // After the last character
#define READY           (0x30)                                                      // Not busy, not out of paper, selected, nothing wrong

static uint8_t speed = 0x55,control = 0xEC,byte = 0;
static bool hasByte = false,isSending = false;
static uint8_t toSend = 0;

static void _Setup(void) {
    static const uint16_t rates[16] = { 50,75,110,134,150,300,600,1200,1800,2000,2400,3600,4800,7200,9600,19200 };
    static const uint8_t bits[4] = { 5,7,6,8 };
    static int was = -1;
    const int now = (speed << 8) | control;
    if (now == was) return;
    was = now;
    COMUartSetup(rates[speed & 15],bits[(control >> 5) & 3],(control & 8) ? 0 : (control & 0x80) ? 2 : 1);
}

static void _SetIRQ(void) { TRSSetIRQ(IRQ_RECEIVED,hasByte);TRSSetIRQ(IRQ_SENT,!isSending); }

void SERReset(void) { hasByte = isSending = false;_SetIRQ(); }

void SERUpdate(void) {
    if (isSending && COMUartWrite(toSend)) { isSending = false;_SetIRQ(); }
    if (hasByte) return;
    const int c = COMUartRead();
    if (c >= 0) { byte = c;hasByte = true;_SetIRQ(); }
}

uint8_t SERRead(int port) {
    if (port == 0) return 0x2F;                                                     // Low is on, but for ringing.
    if (port == 2) return (hasByte ? 0x80 : 0) | (isSending ? 0 : 0x40);
    if (port != 3) return 0xFF;
    hasByte = false;_SetIRQ();
    return byte;
}

void SERWrite(int port,uint8_t data) {
    if (port == 0) SERReset();
    if (port == 1) speed = data;
    if (port == 2) control = data;
    if (port == 1 || port == 2) _Setup();
    if (port == 3) { toSend = data;isSending = true;SERUpdate();_SetIRQ(); }
}

// *******************************************************************************************
//
//                                         The printer
//
// *******************************************************************************************

static uint8_t printed[4096];
static int count = 0,quiet = 0;

uint8_t PRNStatus(void) { return READY; }

void PRNSave(void) {
    if (count == 0) return;
    const int32_t h = STGIsAvailable() ? FSOpenMode(PRINTER_FILE,FSMODE_WRITE | FSMODE_APPEND) : -1;
    if (h < 0 || FSWrite(h,printed,count) != count) LOG("Can't write to %s",PRINTER_FILE);
    if (h >= 0) FSClose(h);
    count = 0;
}

void PRNWrite(uint8_t data) {
    if (count == sizeof(printed)) PRNSave();
    printed[count++] = (data == '\r') ? '\n' : data;
    quiet = 0;
}

void PRNUpdate(void) { if (count != 0 && ++quiet >= SAVE_FRAMES) PRNSave(); }
