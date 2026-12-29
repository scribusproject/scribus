/*
For general Scribus (>=1.3.2) copyright and licensing information please refer
to the COPYING file provided with the program. Following this notice may exist
a copyright and/or license notice that predates the release of Scribus 1.3.2
for which a new license (GPL+exception) is in place.
*/

#include <chrono>
#include <thread>

#include <QObject>
#include <QByteArray>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QMessageBox>
#include <QProcess>
#include <QProcessEnvironment>
#include <QStandardPaths>
#include <QString>
#include <QStringList>
#include <QTextCodec>

#include "docim.h"
#include "documentlogmanager.h"
#include "gtwriter.h"
#include "scpaths.h"
#include "scribus.h"
#include "scribuscore.h"
#include "scribusdoc.h"
#include "scribusstructs.h"
#include "ui/scmessagebox.h"

QString antiwordExecutable()
{
	static const QString result = []() -> QString {
#if defined(Q_OS_WIN32)
		const QString bundledPath = ScPaths::instance().libDir() + "tools/antiword/antiword.exe";
		const QFileInfo bundledInfo(bundledPath);
		if (bundledInfo.isFile() && bundledInfo.isExecutable())
			return bundledPath;
		// Only use the copy distributed with Scribus on Windows, never one from elsewhere
		return QString();
#else
		return QStandardPaths::findExecutable("antiword");
#endif
	}();
	return result;
}

bool hasAntiword()
{
	return !antiwordExecutable().isEmpty();
}

QString FileFormatName()
{
	if (hasAntiword())
		return QObject::tr("Word Documents");
	return QString();
}

QStringList FileExtensions()
{
	if (hasAntiword())
		return QStringList("doc");
	return QStringList();
}

void GetText(const QString& filename, const QString& encoding, bool textOnly, gtWriter *writer)
{
	if (!hasAntiword())
		return;

	DocIm *dim = new DocIm(filename, encoding, textOnly, writer);
	while (dim->isRunning())
	{
		std::this_thread::sleep_for(std::chrono::milliseconds(5));
	}
	delete dim;
}

DocIm::DocIm(const QString& fname, const QString& enc, bool textO, gtWriter *w) : textBuffer(this), errorBuffer(this)
{
	// An absolute path cannot be mistaken for an option, and does not depend on the working directory
	filename = QFileInfo(fname).absoluteFilePath();
	encoding = enc;
	writer = w;
	textOnly = textO;
	failed = false;

	// Antiword availablity is normally checked in GetText()
	// but check returned path anyway...
	QString exeName = antiwordExecutable();
	if (exeName.isEmpty())
		return;

	textBuffer.open(QIODevice::WriteOnly);
	errorBuffer.open(QIODevice::WriteOnly);

	proc = new QProcess();

#if defined(Q_OS_WIN32)
	QString homeDir = QDir::toNativeSeparators(ScPaths::instance().libDir() + "tools");
	proc->setWorkingDirectory(ScPaths::instance().libDir() + "tools/antiword/");
	QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
	env.insert("HOME", homeDir);
	proc->setProcessEnvironment(env);
#endif

	QStringList args;
	args << "-t" << "-w 0";
#if defined(Q_OS_WIN32)
	// #10258 : use UTF-8 whenever possible
	if (QFile::exists(ScPaths::instance().libDir() + "tools/antiword/UTF-8.txt"))
		args << "-m" << "UTF-8.txt";
#endif
	args  << QDir::toNativeSeparators(filename);

	//connect(proc, SIGNAL(readyReadStdout()), this, SLOT(slotReadOutput()));
	//connect(proc, SIGNAL(readyReadStderr()), this, SLOT(slotReadErr()));
	proc->start(exeName, args);
	if (!proc->waitForStarted())
	{
		failed = true;
		errorBuffer.write(proc->errorString().toLocal8Bit());
		write();
		return;
	}
	proc->closeWriteChannel();

	// Damaged or malicious files can make antiword run forever or write endless output
	const int maxRunTime = 60 * 1000;
	const qint64 maxOutputSize = 256 * 1024 * 1024;
	QElapsedTimer timer;
	timer.start();
	while (!proc->waitForFinished(100) && proc->state() != QProcess::NotRunning)
	{
		if (timer.elapsed() < maxRunTime && proc->bytesAvailable() < maxOutputSize)
			continue;
		failed = true;
		proc->kill();
		proc->waitForFinished();
		errorBuffer.write("antiword was stopped, as it took too long or its output was too large.\n");
		break;
	}

	textBuffer.write(proc->readAllStandardOutput());
	errorBuffer.write(proc->readAllStandardError());
	errorBuffer.close();
	textBuffer.close();

	if (proc->exitStatus() != QProcess::NormalExit || proc->exitCode() != 0)
		failed = true;

	write();
}

bool DocIm::isRunning() const
{
	return proc->state() == QProcess::Running;
}

void DocIm::write()
{
	QTextCodec *codec = nullptr;

#if defined(Q_OS_WIN32)
	// #10258 : use UTF-8 whenever possible
	if (QFile::exists(ScPaths::instance().libDir() + "tools/antiword/UTF-8.txt"))
		codec = QTextCodec::codecForName("UTF-8");
#endif

	if (encoding.isEmpty() && !codec)
		codec = QTextCodec::codecForLocale();
	else if (!codec)
		codec = QTextCodec::codecForName(encoding.toLocal8Bit());

	if (failed)
	{
		QString error = codec->toUnicode( errorBuffer.data() );
		if (error.isEmpty())
			error = proc->errorString();
		ScribusDoc* doc = ScCore->primaryMainWindow()->doc;
		if (doc)
		{
			QString message = DocumentLogManager::msgFileImportFailed(QDir::toNativeSeparators(filename)) + ": " + error.simplified();
			DocumentLogManager::instance().addLog(doc->uuidString(), DocumentLogLevel::Error, "Word Import", message);
		}
		ScMessageBox::information(nullptr, tr("Importing failed"),
								  tr("Importing Word document failed \n%1").arg(error),
								  QMessageBox::Ok);
		return;
	}

	QString text = codec->toUnicode( textBuffer.data() );
	writer->appendUnstyled(text);
}

DocIm::~DocIm()
{
	delete proc;
}


