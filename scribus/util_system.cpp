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
#include <mach/mach.h>
#elif defined(Q_OS_LINUX)
#include <unistd.h>
#include <QByteArray>
#include <QFile>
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

#if defined(Q_OS_LINUX)
// A value in kB from /proc/meminfo, -1 if not found
static qint64 procMemInfoKiB(const QByteArray& meminfo, const QByteArray& key)
{
	const int pos = meminfo.indexOf("\n" + key + ":");
	if (pos < 0)
		return -1;
	const int start = pos + key.length() + 2;
	const int end = meminfo.indexOf('\n', start);
	QByteArray value = meminfo.mid(start, end - start).trimmed();
	if (value.endsWith("kB"))
		value.chop(2);
	bool ok = false;
	const qint64 kiB = value.trimmed().toLongLong(&ok);
	return ok ? kiB : -1;
}

// Memory still free below the limit of the process' cgroup v2, -1 if there is no limit
static qint64 cgroupAvailableMemory()
{
	QFile cgroupFile("/proc/self/cgroup");
	if (!cgroupFile.open(QIODevice::ReadOnly))
		return -1;
	// cgroup v2 has a single "0::/path" line
	const QList<QByteArray> lines = cgroupFile.readAll().split('\n');
	for (const QByteArray& line : lines)
	{
		if (!line.startsWith("0::"))
			continue;
		const QByteArray dir = "/sys/fs/cgroup" + line.mid(3).trimmed();
		QFile maxFile(dir + "/memory.max");
		QFile currentFile(dir + "/memory.current");
		if (!maxFile.open(QIODevice::ReadOnly) || !currentFile.open(QIODevice::ReadOnly))
			return -1;
		bool maxOk = false;
		bool currentOk = false;
		const qint64 maxBytes = maxFile.readAll().trimmed().toLongLong(&maxOk);	// "max" when unlimited
		const qint64 currentBytes = currentFile.readAll().trimmed().toLongLong(&currentOk);
		if (!maxOk || !currentOk)
			return -1;
		return qMax<qint64>(0, maxBytes - currentBytes);
	}
	return -1;
}
#endif

qint64 availableMemorySize()
{
#if defined(_WIN32)
	MEMORYSTATUSEX status;
	status.dwLength = sizeof(status);
	if (GlobalMemoryStatusEx(&status))
		return static_cast<qint64>(status.ullAvailPhys);
#elif defined(Q_OS_MACOS)
	// Free, inactive and purgeable pages can be used without swapping
	vm_statistics64_data_t vmStats;
	mach_msg_type_number_t count = HOST_VM_INFO64_COUNT;
	vm_size_t pageSize = 0;
	if ((host_page_size(mach_host_self(), &pageSize) == KERN_SUCCESS) &&
		(host_statistics64(mach_host_self(), HOST_VM_INFO64, reinterpret_cast<host_info64_t>(&vmStats), &count) == KERN_SUCCESS))
	{
		const qint64 pages = static_cast<qint64>(vmStats.free_count) + vmStats.inactive_count + vmStats.purgeable_count;
		return pages * static_cast<qint64>(pageSize);
	}
#elif defined(Q_OS_LINUX)
	// MemAvailable includes the page cache that can be dropped, MemFree does not (Linux 3.14 and later)
	qint64 available = -1;
	QFile meminfoFile("/proc/meminfo");
	if (meminfoFile.open(QIODevice::ReadOnly))
	{
		const QByteArray meminfo = "\n" + meminfoFile.readAll();
		const qint64 availableKiB = procMemInfoKiB(meminfo, "MemAvailable");
		if (availableKiB >= 0)
			available = availableKiB * 1024;
	}
	const qint64 cgroupAvailable = cgroupAvailableMemory();
	if (cgroupAvailable >= 0)
		available = (available >= 0) ? qMin(available, cgroupAvailable) : cgroupAvailable;
	return available;
#elif defined(Q_OS_OS2)
	ULONG availMem = 0;
	if (DosQuerySysInfo(QSV_TOTAVAILMEM, QSV_TOTAVAILMEM, &availMem, sizeof(availMem)) == 0)
		return static_cast<qint64>(availMem);
#elif defined(_SC_AVPHYS_PAGES) && defined(_SC_PAGESIZE)
	// BSDs, Solaris/illumos and Haiku: free pages only, so this errs on the low side
	const long pages = sysconf(_SC_AVPHYS_PAGES);
	const long pageSize = sysconf(_SC_PAGESIZE);
	if (pages > 0 && pageSize > 0)
		return static_cast<qint64>(pages) * pageSize;
#endif
	return -1;
}
