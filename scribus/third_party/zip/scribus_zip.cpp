/*
For general Scribus (>=1.3.2) copyright and licensing information please refer
to the COPYING file provided with the program. Following this notice may exist
a copyright and/or license notice that predates the release of Scribus 1.3.2
for which a new license (GPL+exception) is in place.
*/
/***************************************************************************
*                                                                         *
*   This program is free software; you can redistribute it and/or modify  *
*   it under the terms of the GNU General Public License as published by  *
*   the Free Software Foundation; either version 2 of the License, or     *
*   (at your option) any later version.                                   *
*                                                                         *
***************************************************************************/
/***************************************************************************
							 -------------------
	begin                : Sat Nov 23 2013
	copyright            : (C) 2013 by Franz Schmid
	email                : Franz.Schmid@altmuehlnet.de
 ***************************************************************************/

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>

#include "scconfig.h"

#ifdef HAVE_LIBZIP
#include <zip.h>
#else
// Bundled OSDaB zip code, used when libzip is not available
#include "zip.h"
#include "unzip.h"
#endif

#include "scribus_zip.h"
#include "scpaths.h"


/// Entry names must not lead outside the output directory: no "..", no absolute paths
bool isSafeEntryName(const QString& name, QString* cleanName = nullptr)
{
	const QString cleaned = QDir::cleanPath(QString(name).replace('\\', '/'));
	if (cleaned.isEmpty() || QDir::isAbsolutePath(cleaned) || (cleaned == "..") || cleaned.startsWith("../"))
		return false;
	if (cleanName != nullptr)
		*cleanName = cleaned;
	return true;
}


#ifdef HAVE_LIBZIP


/// File names as libzip expects them: UTF-8 on Windows, the local encoding elsewhere
QByteArray zipPath(const QString& fileName)
{
#ifdef Q_OS_WIN
	return fileName.toUtf8();
#else
	return QFile::encodeName(fileName);
#endif
}


ScZipHandler::ScZipHandler(bool forWrite)
	: m_forWrite(forWrite)
{
}

ScZipHandler::~ScZipHandler()
{
	close();
}

bool ScZipHandler::open(const QString& fileName)
{
	close();
	int error = 0;
	const int flags = m_forWrite ? (ZIP_CREATE | ZIP_TRUNCATE) : ZIP_RDONLY;
	m_zip = zip_open(zipPath(fileName).constData(), flags, &error);
	return (m_zip != nullptr);
}

bool ScZipHandler::close()
{
	if (m_zip == nullptr)
		return true;
	bool retVal = true;
	if (m_forWrite)
	{
		// Writing happens here: files added by write() are read and compressed now
		if (zip_close(m_zip) != 0)
		{
			zip_discard(m_zip);
			retVal = false;
		}
	}
	else
		zip_discard(m_zip);
	m_zip = nullptr;
	return retVal;
}

bool ScZipHandler::contains(const QString& fileName) const
{
	if (m_zip == nullptr)
		return false;
	return (zip_name_locate(m_zip, fileName.toUtf8().constData(), 0) >= 0);
}

bool ScZipHandler::read(const QString& fileName, QByteArray &buf)
{
	if (m_zip == nullptr)
		return false;
	zip_file_t* file = zip_fopen(m_zip, fileName.toUtf8().constData(), 0);
	if (file == nullptr)
		return false;

	QByteArray data;
	char chunk[65536];
	bool ok = true;
	while (true)
	{
		const zip_int64_t count = zip_fread(file, chunk, sizeof(chunk));
		if (count == 0)
			break; // end of the entry
		if (count < 0)
		{
			ok = false; // read error or CRC mismatch
			break;
		}
		data.append(chunk, static_cast<qsizetype>(count));
	}
	// zip_fclose() also reports a CRC mismatch
	if (zip_fclose(file) != 0)
		ok = false;
	if (ok)
		buf = data;
	return ok;
}

