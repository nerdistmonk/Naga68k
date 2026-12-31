/*
 *  printer.cpp - connects the Mac's serial ports to basilisk68k's FileWriter
 */

#include "printer.h"
#include "filewriter.h"

#include <stdio.h>
#include <stdlib.h>

#define NUM_PORTS 2

static FileWriter *writers[NUM_PORTS];
static int idle_seconds[NUM_PORTS];
static std::string replies[NUM_PORTS];	/* not yet read by the Mac */

const char *filewriter_default_dir(void)
{
	static std::string path;
	const char *home = getenv("HOME");
	if (!home)
		return NULL;
	path = std::string(home) + "/MacOS Printouts";
	return path.c_str();
}

void Printer_Connect(int port, const char *dir)
{
	writers[port] = FileWriterNew(dir, true);
	if (!writers[port])
		fprintf(stderr, "Cannot start FileWriter\n");
}

void Printer_Transmit(int port, unsigned char b)
{
	if (!writers[port])
		return;
	idle_seconds[port] = 0;
	std::string reply;
	FileWriterPut(writers[port], b, reply);
	replies[port] += reply;
}

int Printer_Receive(int port)
{
	if (replies[port].empty())
		return -1;
	unsigned char b = replies[port][0];
	replies[port].erase(0, 1);
	return b;
}

void Printer_EachSecond(void)
{
	for (int port = 0; port < NUM_PORTS; port++)
		if (writers[port])
			FileWriterIdle(writers[port], ++idle_seconds[port]);
}

void Printer_Close(void)
{
	for (int port = 0; port < NUM_PORTS; port++) {
		if (writers[port])
			FileWriterDelete(writers[port]);
		writers[port] = NULL;
		replies[port].clear();
	}
}
