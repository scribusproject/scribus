/*
For general Scribus (>=1.3.2) copyright and licensing information please refer
to the COPYING file provided with the program. Following this notice may exist
a copyright and/or license notice that predates the release of Scribus 1.3.2
for which a new license (GPL+exception) is in place.
*/
#ifndef STYLESETCOMBO_H
#define STYLESETCOMBO_H

#include <QComboBox>
#include <QString>
#include <QStringList>

#include "scribusapi.h"

class QEvent;
class ScFace;

/// Lists the stylistic sets of a font by the names the font gives them
class SCRIBUS_API StyleSetCombo : public QComboBox
{
	Q_OBJECT

public:
	StyleSetCombo(QWidget* parent = nullptr);

	void setFace(const ScFace& face);
	void setFontFeatures(const QString& features);
	/// The features last set, with the chosen set in place of any other set
	QString fontFeatures() const;
	QString styleSet() const { return currentData().toString(); }

protected:
	void changeEvent(QEvent* e) override;

private:
	void languageChange();

	QString m_faceName;
	QStringList m_features;
};

#endif
