/*
 *  printer.h - what the Mac sends to its serial ports
 *
 *  Port 0 is the modem port, port 1 the printer port. A port set to
 *  FileWriter is an ImageWriter II that saves its pages as PNG files.
 *  Print to CUPS is the same printer, sending each job to a CUPS printer.
 */

#ifndef PRINTER_H
#define PRINTER_H

#ifdef __cplusplus
extern "C" {
#endif

/* connects FileWriter to a port; pages go in dir. With cups_printer
 * ("" for the default printer) they are sent to CUPS instead. */
void Printer_Connect(int port, const char *dir, const char *cups_printer);
void Printer_Transmit(int port, unsigned char b);
/* the port's DTR line; the Mac's printer driver drops it after each job */
void Printer_SetDTR(int port, int on);
/* the next byte the printer is sending back, or -1 */
int Printer_Receive(int port);
void Printer_EachSecond(void);	/* saves a page that has gone quiet */
void Printer_Close(void);	/* saves anything left */

#ifdef __cplusplus
}
#endif

#endif
