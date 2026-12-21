/*
For general Scribus (>=1.3.2) copyright and licensing information please refer
to the COPYING file provided with the program. Following this notice may exist
a copyright and/or license notice that predates the release of Scribus 1.3.2
for which a new license (GPL+exception) is in place.
*/

#ifndef SCIMAGEBATCHLOADER_H
#define SCIMAGEBATCHLOADER_H

#include <QList>
#include <QString>

class QSemaphore;

#include "scribusapi.h"
#include "pageitem.h"

/**
 * @brief Loads the images of several image frames, decoding them in parallel.
 *
 * Add the frames, call load() to decode all images on worker threads, then call
 * finish(), or ScribusDoc::loadPictFromBatch(), for each frame on the main thread.
 * The number of threads and the memory used while decoding are limited by the
 * image loading preferences.
 */
class SCRIBUS_API ScImageBatchLoader
{
public:
	/**
	 * @brief Returns true if the image file can be decoded for this frame on a worker thread
	 */
	static bool canLoadInParallel(const PageItem* item, const QString& filename);

	/**
	 * @brief Adds a frame and the image file to load into it
	 * @return The index to pass to finish()
	 */
	int add(PageItem* item, const QString& filename);

	PageItem* item(int index) const { return m_entries.at(index).item; }

	void clear();
	int count() const { return m_entries.count(); }
	bool isEmpty() const { return m_entries.isEmpty(); }

	/**
	 * @brief Decodes all added images in parallel and waits for them to finish
	 */
	void load();

	/**
	 * @brief Puts a decoded image into its frame. Must be called on the main thread
	 * @return True if the image was loaded
	 */
	bool finish(int index, bool reload);

private:
	struct Entry
	{
		PageItem* item { nullptr };
		QString filename;
		int gsResolution { -1 };
		QSemaphore* memoryBudget { nullptr };
		int memoryLimitMiB { 0 };
		PageItem::PreloadedImage preloaded;

		void preload();
	};

	static bool isParallelSafeFormat(const QString& path);
	static int estimatedDecodeMiB(const QString& path);
	static int effectiveMemoryLimitMiB();
	static int automaticMemoryLimitMiB();

	QList<Entry> m_entries;
};

#endif
