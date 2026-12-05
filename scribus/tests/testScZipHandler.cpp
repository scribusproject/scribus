#include "testScZipHandler.h"

#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>

#include "scconfig.h"
#ifdef HAVE_LIBZIP
#include <zip.h>
#endif

#include "third_party/zip/scribus_zip.h"

namespace
{
bool writeTestFile(const QString& path, const QByteArray& content)
{
	QFile f(path);
	if (!f.open(QIODevice::WriteOnly))
		return false;
	return f.write(content) == content.size();
}

#ifdef HAVE_LIBZIP
/// Adds an entry with any name, including ones ScZipHandler::write() never creates
bool addRawEntry(zip_t* archive, const char* name, const QByteArray& content)
{
	zip_source_t* source = zip_source_buffer(archive, content.constData(), content.size(), 0);
	if (source == nullptr)
		return false;
	const zip_int64_t index = zip_file_add(archive, name, source, ZIP_FL_OVERWRITE);
	if (index < 0)
	{
		zip_source_free(source);
		return false;
	}
	return zip_set_file_compression(archive, index, ZIP_CM_STORE, 0) == 0;
}
#endif
}

void TestScZipHandler::openNonExistentArchiveReturnsFalse()
{
	QTemporaryDir tempDir;
	QVERIFY(tempDir.isValid());

	ScZipHandler handler(false);
	QVERIFY(!handler.open(tempDir.filePath("this_file_does_not_exist.zip")));
}

void TestScZipHandler::openCorruptArchiveReturnsFalse()
{
	QTemporaryDir tempDir;
	QVERIFY(tempDir.isValid());

	QString corruptZip = tempDir.filePath("corrupt.zip");
	QFile f(corruptZip);
	QVERIFY(f.open(QIODevice::WriteOnly));
	f.write("This is not a zip archive, just plain text garbage.");
	f.close();

	ScZipHandler handler(false);
	QVERIFY(!handler.open(corruptZip));
}

void TestScZipHandler::containsAndReadOnNonExistentFileReturnsFalse()
{
	QTemporaryDir tempDir;
	QVERIFY(tempDir.isValid());

	QString srcDir = tempDir.filePath("src");
	QDir().mkpath(srcDir);
	QVERIFY(writeTestFile(srcDir + "/exists.txt", "Hello"));

	QString zipPath = tempDir.filePath("test.zip");
	ScZipHandler writer(true);
	QVERIFY(writer.open(zipPath));
	QVERIFY(writer.write(srcDir));
	writer.close();

	ScZipHandler reader(false);
	QVERIFY(reader.open(zipPath));
	QVERIFY(!reader.contains("does_not_exist.txt"));

	QByteArray buf;
	QVERIFY(!reader.read("does_not_exist.txt", buf));
	reader.close();
}

void TestScZipHandler::writeAndReadDirectoryRoundTrip()
{
	QTemporaryDir tempDir;
	QVERIFY(tempDir.isValid());

	QString srcDir = tempDir.filePath("src");
	QDir().mkpath(srcDir + "/subdir/deep");

	const QByteArray content1 = "Top-level text content in root.";
	const QByteArray content2 = "Second level text in subdirectory.";
	const QByteArray content3 = "<?xml version=\"1.0\"?><data>deep xml</data>";

	QVERIFY(writeTestFile(srcDir + "/file1.txt", content1));
	QVERIFY(writeTestFile(srcDir + "/subdir/file2.txt", content2));
	QVERIFY(writeTestFile(srcDir + "/subdir/deep/file3.xml", content3));

	QString zipPath = tempDir.filePath("roundtrip.zip");
	ScZipHandler writer(true);
	QVERIFY(writer.open(zipPath));
	QVERIFY(writer.write(srcDir));
	writer.close();

	ScZipHandler reader(false);
	QVERIFY(reader.open(zipPath));

	QStringList fileList = reader.files();
	QVERIFY(fileList.contains("file1.txt"));
	QVERIFY(fileList.contains("subdir/file2.txt"));
	QVERIFY(fileList.contains("subdir/deep/file3.xml"));

	QVERIFY(reader.contains("file1.txt"));
	QVERIFY(reader.contains("subdir/file2.txt"));
	QVERIFY(reader.contains("subdir/deep/file3.xml"));

	QByteArray buf1, buf2, buf3;
	QVERIFY(reader.read("file1.txt", buf1));
	QCOMPARE(buf1, content1);

	QVERIFY(reader.read("subdir/file2.txt", buf2));
	QCOMPARE(buf2, content2);

	QVERIFY(reader.read("subdir/deep/file3.xml", buf3));
	QCOMPARE(buf3, content3);

	reader.close();
}

