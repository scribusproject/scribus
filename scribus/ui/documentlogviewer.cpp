/***************************************************************************
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 ***************************************************************************/
/*
	For general Scribus (>=1.3.2) copyright and licensing information please refer
	to the COPYING file provided with the program.
	*/

#include <QComboBox>
#include <QEvent>
#include <QFontMetrics>
#include <QHeaderView>
#include <QLayout>
#include <QSignalBlocker>

#include "documentlogtypes.h"
#include "documentlogmanager.h"
#include "documentlogviewer.h"
#include "prefsmanager.h"


DocumentLogViewer::DocumentLogViewer(QWidget* parent)
	: DockPanelBase("DocumentLog", "panel-document-log", parent)
{
	m_contents = new QWidget(this);
	setupUi(m_contents);
	m_contents->layout()->setContentsMargins(4, 4, 4, 4);
	// The panel starts closed, without this it can open with no height
	setMinimumHeight(120);
	// Let the filters shrink, so that the panel fits in a side column
	for (QComboBox* comboBox : { sourceFilterComboBox, levelFilterComboBox })
	{
		comboBox->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
		comboBox->setMinimumContentsLength(5);
		comboBox->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
	}
	logTableWidget->setShowGrid(true);
	// Time, source and level only take the width they need, the message gets the rest
	// Measure the visible rows only, measuring all of them for each new entry is slow in a long log
	logTableWidget->horizontalHeader()->setResizeContentsPrecision(0);
	for (int column = 0; column < 3; ++column)
		logTableWidget->horizontalHeader()->setSectionResizeMode(column, QHeaderView::ResizeToContents);
	// Show the whole message: rows grow to fit the wrapped text, and adapt when a column changes width
	logTableWidget->setWordWrap(true);
	logTableWidget->setTextElideMode(Qt::ElideNone);
	logTableWidget->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
	logTableWidget->verticalHeader()->setDefaultAlignment(Qt::AlignHCenter | Qt::AlignTop);
	// Queued, as the table must finish its own resize first to get the right row heights
	connect(logTableWidget->horizontalHeader(), SIGNAL(sectionResized(int,int,int)), logTableWidget, SLOT(resizeRowsToContents()), Qt::QueuedConnection);
	updateTableStyle();
	languageChange();
	clearPushButton->setDisabled(true);
	//Hide temporary sample log file generation button
	samplePushButton->hide();
	samplePushButton->setDisabled(true);

	// The table has its own scroll bars, so the panel does not need any
	setWidget(m_contents, ads::CDockWidget::ForceNoScrollArea);
	m_contents->setAutoFillBackground(true);
}

void DocumentLogViewer::setFontSize()
{
	DockPanelBase::setFontSize();

	// The log is pure text so use a smaller size than the other panels. Set it on each widget, as
	// some platforms have their own font for tables, headers and buttons and do not inherit the size
	const int pointSize = qMax(8, PrefsManager::instance().appPrefs.uiPrefs.paletteFontSize - 2);
	const QList<QWidget*> widgets { sourceFilterlabel, sourceFilterComboBox, label, levelFilterComboBox,
		clearLevelPushButton, clearSourcePushButton, clearPushButton,
		logTableWidget, logTableWidget->horizontalHeader(), logTableWidget->verticalHeader() };
	for (QWidget* widget : widgets)
	{
		QFont widgetFont(widget->font());
		widgetFont.setPointSize(pointSize);
		widget->setFont(widgetFont);
	}

	const int rowHeight = QFontMetrics(logTableWidget->font()).height() + 6;
	logTableWidget->verticalHeader()->setMinimumSectionSize(rowHeight);
	logTableWidget->verticalHeader()->setDefaultSectionSize(rowHeight);
	logTableWidget->horizontalHeader()->setFixedHeight(rowHeight);
}

void DocumentLogViewer::changeEvent(QEvent* e)
{
	if (e->type() == QEvent::PaletteChange)
		updateTableStyle();
	DockPanelBase::changeEvent(e);
}

