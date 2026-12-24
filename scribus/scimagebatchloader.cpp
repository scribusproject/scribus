/*
For general Scribus (>=1.3.2) copyright and licensing information please refer
to the COPYING file provided with the program. Following this notice may exist
a copyright and/or license notice that predates the release of Scribus 1.3.2
for which a new license (GPL+exception) is in place.
*/

#include <QFileInfo>
#include <QImageReader>
#include <QSemaphore>
#include <QStringList>
#include <QThread>
#include <QThreadPool>
#include <QtConcurrent/QtConcurrentMap>

#include "scimagebatchloader.h"

#include "documentlogmanager.h"
#include "prefsmanager.h"
#include "scribusdoc.h"
#include "scimagecachemanager.h"
#include "util_formats.h"
#include "util_system.h"

bool ScImageBatchLoader::canLoadInParallel(const PageItem* item, const QString& filename)
{
	if (!item->isImageFrame() || item->isLatexFrame() || item->isOSGFrame())
		return false;
	if (filename.isEmpty())
		return false;
	// The image cache is not safe to use from several threads
	if (ScImageCacheManager::instance().enabled())
		return false;
	// Layer requests are kept in the frame's own image, the worker starts from a fresh one
	if (item->pixm.imgInfo.isRequest || !item->pixm.imgInfo.RequestProps.isEmpty())
		return false;
	return isParallelSafeFormat(filename);
}

bool ScImageBatchLoader::isParallelSafeFormat(const QString& path)
{
	// Raster formats whose loaders can safely run on worker threads
	static const QStringList parallelSafeFormats = { "jpg", "jpeg", "png", "tif", "tiff", "bmp", "webp", "gif" };

	// The file content decides when it disagrees with the extension, as in ScImage::loadPicture()
	QString ext = QFileInfo(path).suffix().toLower();
	QString detected = getImageType(path);
	if (ext.isEmpty() || (!detected.isEmpty() && detected != ext))
		ext = detected;
	return parallelSafeFormats.contains(ext);
}

int ScImageBatchLoader::add(PageItem* item, const QString& filename)
{
	Entry entry;
	entry.item = item;
	entry.filename = filename;
	estimateMemory(entry);
	m_entries.append(std::move(entry));
	return m_entries.count() - 1;
}

void ScImageBatchLoader::clear()
{
	m_entries.clear();
	m_decodedCount = 0;
	m_loadStarted = false;
}

void ScImageBatchLoader::load()
{
	m_decodedCount = 0;
	m_loadStarted = true;
	m_lowestLimitMiB = 0;
	m_lowestAvailableMiB = 0;
	m_peakDecodes.storeRelaxed(0);
	loadNextChunk();
}

// Decodes the entries from m_decodedCount on, as many as fit in half of the memory limit
// once decoded, at least one. The other half limits the images being decoded at the same time
void ScImageBatchLoader::loadNextChunk()
{
	if (m_decodedCount >= m_entries.count())
		return;

	const PrefsManager& prefsManager = PrefsManager::instance();
	const ImageLoadingPrefs& loadingPrefs = prefsManager.appPrefs.imageLoadingPrefs;

	// With dynamic memory sizing, never plan for more than half of the memory that is free
	// right now, so that loading slows down instead of running out of memory when other
	// applications or the document already use most of it. Checked for each chunk, after
	// the previous one was placed
	const int configuredLimitMiB = effectiveMemoryLimitMiB();
	int limitMiB = configuredLimitMiB;
	const qint64 availableBytes = loadingPrefs.dynamicMemory ? availableMemorySize() : -1;
	if (availableBytes >= 0)
		limitMiB = static_cast<int>(qMin<qint64>(limitMiB, qMax<qint64>(2, availableBytes / 2 / 1048576)));
	m_configuredLimitMiB = configuredLimitMiB;
	if ((limitMiB < configuredLimitMiB) && ((m_lowestLimitMiB == 0) || (limitMiB < m_lowestLimitMiB)))
	{
		m_lowestLimitMiB = limitMiB;
		m_lowestAvailableMiB = static_cast<int>(availableBytes / 1048576);
	}
	const int decodeLimitMiB = qMax(1, limitMiB / 2);
	const int retainedLimitMiB = qMax(1, limitMiB - decodeLimitMiB);

	const int first = m_decodedCount;
	int last = first;
	qint64 retainedMiB = 0;
	while (last < m_entries.count())
	{
		const int entryMiB = m_entries.at(last).retainedMiB;
		if ((last > first) && (retainedMiB + entryMiB > retainedLimitMiB))
			break;
		retainedMiB += entryMiB;
		++last;
	}

	// Own pool, so that the thread limit does not affect other users of the global pool
	QThreadPool pool;
	m_threadCount = (loadingPrefs.maxThreads > 0) ? loadingPrefs.maxThreads : QThread::idealThreadCount();
	pool.setMaxThreadCount(m_threadCount);
	QSemaphore memoryBudget(decodeLimitMiB);

	const int gsRes = prefsManager.gsResolution();
	for (int i = first; i < last; ++i)
	{
		Entry& entry = m_entries[i];
		entry.loader = this;
		entry.gsResolution = gsRes;
		entry.decodeLimitMiB = decodeLimitMiB;
		entry.memoryBudget = &memoryBudget;
	}
	QtConcurrent::blockingMap(&pool, m_entries.begin() + first, m_entries.begin() + last, &Entry::preload);
	for (int i = first; i < last; ++i)
		m_entries[i].memoryBudget = nullptr;
	m_decodedCount = last;

	if (m_decodedCount == m_entries.count())
		logReducedMemoryLimit();
}