void TestScZipHandler::writeIncludesHiddenFiles()
{
	QTemporaryDir tempDir;
	QVERIFY(tempDir.isValid());

	QString srcDir = tempDir.filePath("src");
	QVERIFY(QDir().mkpath(srcDir + "/_rels"));

	// OPC packages (XPS, ODF, DOCX, ...) rely on hidden relationship files.
	const QByteArray rels = "<?xml version=\"1.0\"?><Relationships/>";
	QVERIFY(writeTestFile(srcDir + "/_rels/.rels", rels));
	QVERIFY(writeTestFile(srcDir + "/content.xml", "<content/>"));

	QString zipPath = tempDir.filePath("hidden.zip");
	ScZipHandler writer(true);
	QVERIFY(writer.open(zipPath));
	QVERIFY(writer.write(srcDir));
	writer.close();

	ScZipHandler reader(false);
	QVERIFY(reader.open(zipPath));
	QVERIFY(reader.files().contains("_rels/.rels"));
	QVERIFY(reader.contains("_rels/.rels"));

	QByteArray buf;
	QVERIFY(reader.read("_rels/.rels", buf));
	QCOMPARE(buf, rels);
	reader.close();
}

void TestScZipHandler::extractWithSkipPaths()
{
	QTemporaryDir tempDir;
	QVERIFY(tempDir.isValid());

	QString srcDir = tempDir.filePath("src");
	QDir().mkpath(srcDir + "/nested/dir");

	const QByteArray sampleData = "Data to extract with SkipPaths";
	QVERIFY(writeTestFile(srcDir + "/nested/dir/target.txt", sampleData));

	QString zipPath = tempDir.filePath("extract_skip.zip");
	ScZipHandler writer(true);
	QVERIFY(writer.open(zipPath));
	QVERIFY(writer.write(srcDir));
	writer.close();

	QString outDir = tempDir.filePath("out");
	ScZipHandler reader(false);
	QVERIFY(reader.open(zipPath));
	QVERIFY(reader.extract("nested/dir/target.txt", outDir, ScZipHandler::SkipPaths));
	reader.close();

	QFile extracted(outDir + "/target.txt");
	QVERIFY(extracted.open(QIODevice::ReadOnly));
	QCOMPARE(extracted.readAll(), sampleData);
	extracted.close();
}

void TestScZipHandler::extractWithExtractPaths()
{
	QTemporaryDir tempDir;
	QVERIFY(tempDir.isValid());

	QString srcDir = tempDir.filePath("src");
	QDir().mkpath(srcDir + "/nested/dir");

	const QByteArray sampleData = "Data to extract with ExtractPaths";
	QVERIFY(writeTestFile(srcDir + "/nested/dir/preserved.txt", sampleData));

	QString zipPath = tempDir.filePath("extract_paths.zip");
	ScZipHandler writer(true);
	QVERIFY(writer.open(zipPath));
	QVERIFY(writer.write(srcDir));
	writer.close();

	QString outDir = tempDir.filePath("out");
	ScZipHandler reader(false);
	QVERIFY(reader.open(zipPath));
	QVERIFY(reader.extract("nested/dir/preserved.txt", outDir, ScZipHandler::ExtractPaths));
	reader.close();

	QFile extracted(outDir + "/nested/dir/preserved.txt");
	QVERIFY(extracted.open(QIODevice::ReadOnly));
	QCOMPARE(extracted.readAll(), sampleData);
	extracted.close();
}

void TestScZipHandler::extractDirectoryEntries()
{
#ifndef HAVE_LIBZIP
	QSKIP("This test builds its test archive with libzip");
#else
	QTemporaryDir tempDir;
	QVERIFY(tempDir.isValid());

	// ScZipHandler::write() adds no directory entries, but other tools do
	const QString zipPath = tempDir.filePath("direntries.zip");
	int error = 0;
	zip_t* archive = zip_open(QFile::encodeName(zipPath).constData(), ZIP_CREATE | ZIP_TRUNCATE, &error);
	QVERIFY(archive != nullptr);
	QVERIFY(zip_dir_add(archive, "nested", 0) >= 0);
	QVERIFY(addRawEntry(archive, "nested/file.txt", "data"));
	QCOMPARE(zip_close(archive), 0);

	ScZipHandler reader(false);
	QVERIFY(reader.open(zipPath));
	QVERIFY(reader.files().contains("nested/"));

	const QString skipDir = tempDir.filePath("skip");
	const QString keepDir = tempDir.filePath("keep");
	QVERIFY(reader.extract("nested/", skipDir, ScZipHandler::SkipPaths));
	QVERIFY(!QFileInfo::exists(skipDir + "/nested"));
	QVERIFY(reader.extract("nested/", keepDir, ScZipHandler::ExtractPaths));
	QVERIFY(QFileInfo(keepDir + "/nested").isDir());
	reader.close();
#endif
}

