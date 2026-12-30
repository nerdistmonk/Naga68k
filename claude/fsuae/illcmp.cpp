/* Compares Naga68k's decoder (on stdin) with FS-UAE's table for a 68020. */
#include "sysconfig.h"
#include "sysdeps.h"
#include "readcpu.h"
#include <stdio.h>
#include <map>
#include <string>

int main(void)
{
	std::map<std::string, std::pair<int, std::string>> out;
	init_table68k();
	for (int op = 0; op < 65536; op++) {
		int naga, cls;
		if (scanf("%d %d", &naga, &cls) != 2) return 1;
		if ((op >> 12) == 0xA || (op >> 12) == 0xF) continue;
		bool uae = table68k[op].mnemo != i_ILLG && table68k[op].clev <= 2;
		if (op == 0x4AFC) uae = false;
		if ((bool)naga == uae) continue;
		std::string name;
		for (struct mnemolookup *l = lookuptab; ; l++)
			if (l->mnemo == table68k[op].mnemo) { name = (const char *)l->name; break; }
		char key[64], one[8];
		snprintf(key, sizeof key, "%s line %X %s", naga ? "Naga accepts, FS-UAE rejects:" : "Naga rejects, FS-UAE accepts:", op >> 12, uae ? name.c_str() : "");
		snprintf(one, sizeof one, " %04x", op);
		auto &e = out[key];
		if (e.first++ < 12) e.second += one;
	}
	for (auto &e : out) printf("%s %d:%s\n", e.first.c_str(), e.second.first, e.second.second.c_str());
}
