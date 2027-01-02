/*
 *  printer.cpp - connects the Mac's serial ports to basilisk68k's FileWriter
 */

#include "printer.h"
#include "filewriter.h"

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>

#define NUM_PORTS 2

static FileWriter *writers[NUM_PORTS];
static int idle_seconds[NUM_PORTS];
static std::string replies[NUM_PORTS];	/* not yet read by the Mac */
static std::string dirs[NUM_PORTS];
static std::string destinations[NUM_PORTS];	/* CUPS printer, "" default */
static bool to_cups[NUM_PORTS];
static bool job_started[NUM_PORTS];
static bool dtr[NUM_PORTS];
static std::thread sender;	/* so that lp doesn't stall the Mac */

/* Prints one page with lp, as basilisk68k does; true if lp accepted it */
static bool cups_lp(const std::string &printer, const std::string &page)
{
	std::vector<std::string> args;
	args.push_back("lp");
	if (!printer.empty()) {
		args.push_back("-d");
		args.push_back(printer);
	}
	args.push_back("-t");
	args.push_back("Naga68k");
	args.push_back("-o");
	args.push_back("fit-to-page");
	/* never read as an option */
	args.push_back(page[0] == '/' ? page : "./" + page);
	std::vector<char *> argv;
	for (std::string &a : args)
		argv.push_back(a.data());
	argv.push_back(NULL);

	posix_spawnattr_t attr;
	posix_spawn_file_actions_t actions;
	posix_spawnattr_init(&attr);
	posix_spawn_file_actions_init(&actions);
	sigset_t sigdef, sigmask;
	sigfillset(&sigdef);
	sigemptyset(&sigmask);
	posix_spawnattr_setsigdefault(&attr, &sigdef);
	posix_spawnattr_setsigmask(&attr, &sigmask);
	posix_spawnattr_setflags(&attr,
		POSIX_SPAWN_SETSIGDEF | POSIX_SPAWN_SETSIGMASK);
	posix_spawn_file_actions_addopen(&actions, 0, "/dev/null", O_RDONLY, 0);
#if defined(__GLIBC__)
#if __GLIBC_PREREQ(2, 34)
	posix_spawn_file_actions_addclosefrom_np(&actions, 3);
#endif
#endif
	pid_t pid;
	int err = posix_spawnp(&pid, "lp", &actions, &attr, argv.data(), environ);
	posix_spawn_file_actions_destroy(&actions);
	posix_spawnattr_destroy(&attr);
	if (err != 0) {
		fprintf(stderr, "Print to CUPS: cannot run lp (%s)\n", strerror(err));
		return false;
	}

	/* a stuck CUPS server must not keep the emulator from quitting */
	int status = 0;
	pid_t r = 0;
	for (int t = 0; t < 60000; t += 20) {
		r = waitpid(pid, &status, WNOHANG);
		if (r != 0 && !(r < 0 && errno == EINTR))
			break;
		usleep(20000);
	}
	if (r == 0) {
		kill(pid, SIGKILL);
		while (waitpid(pid, &status, 0) < 0 && errno == EINTR)
			;
		fprintf(stderr, "Print to CUPS: lp did not finish within a minute\n");
		return false;
	}
	return r == pid && WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

/* one lp job per page, as a job of several files can lose all but the first;
 * a page lp doesn't take stays in the FileWriter folder */
static void cups_print(const std::string &printer,
	const std::vector<std::string> &pages)
{
	for (const std::string &page : pages) {
		if (cups_lp(printer, page))
			unlink(page.c_str());
		else
			fprintf(stderr, "Print to CUPS failed; page kept as %s\n",
				page.c_str());
	}
}

/* frees the port's printer, sending its pages if it prints to CUPS */
static void finish(int port)
{
	std::vector<std::string> pages;
	FileWriterDelete(writers[port], to_cups[port] ? &pages : NULL);
	writers[port] = NULL;
	job_started[port] = false;
	if (pages.empty())
		return;
	/* each sender waits for the one before, keeping jobs in order */
	sender = std::thread([previous = std::move(sender),
		printer = destinations[port], pages]() mutable {
		if (previous.joinable())
			previous.join();
		cups_print(printer, pages);
	});
}

static void start(int port)
{
	writers[port] = FileWriterNew(dirs[port].c_str(), true, to_cups[port]);
	if (!writers[port])
		fprintf(stderr, "Cannot start FileWriter\n");
}

const char *filewriter_default_dir(void)
{
	static std::string path;
	const char *home = getenv("HOME");
	if (!home)
		return NULL;
	path = std::string(home) + "/MacOS Printouts";
	return path.c_str();
}

void Printer_Connect(int port, const char *dir, const char *cups_printer)
{
	dirs[port] = dir;
	to_cups[port] = cups_printer != NULL;
	destinations[port] = cups_printer ? cups_printer : "";
	start(port);
}

void Printer_SetDTR(int port, int on)
{
	bool dropped = dtr[port] && !on;
	dtr[port] = on;
	if (dropped && to_cups[port] && job_started[port]) {
		finish(port);
		start(port);
	}
}

void Printer_Transmit(int port, unsigned char b)
{
	if (!writers[port])
		return;
	idle_seconds[port] = 0;
	job_started[port] = true;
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
			finish(port);
		replies[port].clear();
	}
	if (sender.joinable())
		sender.join();
}