void DocumentLogViewer::updateTableStyle()
{
	// Draw all borders ourselves, native styles leave out some of the header and grid lines
	const QColor text = palette().color(QPalette::WindowText);
	const QColor window = palette().color(QPalette::Window);
	const QColor line((text.red() + 2 * window.red()) / 3, (text.green() + 2 * window.green()) / 3, (text.blue() + 2 * window.blue()) / 3);
	const QString styleSheet = QString(
		"QTableWidget { border: 1px solid %1; gridline-color: %1; }"
		"QHeaderView::section, QTableCornerButton::section { background: palette(window); border: 0px solid %1; border-right-width: 1px; border-bottom-width: 1px; padding: 0px 2px; }"
		).arg(line.name());
	if (logTableWidget->styleSheet() != styleSheet)
		logTableWidget->setStyleSheet(styleSheet);
}

void DocumentLogViewer::setManagerConnections()
{
	qRegisterMetaType<DocumentLogEntry>("DocumentLogEntry");
	connect(&DocumentLogManager::instance(), SIGNAL(logAdded(DocumentLogEntry)), this, SLOT(onLogAdded(DocumentLogEntry)), Qt::QueuedConnection);
	connect(&DocumentLogManager::instance(), SIGNAL(logCleared()), this, SLOT(onLogCleared()), Qt::QueuedConnection);
	connect(sourceFilterComboBox, SIGNAL(currentIndexChanged(int)), this, SLOT(filterSet()));
	connect(levelFilterComboBox, SIGNAL(currentIndexChanged(int)), this, SLOT(filterSet()));
	connect(clearPushButton, SIGNAL(clicked()), this, SLOT(clearLog()));
	connect(clearLevelPushButton, SIGNAL(clicked()), this, SLOT(clearSelectedLevel()));
	connect(clearSourcePushButton, SIGNAL(clicked()), this, SLOT(clearSelectedSource()));
	connect(samplePushButton, SIGNAL(clicked()), this, SLOT(addSampleData()));
}

void DocumentLogViewer::setDocument(const QString& docID)
{
	logTableWidget->setRowCount(0);
	clearPushButton->setEnabled(false);
	m_docID = docID;

	m_sources.clear();
	m_sources.append(tr("All"));
	QSignalBlocker sfcbBlocker(sourceFilterComboBox);
	sourceFilterComboBox->clear();
	sourceFilterComboBox->addItems(m_sources);

	m_lastShownSequence = 0;
	const QVector<DocumentLogEntry> entries = DocumentLogManager::instance().entries(docID);
	for (const auto& entry : entries)
	{
		addEntryRow(entry);
		m_lastShownSequence = qMax(m_lastShownSequence, entry.sequence);
	}
	updateClearButtons();
}

void DocumentLogViewer::languageChange()
{
	retranslateUi(m_contents);
	setWindowTitle(m_contents->windowTitle());

	levelStrings.clear();
	levelStrings.insert("All", tr("All", "Document log level all"));
	levelStrings.insert("Critical", tr("Critical", "Document log level critical"));
	levelStrings.insert("Debug", tr("Debug", "Document log level debug"));
	levelStrings.insert("Error", tr("Error", "Document log level error"));
	levelStrings.insert("Info", tr("Info", "Document log level info"));
	levelStrings.insert("Warning", tr("Warning", "Document log level warning"));

	levelFilterComboBox->clear();
	levelFilterComboBox->addItem(textForLevel(DocumentLogLevel::All), static_cast<int>(DocumentLogLevel::All));
	levelFilterComboBox->addItem(textForLevel(DocumentLogLevel::Debug), static_cast<int>(DocumentLogLevel::Debug));
	levelFilterComboBox->addItem(textForLevel(DocumentLogLevel::Info), static_cast<int>(DocumentLogLevel::Info));
	levelFilterComboBox->addItem(textForLevel(DocumentLogLevel::Critical), static_cast<int>(DocumentLogLevel::Critical));
	levelFilterComboBox->addItem(textForLevel(DocumentLogLevel::Error), static_cast<int>(DocumentLogLevel::Error));
	levelFilterComboBox->addItem(textForLevel(DocumentLogLevel::Warning), static_cast<int>(DocumentLogLevel::Warning));

	updateClearButtons();
}

