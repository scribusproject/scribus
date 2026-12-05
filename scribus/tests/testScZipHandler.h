#ifndef TEST_SC_ZIP_HANDLER_H
#define TEST_SC_ZIP_HANDLER_H

#include <QtTest/QtTest>

class TestScZipHandler : public QObject
{
	Q_OBJECT

private slots:
	void openNonExistentArchiveReturnsFalse();
	void openCorruptArchiveReturnsFalse();
	void containsAndReadOnNonExistentFileReturnsFalse();
	void writeAndReadDirectoryRoundTrip();
	void writeIncludesHiddenFiles();
	void extractWithSkipPaths();
	void extractWithExtractPaths();
	void extractDirectoryEntries();
	void readOdtArchive();
	void extractRejectsPathsOutsideTarget();
	void readRejectsCorruptEntry();
};

#endif
#ifndef TEST_SC_ZIP_HANDLER_H
#define TEST_SC_ZIP_HANDLER_H

#include <QtTest/QtTest>

class TestScZipHandler : public QObject
{
	Q_OBJECT

private slots:
	void openNonExistentArchiveReturnsFalse();
	void openCorruptArchiveReturnsFalse();
	void containsAndReadOnNonExistentFileReturnsFalse();
	void writeAndReadDirectoryRoundTrip();
	void writeIncludesHiddenFiles();
	void extractWithSkipPaths();
	void extractWithExtractPaths();
	void extractDirectoryEntries();
	void readOdtArchive();
	void extractRejectsPathsOutsideTarget();
	void readRejectsCorruptEntry();
};

#endif
#ifndef TEST_SC_ZIP_HANDLER_H
#define TEST_SC_ZIP_HANDLER_H

#include <QtTest/QtTest>

class TestScZipHandler : public QObject
{
	Q_OBJECT

private slots:
	void openNonExistentArchiveReturnsFalse();
	void openCorruptArchiveReturnsFalse();
	void containsAndReadOnNonExistentFileReturnsFalse();
	void writeAndReadDirectoryRoundTrip();
	void writeIncludesHiddenFiles();
	void extractWithSkipPaths();
	void extractWithExtractPaths();
	void extractDirectoryEntries();
	void readOdtArchive();
	void extractRejectsPathsOutsideTarget();
	void readRejectsCorruptEntry();
};

#endif
