/*
For general Scribus (>=1.3.2) copyright and licensing information please refer
to the COPYING file provided with the program. Following this notice may exist
a copyright and/or license notice that predates the release of Scribus 1.3.2
for which a new license (GPL+exception) is in place.
*/

#include <QFileInfo>
#include <QStringList>
#include <QtConcurrent/QtConcurrentMap>

#include "scimagebatchloader.h"

#include "prefsmanager.h"
#include "scimagecachemanager.h"
#include "util_formats.h"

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
	m_entries.append(std::move(entry));
	return m_entries.count() - 1;
}

void ScImageBatchLoader::clear()
{
	m_entries.clear();
}

void ScImageBatchLoader::load()
{
	if (m_entries.isEmpty())
		return;

	const int gsRes = PrefsManager::instance().gsResolution();
	for (Entry& entry : m_entries)
		entry.gsResolution = gsRes;
	QtConcurrent::blockingMap(m_entries, &Entry::preload);
}

bool ScImageBatchLoader::finish(int index, bool reload)
{
	Entry& entry = m_entries[index];
	bool loaded = entry.item->finishLoadImage(entry.filename, entry.preloaded, reload);
	// The image now belongs to the frame, release what is left
	entry.preloaded = PageItem::PreloadedImage();
	return loaded;
}

// Runs on a worker thread
void ScImageBatchLoader::Entry::preload()
{
	try
	{
		item->preloadImageWorker(filename, gsResolution, preloaded);
	}
	catch (...)
	{
		preloaded.loaded = false;
	}
}