void TestScZipHandler::readOdtArchive()
{
	QTemporaryDir tempDir;
	QVERIFY(tempDir.isValid());

	QString srcDir = tempDir.filePath("odt");
	QVERIFY(QDir().mkpath(srcDir));
	const QByteArray mimetype = "application/vnd.oasis.opendocument.text";
	QVERIFY(writeTestFile(srcDir + "/mimetype", mimetype));
	QVERIFY(writeTestFile(srcDir + "/content.xml", "<?xml version=\"1.0\"?><office:document-content/>"));
	QVERIFY(writeTestFile(srcDir + "/styles.xml", "<?xml version=\"1.0\"?><office:document-styles/>"));

	QString zipPath = tempDir.filePath("test.odt");
	ScZipHandler writer(true);
	QVERIFY(writer.open(zipPath));
	QVERIFY(writer.write(srcDir));
	writer.close();

	ScZipHandler reader(false);
	QVERIFY(reader.open(zipPath));
	QVERIFY(reader.contains("content.xml"));
	QVERIFY(reader.contains("styles.xml"));
	QVERIFY(reader.contains("mimetype"));

	QByteArray contentXml;
	QVERIFY(reader.read("content.xml", contentXml));
	QVERIFY(contentXml.contains("<office:document-content"));

	QByteArray mime;
	QVERIFY(reader.read("mimetype", mime));
	QCOMPARE(mime.trimmed(), mimetype);

	reader.close();
}

void TestScZipHandler::extractRejectsPathsOutsideTarget()
{
#ifndef HAVE_LIBZIP
	QSKIP("This test builds its test archive with libzip");
#else
	QTemporaryDir tempDir;
	QVERIFY(tempDir.isValid());

	// Entry names that try to leave the output directory
	const QString zipPath = tempDir.filePath("evil.zip");
	const QByteArray content("x");
	int error = 0;
	zip_t* archive = zip_open(QFile::encodeName(zipPath).constData(), ZIP_CREATE | ZIP_TRUNCATE, &error);
	QVERIFY(archive != nullptr);
	QVERIFY(addRawEntry(archive, "../evil.txt", content));
	QVERIFY(addRawEntry(archive, "/abs.txt", content));
	QVERIFY(addRawEntry(archive, "good/ok.txt", content));
	QCOMPARE(zip_close(archive), 0);

	const QString outDir = tempDir.filePath("out/inner");
	ScZipHandler reader(false);
	QVERIFY(reader.open(zipPath));
	QVERIFY(!reader.extract("../evil.txt", outDir, ScZipHandler::ExtractPaths));
	QVERIFY(!QFileInfo::exists(tempDir.filePath("out/evil.txt")));
	QVERIFY(!reader.extract("/abs.txt", outDir, ScZipHandler::ExtractPaths));
	QVERIFY(reader.extract("good/ok.txt", outDir, ScZipHandler::ExtractPaths));
	QVERIFY(QFileInfo::exists(outDir + "/good/ok.txt"));
	reader.close();
#endif
}

void TestScZipHandler::readRejectsCorruptEntry()
{
#ifndef HAVE_LIBZIP
	QSKIP("This test builds its test archive with libzip");
#else
	QTemporaryDir tempDir;
	QVERIFY(tempDir.isValid());

	// An uncompressed entry with one byte changed fails its CRC check
	const QString zipPath = tempDir.filePath("corrupt.zip");
	const QByteArray content("hello scribus world");
	int error = 0;
	zip_t* archive = zip_open(QFile::encodeName(zipPath).constData(), ZIP_CREATE | ZIP_TRUNCATE, &error);
	QVERIFY(archive != nullptr);
	QVERIFY(addRawEntry(archive, "a.txt", content));
	QCOMPARE(zip_close(archive), 0);

	QFile file(zipPath);
	QVERIFY(file.open(QIODevice::ReadWrite));
	QByteArray bytes = file.readAll();
	const qsizetype pos = bytes.indexOf(content);
	QVERIFY(pos >= 0);
	bytes[pos] = 'j';
	QVERIFY(file.seek(0));
	QCOMPARE(file.write(bytes), bytes.size());
	file.close();

	ScZipHandler reader(false);
	QVERIFY(reader.open(zipPath));
	QByteArray data;
	QVERIFY(!reader.read("a.txt", data));
	QVERIFY(data.isEmpty());
	QVERIFY(!reader.extract("a.txt", tempDir.filePath("out"), ScZipHandler::SkipPaths));
	QVERIFY(!QFileInfo::exists(tempDir.filePath("out/a.txt")));
	reader.close();
#endif
}
#include "testScZipHandler.h"

#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>

#include <zip.h>

#include "third_party/zip/scribus_zip.h"

namespace
{
bool writeTestFile(const QString& path, const QByteArray& content)
{
	QFile f(path);
	if (!f.open(QIODevice::WriteOnly))
		return false;
	return f.write(content) == content.size();
}

/// Adds an entry with any name, including ones ScZipHandler::write() never creates
bool addRawEntry(zip_t* archive, const char* name, const QByteArray& content)
{
	zip_source_t* source = zip_source_buffer(archive, content.constData(), content.size(), 0);
	if (source == nullptr)
		return false;
	const zip_int64_t index = zip_file_add(archive, name, source, ZIP_FL_OVERWRITE);
	if (index < 0)
	{
		zip_source_free(source);
		return false;
	}
	return zip_set_file_compression(archive, index, ZIP_CM_STORE, 0) == 0;
}
}

void TestScZipHandler::openNonExistentArchiveReturnsFalse()
{
	QTemporaryDir tempDir;
	QVERIFY(tempDir.isValid());

	ScZipHandler handler(false);
	QVERIFY(!handler.open(tempDir.filePath("this_file_does_not_exist.zip")));
}

