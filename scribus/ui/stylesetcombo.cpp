/*
For general Scribus (>=1.3.2) copyright and licensing information please refer
to the COPYING file provided with the program. Following this notice may exist
a copyright and/or license notice that predates the release of Scribus 1.3.2
for which a new license (GPL+exception) is in place.
*/
#include "stylesetcombo.h"

#include <QEvent>

#include "fonts/fontfeatures.h"
#include "fonts/scface.h"

static bool isStyleSet(const QString& feature)
{
	const QString tag = FontFeatures::featureTag(feature);
	bool isNumber = false;
	tag.mid(2).toInt(&isNumber);
	return tag.startsWith("ss") && isNumber;
}

StyleSetCombo::StyleSetCombo(QWidget* parent) : QComboBox(parent)
{
	setSizeAdjustPolicy(QComboBox::AdjustToContents);
	addItem(QString(), QString());
	setEnabled(false);
	languageChange();
}

void StyleSetCombo::changeEvent(QEvent* e)
{
	if (e->type() == QEvent::LanguageChange)
		languageChange();
	QComboBox::changeEvent(e);
}

void StyleSetCombo::languageChange()
{
	setItemText(0, tr("Default"));
	setPlaceholderText(tr("Several sets"));
	setToolTip(tr("Stylistic set of the font used for the text"));
}

void StyleSetCombo::setFace(const ScFace& face)
{
	if (m_faceName == face.scName())
		return;
	m_faceName = face.scName();

	while (count() > 1)
		removeItem(1);
	const QStringList fontFeatures = face.fontFeatures();
	for (int i = 1; i <= 20; ++i)
	{
		const QString tag = QString("ss%1").arg(i, 2, 10, QChar('0'));
		if (!fontFeatures.contains(tag))
			continue;
		const QString name = FontFeatures::fontFeatureName(face, tag);
		addItem(name.isEmpty() ? tr("Set %1").arg(i) : name, tag);
	}
	setEnabled(count() > 1);
}

void StyleSetCombo::setFontFeatures(const QString& features)
{
	m_features = features.split(',', Qt::SkipEmptyParts);

	QList<int> sets;
	for (const QString& feature : std::as_const(m_features))
	{
		const int index = findData(FontFeatures::featureTag(feature));
		if (index > 0 && !feature.startsWith('-'))
			sets << index;
	}
	// several sets can be on at once from the OpenType features
	if (sets.count() > 1)
		setCurrentIndex(-1);
	else
		setCurrentIndex(sets.value(0, 0));
}

QString StyleSetCombo::fontFeatures() const
{
	QStringList features;
	for (const QString& feature : m_features)
	{
		if (!isStyleSet(feature))
			features << feature;
	}
	if (!styleSet().isEmpty())
		features << "+" + styleSet();
	return features.join(',');
}
