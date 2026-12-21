/*
For general Scribus (>=1.3.2) copyright and licensing information please refer
to the COPYING file provided with the program. Following this notice may exist
a copyright and/or license notice that predates the release of Scribus 1.3.2
for which a new license (GPL+exception) is in place.
*/

#ifndef SCIMAGEBATCHLOADER_H
#define SCIMAGEBATCHLOADER_H

#include <QAtomicInt>
#include <QList>
#include <QString>

class QSemaphore;

#include "scribusapi.h"
#include "pageitem.h"

/**
 * @brief Loads the images of several image frames, decoding them in parallel.
 *
 * Add the frames, call load(), then call finish(), or ScribusDoc::loadPictFromBatch(),
 * for each frame in order on the main thread. The images are decoded on worker threads
 * in chunks: finish() decodes the next chunk when it reaches a frame whose image is
 * not decoded yet. The number of threads and the memory used by images being decoded
 * and by decoded images waiting for finish() are limited by the image loading preferences.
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
	 * @brief Decodes the first chunk of images in parallel and waits for it to finish
	 */
	void load();

	/**
	 * @brief Puts a decoded image into its frame, decoding the next chunk first if needed.
	 * Must be called on the main thread, with increasing indexes
	 * @return True if the image was loaded
	 */
	bool finish(int index, bool reload);

private:
	struct Entry
	{
		ScImageBatchLoader* loader { nullptr };
		PageItem* item { nullptr };
		QString filename;
		int gsResolution { -1 };
		QSemaphore* memoryBudget { nullptr };
		int decodeLimitMiB { 0 };
		int decodeMiB { 0 };	//!< Estimated peak memory while decoding
		int retainedMiB { 0 };	//!< Estimated memory of the decoded image until finish()
		PageItem::PreloadedImage preloaded;

		void preload();
	};

	static bool isParallelSafeFormat(const QString& path);
	static void estimateMemory(Entry& entry);
	static int effectiveMemoryLimitMiB();
	static int automaticMemoryLimitMiB();

	void loadNextChunk();
	void decodeStarted();
	void decodeFinished();
	void logReducedMemoryLimit() const;

	QList<Entry> m_entries;
	int m_decodedCount { 0 };	//!< Entries before this index have been decoded
	bool m_loadStarted { false };

	// For the document log when little memory was free
	int m_configuredLimitMiB { 0 };
	int m_lowestLimitMiB { 0 };	//!< Lowest limit used because of the free memory, 0 if never reduced
	int m_lowestAvailableMiB { 0 };	//!< Free memory when the lowest limit was set
	int m_threadCount { 0 };
	QAtomicInt m_activeDecodes { 0 };
	QAtomicInt m_peakDecodes { 0 };
};

#endif