void TestScZipHandler::openCorruptArchiveReturnsFalse()
{
	QTemporaryDir tempDir;
	QVERIFY(tempDir.isValid());

	QString corruptZip = tempDir.filePath("corrupt.zip");
	QFile f(corruptZip);
	QVERIFY(f.open(QIODevice::WriteOnly));
	f.write("This is not a zip archive, just plain text garbage.");
	f.close();

	ScZipHandler handler(false);
	QVERIFY(!handler.open(corruptZip));
}

void TestScZipHandler::containsAndReadOnNonExistentFileReturnsFalse()
{
	QTemporaryDir tempDir;
	QVERIFY(tempDir.isValid());

	QString srcDir = tempDir.filePath("src");
	QDir().mkpath(srcDir);
	QVERIFY(writeTestFile(srcDir + "/exists.txt", "Hello"));

	QString zipPath = tempDir.filePath("test.zip");
	ScZipHandler writer(true);
	QVERIFY(writer.open(zipPath));
	QVERIFY(writer.write(srcDir));
	writer.close();

	ScZipHandler reader(false);
	QVERIFY(reader.open(zipPath));
	QVERIFY(!reader.contains("does_not_exist.txt"));

	QByteArray buf;
	QVERIFY(!reader.read("does_not_exist.txt", buf));
	reader.close();
}

void TestScZipHandler::writeAndReadDirectoryRoundTrip()
{
	QTemporaryDir tempDir;
	QVERIFY(tempDir.isValid());

	QString srcDir = tempDir.filePath("src");
	QDir().mkpath(srcDir + "/subdir/deep");

	const QByteArray content1 = "Top-level text content in root.";
	const QByteArray content2 = "Second level text in subdirectory.";
	const QByteArray content3 = "<?xml version=\"1.0\"?><data>deep xml</data>";

	QVERIFY(writeTestFile(srcDir + "/file1.txt", content1));
	QVERIFY(writeTestFile(srcDir + "/subdir/file2.txt", content2));
	QVERIFY(writeTestFile(srcDir + "/subdir/deep/file3.xml", content3));

	QString zipPath = tempDir.filePath("roundtrip.zip");
	ScZipHandler writer(true);
	QVERIFY(writer.open(zipPath));
	QVERIFY(writer.write(srcDir));
	writer.close();

	ScZipHandler reader(false);
	QVERIFY(reader.open(zipPath));

	QStringList fileList = reader.files();
	QVERIFY(fileList.contains("file1.txt"));
	QVERIFY(fileList.contains("subdir/file2.txt"));
	QVERIFY(fileList.contains("subdir/deep/file3.xml"));

	QVERIFY(reader.contains("file1.txt"));
	QVERIFY(reader.contains("subdir/file2.txt"));
	QVERIFY(reader.contains("subdir/deep/file3.xml"));

	QByteArray buf1, buf2, buf3;
	QVERIFY(reader.read("file1.txt", buf1));
	QCOMPARE(buf1, content1);

	QVERIFY(reader.read("subdir/file2.txt", buf2));
	QCOMPARE(buf2, content2);

	QVERIFY(reader.read("subdir/deep/file3.xml", buf3));
	QCOMPARE(buf3, content3);

	reader.close();
}

void TestScZipHandler::writeIncludesHiddenFiles()
{
	QTemporaryDir tempDir;
	QVERIFY(tempDir.isValid());

	QString srcDir = tempDir.filePath("src");
	QVERIFY(QDir().mkpath(srcDir + "/_rels"));

	// OPC packages (XPS, ODF, DOCX, ...) rely on hidden relationship files.
	const QByteArray rels = "<?xml version=\"1.0\"?><Relationships/>";
	QVERIFY(writeTestFile(srcDir + "/_rels/.rels", rels));
	QVERIFY(writeTestFile(srcDir + "/content.xml", "<content/>"));

	QString zipPath = tempDir.filePath("hidden.zip");
	ScZipHandler writer(true);
	QVERIFY(writer.open(zipPath));
	QVERIFY(writer.write(srcDir));
	writer.close();

	ScZipHandler reader(false);
	QVERIFY(reader.open(zipPath));
	QVERIFY(reader.files().contains("_rels/.rels"));
	QVERIFY(reader.contains("_rels/.rels"));

	QByteArray buf;
	QVERIFY(reader.read("_rels/.rels", buf));
	QCOMPARE(buf, rels);
	reader.close();
}

void TestScZipHandler::extractWithSkipPaths()
{
	QTemporaryDir tempDir;
	QVERIFY(tempDir.isValid());

	QString srcDir = tempDir.filePath("src");
	QDir().mkpath(srcDir + "/nested/dir");

	const QByteArray sampleData = "Data to extract with SkipPaths";
	QVERIFY(writeTestFile(srcDir + "/nested/dir/target.txt", sampleData));

	QString zipPath = tempDir.filePath("extract_skip.zip");
	ScZipHandler writer(true);
	QVERIFY(writer.open(zipPath));
	QVERIFY(writer.write(srcDir));
	writer.close();

	QString outDir = tempDir.filePath("out");
	ScZipHandler reader(false);
	QVERIFY(reader.open(zipPath));
	QVERIFY(reader.extract("nested/dir/target.txt", outDir, ScZipHandler::SkipPaths));
	reader.close();

	QFile extracted(outDir + "/target.txt");
	QVERIFY(extracted.open(QIODevice::ReadOnly));
	QCOMPARE(extracted.readAll(), sampleData);
	extracted.close();
}