// Runs on worker threads, keeps track of the most images decoded at the same time
void ScImageBatchLoader::decodeStarted()
{
	const int active = m_activeDecodes.fetchAndAddRelaxed(1) + 1;
	int peak = m_peakDecodes.loadRelaxed();
	while ((active > peak) && !m_peakDecodes.testAndSetRelaxed(peak, active))
		peak = m_peakDecodes.loadRelaxed();
}

void ScImageBatchLoader::decodeFinished()
{
	m_activeDecodes.fetchAndSubRelaxed(1);
}

// Notes in the document log when the memory limit was lowered to suit the available memory. This is normal
// when other applications are running, so it is only a warning when less than half of the limit was left
void ScImageBatchLoader::logReducedMemoryLimit() const
{
	if ((m_lowestLimitMiB == 0) || m_entries.isEmpty())
		return;
	ScribusDoc* doc = m_entries.first().item->doc();
	if (!doc)
		return;
	const int peakDecodes = m_peakDecodes.loadRelaxed();
	DocumentLogLevel level = DocumentLogLevel::Info;
	QString message;
	if (m_lowestLimitMiB < m_configuredLimitMiB / 2)
	{
		level = DocumentLogLevel::Warning;
		message = QObject::tr("Memory was low while loading %n image(s), so loading may have been slower than usual. "
							  "Closing other applications or documents can help.", nullptr, m_entries.count());
	}
	else
	{
		message = QObject::tr("Loading %n image(s) with a memory limit of %1 MiB, adjusted to suit the available memory.", nullptr, m_entries.count())
					.arg(m_lowestLimitMiB);
	}
	const qint64 installedBytes = physicalMemorySize();
	const QString details = QObject::tr("Installed memory: %1 MiB\nAvailable memory: %2 MiB\nConfigured memory limit: %3 MiB\n"
										"Adjusted memory limit: %4 MiB\nThreads: %5\nMost images decoded at the same time: %6\nImages: %7")
								.arg((installedBytes > 0) ? QString::number(installedBytes / 1048576) : QObject::tr("unknown"))
								.arg(m_lowestAvailableMiB).arg(m_configuredLimitMiB).arg(m_lowestLimitMiB)
								.arg(m_threadCount).arg(peakDecodes).arg(m_entries.count());
	DocumentLogManager::instance().addLog(doc->uuidString(), level, "Image Loader", message, details);
}

// The memory limit from the preferences, or the automatic limit
int ScImageBatchLoader::effectiveMemoryLimitMiB()
{
	const int prefsLimitMiB = PrefsManager::instance().appPrefs.imageLoadingPrefs.memoryLimitMiB;
	if (prefsLimitMiB > 0)
		return prefsLimitMiB;
	// The installed memory does not change, work it out once
	static const int automaticLimitMiB = automaticMemoryLimitMiB();
	return automaticLimitMiB;
}

// A quarter of the installed memory, at least 512 MiB, or 2 GiB if the installed memory is unknown
int ScImageBatchLoader::automaticMemoryLimitMiB()
{
	const qint64 totalBytes = physicalMemorySize();
	if (totalBytes <= 0)
		return 2048;
	const qint64 quarterMiB = totalBytes / 4 / (1024 * 1024);
	return static_cast<int>(qBound(qint64(512), quarterMiB, qint64(1000000)));
}

// Rough memory estimates from the image size in the file header:
// - while decoding: the full size image plus its color converted copy
// - until finish(): the full size image, or for preview resolutions a preview of at most
//   about 3 megapixels, see ScImage::applyLowResPreview()
// Images whose size cannot be read cheaply count as 100 MiB and 12 MiB
void ScImageBatchLoader::estimateMemory(Entry& entry)
{
	const bool fullResolution = (entry.item->pixm.imgInfo.lowResType == 0);
	QImageReader reader(entry.filename);
	const QSize size = reader.size();
	if (!size.isValid())
	{
		entry.decodeMiB = 100;
		entry.retainedMiB = fullResolution ? 100 : 12;
		return;
	}
	const qint64 pixels = static_cast<qint64>(size.width()) * size.height();
	const qint64 retainedPixels = fullResolution ? pixels : qMin<qint64>(pixels, 3000000);
	entry.decodeMiB = static_cast<int>(qMax<qint64>(1, (pixels * 4 * 2 + 1048575) / 1048576));
	entry.retainedMiB = static_cast<int>(qMax<qint64>(1, (retainedPixels * 4 + 1048575) / 1048576));
}

bool ScImageBatchLoader::finish(int index, bool reload)
{
	// Decode the chunk with this image first, if load() has not reached it yet
	while (m_loadStarted && (index >= m_decodedCount) && (m_decodedCount < m_entries.count()))
		loadNextChunk();

	Entry& entry = m_entries[index];
	bool loaded = entry.item->finishLoadImage(entry.filename, entry.preloaded, reload);
	// The image now belongs to the frame, release what is left
	entry.preloaded = PageItem::PreloadedImage();
	return loaded;
}

// Runs on a worker thread
void ScImageBatchLoader::Entry::preload()
{
	// Wait until enough of the memory budget is free. An image larger than the whole
	// budget takes all of it, so it is decoded on its own
	int reservedMiB = 0;
	if (memoryBudget)
	{
		reservedMiB = qMin(decodeMiB, decodeLimitMiB);
		memoryBudget->acquire(reservedMiB);
	}
	QSemaphoreReleaser releaser(memoryBudget, reservedMiB);

	if (loader)
		loader->decodeStarted();
	try
	{
		item->preloadImageWorker(filename, gsResolution, preloaded);
	}
	catch (...)
	{
		preloaded.loaded = false;
	}
	if (loader)
		loader->decodeFinished();
}
