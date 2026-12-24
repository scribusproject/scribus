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

#ifndef DOCUMENTLOGVIEWER_H
#define DOCUMENTLOGVIEWER_H

#include "documentlogtypes.h"
#include "scribusapi.h"
#include "ui/docks/dock_panelbase.h"
#include "ui_documentlogviewerbase.h"

class DocumentLogManager;

class SCRIBUS_API DocumentLogViewer : public DockPanelBase, public Ui::DocumentLogViewerBase
{
	Q_OBJECT
	public:
		explicit DocumentLogViewer(QWidget* parent = nullptr);
		void setManagerConnections();
		void setDocument(const QString& docID);

	public slots:
		void setFontSize() override;
		void languageChange();

	protected:
		void changeEvent(QEvent* e) override;

	private slots:
		void onLogAdded(const DocumentLogEntry& entry);
		void onLogCleared();
		void clearLog();
		void clearSelectedLevel();
		void clearSelectedSource();
		void updateClearButtons();
		void filterSet();
		void addSampleData();

	private:
		void updateTableStyle();
		void clearTable();
		void addEntryRow(const DocumentLogEntry& entry);
		void setEntryRow(int row, const DocumentLogEntry& entry);
		void filterLogView(const QString& sourceFilter, DocumentLogLevel levelFilter);
		QString textForLevel(DocumentLogLevel level);

		QWidget* m_contents {nullptr};
		QString m_docID;
		quint64 m_lastShownSequence { 0 }; // sequence of the newest entry in the table
		QStringList m_sources;
		QMap<QString, QString> levelStrings;
};
#endif // DOCUMENTLOGVIEWER_H