void TestScZipHandler::extractWithExtractPaths()
{
	QTemporaryDir tempDir;
	QVERIFY(tempDir.isValid());

	QString srcDir = tempDir.filePath("src");
	QDir().mkpath(srcDir + "/nested/dir");

	const QByteArray sampleData = "Data to extract with ExtractPaths";
	QVERIFY(writeTestFile(srcDir + "/nested/dir/preserved.txt", sampleData));

	QString zipPath = tempDir.filePath("extract_paths.zip");
	ScZipHandler writer(true);
	QVERIFY(writer.open(zipPath));
	QVERIFY(writer.write(srcDir));
	writer.close();

	QString outDir = tempDir.filePath("out");
	ScZipHandler reader(false);
	QVERIFY(reader.open(zipPath));
	QVERIFY(reader.extract("nested/dir/preserved.txt", outDir, ScZipHandler::ExtractPaths));
	reader.close();

	QFile extracted(outDir + "/nested/dir/preserved.txt");
	QVERIFY(extracted.open(QIODevice::ReadOnly));
	QCOMPARE(extracted.readAll(), sampleData);
	extracted.close();
}

void TestScZipHandler::extractDirectoryEntries()
{
	QTemporaryDir tempDir;
	QVERIFY(tempDir.isValid());

	QString srcDir = tempDir.filePath("src");
	QVERIFY(QDir().mkpath(srcDir + "/nested"));
	QVERIFY(writeTestFile(srcDir + "/nested/file.txt", "data"));

	QString zipPath = tempDir.filePath("direntries.zip");
	ScZipHandler writer(true);
	QVERIFY(writer.open(zipPath));
	QVERIFY(writer.write(srcDir));
	writer.close();

	ScZipHandler reader(false);
	QVERIFY(reader.open(zipPath));
	QVERIFY(reader.files().contains("nested/"));

	const QString skipDir = tempDir.filePath("skip");
	const QString keepDir = tempDir.filePath("keep");
	QVERIFY(reader.extract("nested/", skipDir, ScZipHandler::SkipPaths));
	QVERIFY(!QFileInfo::exists(skipDir + "/nested"));
	QVERIFY(reader.extract("nested/", keepDir, ScZipHandler::ExtractPaths));
	QVERIFY(QFileInfo(keepDir + "/nested").isDir());
	reader.close();
}

void TestScZipHandler::readOdtArchive()
{
	QTemporaryDir tempDir;
	QVERIFY(tempDir.isValid());

	QString srcDir = tempDir.filePath("odt");
	QVERIFY(QDir().mkpath(srcDir));
	const QByteArray mimetype = "application/vnd.oasis.opendocument.text";
	QVERIFY(writeTestFile(srcDir + "/mimetype", mimetype));
	QVERIFY(writeTestFile(srcDir + "/content.xml", "<?xml version=\"1.0\"?><office:document-content/>"));
	QVERIFY(writeTestFile(srcDir + "/styles.xml", "<?xml version=\"1.0\"?><office:document-styles/>"));

	QString zipPath = tempDir.filePath("test.odt");
	ScZipHandler writer(true);
	QVERIFY(writer.open(zipPath));
	QVERIFY(writer.write(srcDir));
	writer.close();

	ScZipHandler reader(false);
	QVERIFY(reader.open(zipPath));
	QVERIFY(reader.contains("content.xml"));
	QVERIFY(reader.contains("styles.xml"));
	QVERIFY(reader.contains("mimetype"));

	QByteArray contentXml;
	QVERIFY(reader.read("content.xml", contentXml));
	QVERIFY(contentXml.contains("<office:document-content"));

	QByteArray mime;
	QVERIFY(reader.read("mimetype", mime));
	QCOMPARE(mime.trimmed(), mimetype);

	reader.close();
}

void TestScZipHandler::extractRejectsPathsOutsideTarget()
{
	QTemporaryDir tempDir;
	QVERIFY(tempDir.isValid());

	// Entry names that try to leave the output directory
	const QString zipPath = tempDir.filePath("evil.zip");
	const QByteArray content("x");
	int error = 0;
	zip_t* archive = zip_open(QFile::encodeName(zipPath).constData(), ZIP_CREATE | ZIP_TRUNCATE, &error);
	QVERIFY(archive != nullptr);
	QVERIFY(addRawEntry(archive, "../evil.txt", content));
	QVERIFY(addRawEntry(archive, "/abs.txt", content));
	QVERIFY(addRawEntry(archive, "good/ok.txt", content));
	QCOMPARE(zip_close(archive), 0);

	const QString outDir = tempDir.filePath("out/inner");
	ScZipHandler reader(false);
	QVERIFY(reader.open(zipPath));
	QVERIFY(!reader.extract("../evil.txt", outDir, ScZipHandler::ExtractPaths));
	QVERIFY(!QFileInfo::exists(tempDir.filePath("out/evil.txt")));
	QVERIFY(!reader.extract("/abs.txt", outDir, ScZipHandler::ExtractPaths));
	QVERIFY(reader.extract("good/ok.txt", outDir, ScZipHandler::ExtractPaths));
	QVERIFY(QFileInfo::exists(outDir + "/good/ok.txt"));
	reader.close();
}