void DocumentLogViewer::onLogAdded(const DocumentLogEntry& entry)
{
	// logAdded is queued: setDocument() may already have shown this entry, and
	// entries for other documents must not appear in this document's log
	if ((entry.docID != m_docID) || (entry.sequence <= m_lastShownSequence))
		return;
	m_lastShownSequence = entry.sequence;
	addEntryRow(entry);
}

void DocumentLogViewer::addEntryRow(const DocumentLogEntry& entry)
{
	int row = logTableWidget->rowCount();
	logTableWidget->insertRow(row);
	setEntryRow(row, entry);
	logTableWidget->resizeRowToContents(row);
	logTableWidget->scrollToBottom();

	if (!clearPushButton->isEnabled())
		clearPushButton->setDisabled(false);

	if (!m_sources.contains(entry.source))
	{
		m_sources.append(entry.source);
		m_sources.sort();
		// Keep the selected source when a new one is added to the list
		const QString currentSource(sourceFilterComboBox->currentText());
		QSignalBlocker sfcbBlocker(sourceFilterComboBox);
		sourceFilterComboBox->clear();
		sourceFilterComboBox->addItems(m_sources);
		sourceFilterComboBox->setCurrentText(currentSource.isEmpty() ? tr("All") : currentSource);
	}
}

void DocumentLogViewer::onLogCleared()
{
	const QString currentSource(sourceFilterComboBox->currentText());
	m_sources.clear();
	m_sources.append(tr("All"));
	const QVector<DocumentLogEntry> entries = DocumentLogManager::instance().entries(m_docID);
	for (const auto& entry : entries)
	{
		if (!m_sources.contains(entry.source))
			m_sources.append(entry.source);
	}
	m_sources.sort();
	{
		QSignalBlocker sfcbBlocker(sourceFilterComboBox);
		sourceFilterComboBox->clear();
		sourceFilterComboBox->addItems(m_sources);
		sourceFilterComboBox->setCurrentText(m_sources.contains(currentSource) ? currentSource : tr("All"));
	}
	filterSet();
}

void DocumentLogViewer::clearTable()
{
	logTableWidget->clearContents();
	for (int i = logTableWidget->rowCount(); i >= 0; i--)
		logTableWidget->removeRow(i);
	clearPushButton->setEnabled(false);
}

void DocumentLogViewer::clearLog()
{
	DocumentLogManager::instance().clear(m_docID);
}

void DocumentLogViewer::clearSelectedLevel()
{
	const auto level = static_cast<DocumentLogLevel>(levelFilterComboBox->currentData().toInt());
	if (level == DocumentLogLevel::All)
		return;
	levelFilterComboBox->setCurrentIndex(0);
	DocumentLogManager::instance().clearLevel(m_docID, level);
}

void DocumentLogViewer::clearSelectedSource()
{
	const QString source(sourceFilterComboBox->currentText());
	if (source == tr("All"))
		return;
	DocumentLogManager::instance().clearSource(m_docID, source);
}

void DocumentLogViewer::updateClearButtons()
{
	const QString source(sourceFilterComboBox->currentText());
	const bool hasSource = !source.isEmpty() && (source != tr("All"));
	clearSourcePushButton->setEnabled(hasSource);
	clearSourcePushButton->setToolTip(hasSource ? tr("Clear all entries from the source: %1").arg(source) : tr("Select a source at the top to clear all of its entries"));

	const bool hasLevel = static_cast<DocumentLogLevel>(levelFilterComboBox->currentData().toInt()) != DocumentLogLevel::All;
	clearLevelPushButton->setEnabled(hasLevel);
	clearLevelPushButton->setToolTip(hasLevel ? tr("Clear all entries with the level: %1").arg(levelFilterComboBox->currentText()) : tr("Select a level at the top to clear all of its entries"));
}

