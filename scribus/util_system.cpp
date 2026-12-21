/*
For general Scribus (>=1.3.2) copyright and licensing information please refer
to the COPYING file provided with the program. Following this notice may exist
a copyright and/or license notice that predates the release of Scribus 1.3.2
for which a new license (GPL+exception) is in place.
*/

#include "util_system.h"

#if defined(_WIN32)
#include <Windows.h>
#elif defined(Q_OS_MACOS)
#include <sys/types.h>
#include <sys/sysctl.h>
#elif defined(Q_OS_OS2)
#define INCL_DOSMISC
#include <os2.h>
#else
#include <unistd.h>
#endif

qint64 physicalMemorySize()
{
#if defined(_WIN32)
	MEMORYSTATUSEX status;
	status.dwLength = sizeof(status);
	if (GlobalMemoryStatusEx(&status))
		return static_cast<qint64>(status.ullTotalPhys);
#elif defined(Q_OS_MACOS)
	uint64_t memSize = 0;
	size_t length = sizeof(memSize);
	if (sysctlbyname("hw.memsize", &memSize, &length, nullptr, 0) == 0)
		return static_cast<qint64>(memSize);
#elif defined(Q_OS_OS2)
	ULONG totalPhysMem = 0;
	if (DosQuerySysInfo(QSV_TOTPHYSMEM, QSV_TOTPHYSMEM, &totalPhysMem, sizeof(totalPhysMem)) == 0)
		return static_cast<qint64>(totalPhysMem);
#elif defined(_SC_PHYS_PAGES) && defined(_SC_PAGESIZE)
	// Linux, FreeBSD, OpenBSD, NetBSD, Solaris/illumos and Haiku
	const long pages = sysconf(_SC_PHYS_PAGES);
	const long pageSize = sysconf(_SC_PAGESIZE);
	if (pages > 0 && pageSize > 0)
		return static_cast<qint64>(pages) * pageSize;
#endif
	return 0;
}