void TestScZipHandler::readRejectsCorruptEntry()
{
	QTemporaryDir tempDir;
	QVERIFY(tempDir.isValid());

	// An uncompressed entry with one byte changed fails its CRC check
	const QString zipPath = tempDir.filePath("corrupt.zip");
	const QByteArray content("hello scribus world");
	int error = 0;
	zip_t* archive = zip_open(QFile::encodeName(zipPath).constData(), ZIP_CREATE | ZIP_TRUNCATE, &error);
	QVERIFY(archive != nullptr);
	QVERIFY(addRawEntry(archive, "a.txt", content));
	QCOMPARE(zip_close(archive), 0);

	QFile file(zipPath);
	QVERIFY(file.open(QIODevice::ReadWrite));
	QByteArray bytes = file.readAll();
	const qsizetype pos = bytes.indexOf(content);
	QVERIFY(pos >= 0);
	bytes[pos] = 'j';
	QVERIFY(file.seek(0));
	QCOMPARE(file.write(bytes), bytes.size());
	file.close();

	ScZipHandler reader(false);
	QVERIFY(reader.open(zipPath));
	QByteArray data;
	QVERIFY(!reader.read("a.txt", data));
	QVERIFY(data.isEmpty());
	QVERIFY(!reader.extract("a.txt", tempDir.filePath("out"), ScZipHandler::SkipPaths));
	QVERIFY(!QFileInfo::exists(tempDir.filePath("out/a.txt")));
	reader.close();
}
#include "testScZipHandler.h"

#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>

#include <zip.h>

#include "third_party/zip/scribus_zip.h"

namespace
{
bool writeTestFile(const QString& path, const QByteArray& content)
{
	QFile f(path);
	if (!f.open(QIODevice::WriteOnly))
		return false;
	return f.write(content) == content.size();
}

/// Adds an entry with any name, including ones ScZipHandler::write() never creates
bool addRawEntry(zip_t* archive, const char* name, const QByteArray& content)
{
	zip_source_t* source = zip_source_buffer(archive, content.constData(), content.size(), 0);
	if (source == nullptr)
		return false;
	const zip_int64_t index = zip_file_add(archive, name, source, ZIP_FL_OVERWRITE);
	if (index < 0)
	{
		zip_source_free(source);
		return false;
	}
	return zip_set_file_compression(archive, index, ZIP_CM_STORE, 0) == 0;
}
}

void TestScZipHandler::openNonExistentArchiveReturnsFalse()
{
	QTemporaryDir tempDir;
	QVERIFY(tempDir.isValid());

	ScZipHandler handler(false);
	QVERIFY(!handler.open(tempDir.filePath("this_file_does_not_exist.zip")));
}

void TestScZipHandler::openCorruptArchiveReturnsFalse()
{
	QTemporaryDir tempDir;
	QVERIFY(tempDir.isValid());

	QString corruptZip = tempDir.filePath("corrupt.zip");
	QFile f(corruptZip);
	QVERIFY(f.open(QIODevice::WriteOnly));
	f.write("This is not a zip archive, just plain text garbage.");
	f.close();

	ScZipHandler handler(false);
	QVERIFY(!handler.open(corruptZip));
}

void TestScZipHandler::containsAndReadOnNonExistentFileReturnsFalse()
{
	QTemporaryDir tempDir;
	QVERIFY(tempDir.isValid());

	QString srcDir = tempDir.filePath("src");
	QDir().mkpath(srcDir);
	QVERIFY(writeTestFile(srcDir + "/exists.txt", "Hello"));

	QString zipPath = tempDir.filePath("test.zip");
	ScZipHandler writer(true);
	QVERIFY(writer.open(zipPath));
	QVERIFY(writer.write(srcDir));
	writer.close();

	ScZipHandler reader(false);
	QVERIFY(reader.open(zipPath));
	QVERIFY(!reader.contains("does_not_exist.txt"));

	QByteArray buf;
	QVERIFY(!reader.read("does_not_exist.txt", buf));
	reader.close();
}

