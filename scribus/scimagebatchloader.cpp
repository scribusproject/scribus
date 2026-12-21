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

#include "prefsmanager.h"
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

	const int limitMiB = effectiveMemoryLimitMiB();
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
	pool.setMaxThreadCount((loadingPrefs.maxThreads > 0) ? loadingPrefs.maxThreads : QThread::idealThreadCount());
	QSemaphore memoryBudget(decodeLimitMiB);

	const int gsRes = prefsManager.gsResolution();
	for (int i = first; i < last; ++i)
	{
		Entry& entry = m_entries[i];
		entry.gsResolution = gsRes;
		entry.decodeLimitMiB = decodeLimitMiB;
		entry.memoryBudget = &memoryBudget;
	}
	QtConcurrent::blockingMap(&pool, m_entries.begin() + first, m_entries.begin() + last, &Entry::preload);
	for (int i = first; i < last; ++i)
		m_entries[i].memoryBudget = nullptr;
	m_decodedCount = last;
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

	try
	{
		item->preloadImageWorker(filename, gsResolution, preloaded);
	}
	catch (...)
	{
		preloaded.loaded = false;
	}
}