bool ScZipHandler::write(const QString& dirName)
{
	if (m_zip == nullptr || !m_forWrite)
		return false;
	// Hidden files are included: packages such as XPS need entries like "_rels/.rels".
	// Like the bundled code, no entries are added for directories.
	const QDir root(dirName);
	QDirIterator it(dirName, QDir::Files | QDir::Hidden | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
	while (it.hasNext())
	{
		const QString filePath = it.next();
		const QByteArray entryName = root.relativeFilePath(filePath).toUtf8();
		zip_source_t* source = zip_source_file(m_zip, zipPath(filePath).constData(), 0, -1);
		if (source == nullptr)
			return false;
		if (zip_file_add(m_zip, entryName.constData(), source, ZIP_FL_OVERWRITE | ZIP_FL_ENC_UTF_8) < 0)
		{
			zip_source_free(source);
			return false;
		}
	}
	return true;
}

bool ScZipHandler::extract(const QString& name, const QString& path, ExtractionOption eo)
{
	if (m_zip == nullptr)
		return false;

	QString outDir = path.isNull() ? ScPaths::tempFileDir() : path;
	QDir().mkpath(outDir);
	if (!QFileInfo(outDir).isWritable())
		outDir = ScPaths::applicationDataDir();

	// Never write outside the output directory, whatever the entry name says
	QString cleanName;
	if (!isSafeEntryName(name, &cleanName))
		return false;

	const QDir dir(outDir);
	if (name.endsWith('/'))
	{
		// Directory entries have no content: create them only when keeping paths
		if (eo == SkipPaths)
			return true;
		return dir.mkpath(cleanName);
	}

	const QString destFile = dir.filePath((eo == SkipPaths) ? QFileInfo(cleanName).fileName() : cleanName);
	if (!QDir().mkpath(QFileInfo(destFile).absolutePath()))
		return false;

	zip_file_t* file = zip_fopen(m_zip, name.toUtf8().constData(), 0);
	if (file == nullptr)
		return false;
	QFile outFile(destFile);
	if (!outFile.open(QIODevice::WriteOnly))
	{
		zip_fclose(file);
		return false;
	}

	char chunk[65536];
	bool ok = true;
	while (true)
	{
		const zip_int64_t count = zip_fread(file, chunk, sizeof(chunk));
		if (count == 0)
			break; // end of the entry
		if (count < 0)
		{
			ok = false; // read error or CRC mismatch
			break;
		}
		if (outFile.write(chunk, count) != count)
		{
			ok = false; // disk full or not writable
			break;
		}
	}
	// zip_fclose() also reports a CRC mismatch
	if (zip_fclose(file) != 0)
		ok = false;
	outFile.close();
	if (!ok)
		outFile.remove();
	return ok;
}

QStringList ScZipHandler::files() const
{
	QStringList retVal;
	if (m_zip == nullptr)
		return retVal;
	const zip_int64_t count = zip_get_num_entries(m_zip, 0);
	for (zip_int64_t i = 0; i < count; ++i)
	{
		const char* entryName = zip_get_name(m_zip, static_cast<zip_uint64_t>(i), 0);
		if (entryName != nullptr)
			retVal.append(QString::fromUtf8(entryName));
	}
	return retVal;
}

#else // HAVE_LIBZIP

ScZipHandler::ScZipHandler(bool forWrite)
{
	if (forWrite)
		m_zi = new Zip();
	else
		m_uz = new UnZip();
}

ScZipHandler::~ScZipHandler()
{
	if (m_uz && m_uz->isOpen())
		m_uz->closeArchive();
	if (m_zi && m_zi->isOpen())
		m_zi->closeArchive();
	delete m_uz;
	delete m_zi;
}

bool ScZipHandler::open(const QString& fileName)
{
	bool retVal = false;
	if (m_uz != nullptr)
	{
		UnZip::ErrorCode ec = m_uz->openArchive(fileName);
		retVal = (ec == UnZip::Ok);
	}
	if (m_zi != nullptr)
	{
		Zip::ErrorCode ec = m_zi->createArchive(fileName);
		retVal = (ec == Zip::Ok);
	}
	return retVal;
}

bool ScZipHandler::close()
{
	bool retVal = false;
	if (m_uz != nullptr)
	{
		m_uz->closeArchive();
		retVal = true;
	}
	if (m_zi != nullptr)
	{
		Zip::ErrorCode ec = m_zi->closeArchive();
		retVal = (ec == Zip::Ok);
	}
	return retVal;
}

bool ScZipHandler::contains(const QString& fileName) const
{
	if (m_uz == nullptr)
		return false;
	return m_uz->contains(fileName);
}

bool ScZipHandler::read(const QString& fileName, QByteArray &buf)
{
	if (m_uz == nullptr)
		return false;
	QByteArray byteArray;
	QBuffer buffer(&byteArray);
	buffer.open(QIODevice::WriteOnly);
	UnZip::ErrorCode ec = m_uz->extractFile(fileName, &buffer);
	bool retVal = (ec == UnZip::Ok);
	if (retVal)
		buf = byteArray;
	return retVal;
}

bool ScZipHandler::write(const QString& dirName)
{
	if (m_zi == nullptr)
		return false;
	Zip::ErrorCode ec = m_zi->addDirectory(dirName, "", Zip::IgnoreRoot);
	return (ec == Zip::Ok);
}

bool ScZipHandler::extract(const QString& name, const QString& path, ExtractionOption eo)
{
	if (m_uz == nullptr)
		return false;
	if (!isSafeEntryName(name))
		return false;
	bool retVal = false;
	QString pwd(QDir::currentPath());
	QString outDir;
	if (path.isNull())
		outDir = ScPaths::tempFileDir();
	else
		outDir=path;
	// Create the directory first: a directory that does not exist yet is not writable
	QDir().mkpath(outDir);
	QFile f(outDir);
	QFileInfo fi(f);
	if (!fi.isWritable())
		outDir = ScPaths::applicationDataDir();
	QDir::setCurrent(outDir);
	UnZip::ErrorCode ec = m_uz->extractFile(name, outDir, static_cast<UnZip::ExtractionOption>(eo));
	retVal = (ec == UnZip::Ok);
	QDir::setCurrent(pwd);
	return retVal;
}

QStringList ScZipHandler::files() const
{
	QStringList retVal;
	if (m_uz != nullptr)
		retVal = m_uz->fileList();
	return retVal;
}

#endif // HAVE_LIBZIP