void DocumentLogViewer::filterSet()
{
	QString filterString(levelFilterComboBox->currentText());
	DocumentLogLevel l = DocumentLogLevel::All;
	if (filterString == levelStrings.value("Critical"))
		l = DocumentLogLevel::Critical;
	else if (filterString == levelStrings.value("Error"))
		l = DocumentLogLevel::Error;
	else if (filterString == levelStrings.value("Debug"))
		l = DocumentLogLevel::Debug;
	else if (filterString == levelStrings.value("Info"))
		l = DocumentLogLevel::Info;
	else if (filterString == levelStrings.value("Warning"))
		l = DocumentLogLevel::Warning;

	filterLogView(sourceFilterComboBox->currentText(), l);
	updateClearButtons();
}


void DocumentLogViewer::addSampleData()
{
	DocumentLogManager::instance().addLog(m_docID, DocumentLogLevel::Info, "System", "Application started");
	DocumentLogManager::instance().addLog(m_docID, DocumentLogLevel::Warning, "Network", "Connection slow");
	DocumentLogManager::instance().addLog(m_docID, DocumentLogLevel::Error, "Database", "Failed to open file");
	DocumentLogManager::instance().addLog(m_docID, DocumentLogLevel::Warning, "System", "Application started");
	DocumentLogManager::instance().addLog(m_docID, DocumentLogLevel::Error, "Network", "Connection slow");
	DocumentLogManager::instance().addLog(m_docID, DocumentLogLevel::Info, "Database", "Failed to open file");
	DocumentLogManager::instance().addLog(m_docID, DocumentLogLevel::Info, "Scripter", "Scripter could not find Tk/Tcl library");
}

void DocumentLogViewer::filterLogView(const QString& sourceFilter, DocumentLogLevel levelFilter)
{
	clearTable();
	int row = 0;
	const QVector<DocumentLogEntry> entries = DocumentLogManager::instance().entries(m_docID);
	for (const auto& entry : entries)
	{
		m_lastShownSequence = qMax(m_lastShownSequence, entry.sequence);
		if (sourceFilter != levelStrings.value("All") && sourceFilter != entry.source)
			continue;
		if (levelFilter != DocumentLogLevel::All && levelFilter != entry.level)
			continue;

		logTableWidget->insertRow(row);
		setEntryRow(row, entry);
		row++;
	}
	logTableWidget->resizeRowsToContents();
	logTableWidget->scrollToBottom();
	clearPushButton->setEnabled(logTableWidget->rowCount() > 0);
}

void DocumentLogViewer::setEntryRow(int row, const DocumentLogEntry& entry)
{
	logTableWidget->setItem(row, 0, new QTableWidgetItem(entry.timestamp.toString("hh:mm")));
	logTableWidget->setItem(row, 1, new QTableWidgetItem(entry.source));
	logTableWidget->setItem(row, 2, new QTableWidgetItem(textForLevel(entry.level)));

	// Long messages do not fit in the column, so show the whole message and its details as a tooltip
	auto* messageItem = new QTableWidgetItem(entry.message);
	QString toolTip = entry.message.toHtmlEscaped();
	if (!entry.details.isEmpty())
		toolTip += "<br><br>" + entry.details.toHtmlEscaped().replace('\n', "<br>");
	messageItem->setToolTip("<qt>" + toolTip + "</qt>");
	logTableWidget->setItem(row, 3, messageItem);

	// Messages can take several lines, keep the other columns level with the first one
	for (int column = 0; column < logTableWidget->columnCount(); ++column)
		logTableWidget->item(row, column)->setTextAlignment(Qt::AlignLeft | Qt::AlignTop);
}

QString DocumentLogViewer::textForLevel(DocumentLogLevel level)
{
	QString retVal;
	switch (level)
	{
		case DocumentLogLevel::Debug:
			retVal = levelStrings.value("Debug");
			break;
		case DocumentLogLevel::Info:
			retVal = levelStrings.value("Info");
			break;
		case DocumentLogLevel::Warning:
			retVal = levelStrings.value("Warning");
			break;
		case DocumentLogLevel::Error:
			retVal = levelStrings.value("Error");
			break;
		case DocumentLogLevel::Critical:
			retVal = levelStrings.value("Critical");
			break;
		case DocumentLogLevel::All:
			retVal = levelStrings.value("All");
			break;
		default:
			break;
	}
	return retVal;
}