void TestScZipHandler::writeAndReadDirectoryRoundTrip()
{
	QTemporaryDir tempDir;
	QVERIFY(tempDir.isValid());

	QString srcDir = tempDir.filePath("src");
	QDir().mkpath(srcDir + "/subdir/deep");

	const QByteArray content1 = "Top-level text content in root.";
	const QByteArray content2 = "Second level text in subdirectory.";
	const QByteArray content3 = "<?xml version=\"1.0\"?><data>deep xml</data>";

	QVERIFY(writeTestFile(srcDir + "/file1.txt", content1));
	QVERIFY(writeTestFile(srcDir + "/subdir/file2.txt", content2));
	QVERIFY(writeTestFile(srcDir + "/subdir/deep/file3.xml", content3));

	QString zipPath = tempDir.filePath("roundtrip.zip");
	ScZipHandler writer(true);
	QVERIFY(writer.open(zipPath));
	QVERIFY(writer.write(srcDir));
	writer.close();

	ScZipHandler reader(false);
	QVERIFY(reader.open(zipPath));

	QStringList fileList = reader.files();
	QVERIFY(fileList.contains("file1.txt"));
	QVERIFY(fileList.contains("subdir/file2.txt"));
	QVERIFY(fileList.contains("subdir/deep/file3.xml"));

	QVERIFY(reader.contains("file1.txt"));
	QVERIFY(reader.contains("subdir/file2.txt"));
	QVERIFY(reader.contains("subdir/deep/file3.xml"));

	QByteArray buf1, buf2, buf3;
	QVERIFY(reader.read("file1.txt", buf1));
	QCOMPARE(buf1, content1);

	QVERIFY(reader.read("subdir/file2.txt", buf2));
	QCOMPARE(buf2, content2);

	QVERIFY(reader.read("subdir/deep/file3.xml", buf3));
	QCOMPARE(buf3, content3);

	reader.close();
}

void TestScZipHandler::writeIncludesHiddenFiles()
{
	QTemporaryDir tempDir;
	QVERIFY(tempDir.isValid());

	QString srcDir = tempDir.filePath("src");
	QVERIFY(QDir().mkpath(srcDir + "/_rels"));

	// OPC packages (XPS, ODF, DOCX, ...) rely on hidden relationship files.
	const QByteArray rels = "<?xml version=\"1.0\"?><Relationships/>";
	QVERIFY(writeTestFile(srcDir + "/_rels/.rels", rels));
	QVERIFY(writeTestFile(srcDir + "/content.xml", "<content/>"));

	QString zipPath = tempDir.filePath("hidden.zip");
	ScZipHandler writer(true);
	QVERIFY(writer.open(zipPath));
	QVERIFY(writer.write(srcDir));
	writer.close();

	ScZipHandler reader(false);
	QVERIFY(reader.open(zipPath));
	QVERIFY(reader.files().contains("_rels/.rels"));
	QVERIFY(reader.contains("_rels/.rels"));

	QByteArray buf;
	QVERIFY(reader.read("_rels/.rels", buf));
	QCOMPARE(buf, rels);
	reader.close();
}

void TestScZipHandler::extractWithSkipPaths()
{
	QTemporaryDir tempDir;
	QVERIFY(tempDir.isValid());

	QString srcDir = tempDir.filePath("src");
	QDir().mkpath(srcDir + "/nested/dir");

	const QByteArray sampleData = "Data to extract with SkipPaths";
	QVERIFY(writeTestFile(srcDir + "/nested/dir/target.txt", sampleData));

	QString zipPath = tempDir.filePath("extract_skip.zip");
	ScZipHandler writer(true);
	QVERIFY(writer.open(zipPath));
	QVERIFY(writer.write(srcDir));
	writer.close();

	QString outDir = tempDir.filePath("out");
	ScZipHandler reader(false);
	QVERIFY(reader.open(zipPath));
	QVERIFY(reader.extract("nested/dir/target.txt", outDir, ScZipHandler::SkipPaths));
	reader.close();

	QFile extracted(outDir + "/target.txt");
	QVERIFY(extracted.open(QIODevice::ReadOnly));
	QCOMPARE(extracted.readAll(), sampleData);
	extracted.close();
}

void TestScZipHandler::extractWithExtractPaths()
{
	QTemporaryDir tempDir;
	QVERIFY(tempDir.isValid());

	QString srcDir = tempDir.filePath("src");
	QDir().mkpath(srcDir + "/nested/dir");

	const QByteArray sampleData = "Data to extract with ExtractPaths";
	QVERIFY(writeTestFile(srcDir + "/nested/dir/preserved.txt", sampleData));

	QString zipPath = tempDir.filePath("extract_paths.zip");
	ScZipHandler writer(true);
	QVERIFY(writer.open(zipPath));
	QVERIFY(writer.write(srcDir));
	writer.close();

	QString outDir = tempDir.filePath("out");
	ScZipHandler reader(false);
	QVERIFY(reader.open(zipPath));
	QVERIFY(reader.extract("nested/dir/preserved.txt", outDir, ScZipHandler::ExtractPaths));
	reader.close();

	QFile extracted(outDir + "/nested/dir/preserved.txt");
	QVERIFY(extracted.open(QIODevice::ReadOnly));
	QCOMPARE(extracted.readAll(), sampleData);
	extracted.close();
}

