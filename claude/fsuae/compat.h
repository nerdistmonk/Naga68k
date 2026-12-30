/* the generator uses wprintf with char strings, fine only on Windows */
#include <cwchar>
#include <cstdio>
#define wprintf printf
#include <sys/stat.h>
#define _wmkdir(d) mkdir(d, 0755)
