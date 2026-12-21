/*
For general Scribus (>=1.3.2) copyright and licensing information please refer
to the COPYING file provided with the program. Following this notice may exist
a copyright and/or license notice that predates the release of Scribus 1.3.2
for which a new license (GPL+exception) is in place.
*/
#ifndef UTIL_SYSTEM_H
#define UTIL_SYSTEM_H

#include <QtGlobal>
#include "scribusapi.h"

/*! \brief Size of the installed physical memory in bytes, 0 if it cannot be determined */
qint64 SCRIBUS_API physicalMemorySize();

/*! \brief Physical memory in bytes that can be used right now without swapping, -1 if it cannot be determined.
 * On Linux this also takes the memory limit of the process' cgroup into account, e.g. in containers */
qint64 SCRIBUS_API availableMemorySize();

#endif
/*
For general Scribus (>=1.3.2) copyright and licensing information please refer
to the COPYING file provided with the program. Following this notice may exist
a copyright and/or license notice that predates the release of Scribus 1.3.2
for which a new license (GPL+exception) is in place.
*/
#ifndef UTIL_SYSTEM_H
#define UTIL_SYSTEM_H

#include <QtGlobal>
#include "scribusapi.h"

/*! \brief Size of the installed physical memory in bytes, 0 if it cannot be determined */
qint64 SCRIBUS_API physicalMemorySize();

#endif