void TestScZipHandler::extractDirectoryEntries()
{
	QTemporaryDir tempDir;
	QVERIFY(tempDir.isValid());

	QString srcDir = tempDir.filePath("src");
	QVERIFY(QDir().mkpath(srcDir + "/nested"));
	QVERIFY(writeTestFile(srcDir + "/nested/file.txt", "data"));

	QString zipPath = tempDir.filePath("direntries.zip");
	ScZipHandler writer(true);
	QVERIFY(writer.open(zipPath));
	QVERIFY(writer.write(srcDir));
	writer.close();

	ScZipHandler reader(false);
	QVERIFY(reader.open(zipPath));
	QVERIFY(reader.files().contains("nested/"));

	const QString skipDir = tempDir.filePath("skip");
	const QString keepDir = tempDir.filePath("keep");
	QVERIFY(reader.extract("nested/", skipDir, ScZipHandler::SkipPaths));
	QVERIFY(!QFileInfo::exists(skipDir + "/nested"));
	QVERIFY(reader.extract("nested/", keepDir, ScZipHandler::ExtractPaths));
	QVERIFY(QFileInfo(keepDir + "/nested").isDir());
	reader.close();
}

void TestScZipHandler::readOdtArchive()
{
	QTemporaryDir tempDir;
	QVERIFY(tempDir.isValid());

	QString srcDir = tempDir.filePath("odt");
	QVERIFY(QDir().mkpath(srcDir));
	const QByteArray mimetype = "application/vnd.oasis.opendocument.text";
	QVERIFY(writeTestFile(srcDir + "/mimetype", mimetype));
	QVERIFY(writeTestFile(srcDir + "/content.xml", "<?xml version=\"1.0\"?><office:document-content/>"));
	QVERIFY(writeTestFile(srcDir + "/styles.xml", "<?xml version=\"1.0\"?><office:document-styles/>"));

	QString zipPath = tempDir.filePath("test.odt");
	ScZipHandler writer(true);
	QVERIFY(writer.open(zipPath));
	QVERIFY(writer.write(srcDir));
	writer.close();

	ScZipHandler reader(false);
	QVERIFY(reader.open(zipPath));
	QVERIFY(reader.contains("content.xml"));
	QVERIFY(reader.contains("styles.xml"));
	QVERIFY(reader.contains("mimetype"));

	QByteArray contentXml;
	QVERIFY(reader.read("content.xml", contentXml));
	QVERIFY(contentXml.contains("<office:document-content"));

	QByteArray mime;
	QVERIFY(reader.read("mimetype", mime));
	QCOMPARE(mime.trimmed(), mimetype);

	reader.close();
}

void TestScZipHandler::extractRejectsPathsOutsideTarget()
{
	QTemporaryDir tempDir;
	QVERIFY(tempDir.isValid());

	// Entry names that try to leave the output directory
	const QString zipPath = tempDir.filePath("evil.zip");
	const QByteArray content("x");
	int error = 0;
	zip_t* archive = zip_open(QFile::encodeName(zipPath).constData(), ZIP_CREATE | ZIP_TRUNCATE, &error);
	QVERIFY(archive != nullptr);
	QVERIFY(addRawEntry(archive, "../evil.txt", content));
	QVERIFY(addRawEntry(archive, "/abs.txt", content));
	QVERIFY(addRawEntry(archive, "good/ok.txt", content));
	QCOMPARE(zip_close(archive), 0);

	const QString outDir = tempDir.filePath("out/inner");
	ScZipHandler reader(false);
	QVERIFY(reader.open(zipPath));
	QVERIFY(!reader.extract("../evil.txt", outDir, ScZipHandler::ExtractPaths));
	QVERIFY(!QFileInfo::exists(tempDir.filePath("out/evil.txt")));
	QVERIFY(!reader.extract("/abs.txt", outDir, ScZipHandler::ExtractPaths));
	QVERIFY(reader.extract("good/ok.txt", outDir, ScZipHandler::ExtractPaths));
	QVERIFY(QFileInfo::exists(outDir + "/good/ok.txt"));
	reader.close();
}

void TestScZipHandler::readRejectsCorruptEntry()
{
	QTemporaryDir tempDir;
	QVERIFY(tempDir.isValid());

	// An uncompressed entry with one byte changed fails its CRC check
	const QString zipPath = tempDir.filePath("corrupt.zip");
	const QByteArray content("hello scribus world");
	int error = 0;
	zip_t* archive = zip_open(QFile::encodeName(zipPath).constData(), ZIP_CREATE | ZIP_TRUNCATE, &error);
	QVERIFY(archive != nullptr);
	QVERIFY(addRawEntry(archive, "a.txt", content));
	QCOMPARE(zip_close(archive), 0);

	QFile file(zipPath);
	QVERIFY(file.open(QIODevice::ReadWrite));
	QByteArray bytes = file.readAll();
	const qsizetype pos = bytes.indexOf(content);
	QVERIFY(pos >= 0);
	bytes[pos] = 'j';
	QVERIFY(file.seek(0));
	QCOMPARE(file.write(bytes), bytes.size());
	file.close();

	ScZipHandler reader(false);
	QVERIFY(reader.open(zipPath));
	QByteArray data;
	QVERIFY(!reader.read("a.txt", data));
	QVERIFY(data.isEmpty());
	QVERIFY(!reader.extract("a.txt", tempDir.filePath("out"), ScZipHandler::SkipPaths));
	QVERIFY(!QFileInfo::exists(tempDir.filePath("out/a.txt")));
	reader.close();
}
