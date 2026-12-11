/*
For general Scribus copyright and licensing information please refer
to the COPYING file provided with the program.
*/

#include <QByteArray>
#include <QColor>
#include <QDomDocument>
#include <QDomElement>
#include <QFile>
#include <QFileInfo>
#include <QList>
#include <QXmlStreamReader>

#include "paletteloader_corel_xml.h"
#include "sccolor.h"
#include "util.h"

bool PaletteLoader_Corel_xml::isFileSupported(const QString& fileName) const
{
	QFileInfo fi(fileName);
	if (fi.suffix().toLower() != "xml")
		return false;

	QFile file(fileName);
	if (!file.open(QIODevice::ReadOnly))
		return false;

	// Only the first two elements are read, a Corel palette has a <palette guid=...>
	// root whose first child is <colorspaces> or <colors>
	QXmlStreamReader reader(&file);
	if (!reader.readNextStartElement())
		return false;
	if (reader.name() != QLatin1String("palette") || !reader.attributes().hasAttribute("guid"))
		return false;
	if (!reader.readNextStartElement())
		return false;
	return (reader.name() == QLatin1String("colorspaces") || reader.name() == QLatin1String("colors"));
}

bool PaletteLoader_Corel_xml::importFile(const QString& fileName, bool /*merge*/)
{
	QByteArray docBytes;
	loadRawText(fileName, docBytes);
	QDomDocument docu("scridoc");
	if (!docu.setContent(docBytes))
		return false;

	QDomElement root = docu.documentElement();
	if (root.tagName() != "palette")
		return false;

	m_spotColors.clear();
	m_strings.clear();
	m_importedNames.clear();
	qsizetype oldCount = m_colors->count();

	// Color spaces and names may be defined after the colors that use them
	for (QDomElement elem = root.firstChildElement(); !elem.isNull(); elem = elem.nextSiblingElement())
	{
		if (elem.tagName() == "colorspaces")
			readColorSpaces(elem);
		else if (elem.tagName() == "localization")
			readLocalization(elem);
	}

	QDomElement colors = root.firstChildElement("colors");
	for (QDomElement page = colors.firstChildElement("page"); !page.isNull(); page = page.nextSiblingElement("page"))
		readPage(page);

	return (m_colors->count() != oldCount);
}

void PaletteLoader_Corel_xml::readColorSpaces(const QDomElement& elem)
{
	// Preferred definition of a named color, best first
	static const QStringList models = { "CMYK", "LAB", "sRGB", "RGB", "AdobeRGB", "HksRGB", "Gray" };

	for (QDomElement cs = elem.firstChildElement("cs"); !cs.isNull(); cs = cs.nextSiblingElement("cs"))
	{
		QString csName = cs.attribute("name");
		if (csName.isEmpty())
			continue;

		// Models not in the list rank last, a rank past that means nothing usable was found
		const qsizetype noColor = models.count() + 1;
		qsizetype bestRank = noColor;
		SpotColor spot;
		for (QDomElement color = cs.firstChildElement("color"); !color.isNull(); color = color.nextSiblingElement("color"))
		{
			qsizetype rank = models.indexOf(color.attribute("cs"));
			if (rank < 0)
				rank = models.count();
			if (rank >= bestRank)
				continue;

			ScColor csColor;
			if (!readColor(color, csColor))
				continue;
			spot.color = csColor;
			bestRank = rank;
		}
		if (bestRank == noColor)
			continue;

		spot.process = (cs.attribute("process") == "true");
		m_spotColors.insert(csName, spot);
	}
}

void PaletteLoader_Corel_xml::readLocalization(const QDomElement& elem)
{
	for (QDomElement res = elem.firstChildElement("resource"); !res.isNull(); res = res.nextSiblingElement("resource"))
	{
		QDomElement en = res.firstChildElement("EN");
		if (!en.isNull())
			m_strings.insert(res.attribute("id"), en.text());
	}
}

void PaletteLoader_Corel_xml::readPage(const QDomElement& elem)
{
	for (QDomElement color = elem.firstChildElement("color"); !color.isNull(); color = color.nextSiblingElement("color"))
	{
		QString csName = color.attribute("cs");
		QString name = color.attribute("name");
		if (name.isEmpty())
			name = m_strings.value(color.attribute("resid"));

		ScColor lf;
		if (m_spotColors.contains(csName))
		{
			const SpotColor& spot = m_spotColors[csName];
			lf = spot.color;
			double tint = color.attribute("tints", "1").toDouble();
			if ((tint < 1.0) && (lf.getColorModel() == colorModelCMYK))
			{
				double c, m, y, k;
				lf.getCMYK(&c, &m, &y, &k);
				lf.setColorF(c * tint, m * tint, y * tint, k * tint);
			}
			lf.setSpotColor(!spot.process);
			if (name.isEmpty())
				name = csName;
		}
		else if (!readColor(color, lf))
			continue;

		if (name.isEmpty())
			name = lf.name();

		// Some palettes reuse a name for different colors, keep them all
		if (m_importedNames.contains(name) && !(m_colors->value(name) == lf))
		{
			QString baseName = name;
			int i = 2;
			do
				name = QString("%1 #%2").arg(baseName).arg(i++);
			while (m_colors->contains(name));
		}
		m_importedNames.insert(m_colors->tryAddColor(name, lf));
	}
}

bool PaletteLoader_Corel_xml::readColor(const QDomElement& elem, ScColor& color) const
{
	QString cs = elem.attribute("cs");
	QStringList tintStrings = elem.attribute("tints").split(',');
	QList<double> t;
	for (const QString& s : tintStrings)
		t.append(qBound(0.0, s.toDouble(), 1.0));

	color.setSpotColor(false);
	color.setRegistrationColor(false);

	if (cs == "CMYK" && t.count() >= 4)
		color.setColorF(t[0], t[1], t[2], t[3]);
	else if (cs == "CMY" && t.count() >= 3)
		color.setColorF(t[0], t[1], t[2], 0.0);
	else if ((cs == "RGB" || cs == "sRGB" || cs == "AdobeRGB" || cs == "HksRGB") && t.count() >= 3)
		color.setRgbColorF(t[0], t[1], t[2]);
	else if (cs == "LAB" && t.count() >= 3)
		color.setLabColor(t[0] * 100.0, t[1] * 255.0 - 128.0, t[2] * 255.0 - 128.0);
	else if (cs == "Gray" && t.count() >= 1)
		color.setColorF(0.0, 0.0, 0.0, 1.0 - t[0]);
	else if (cs == "HSB" && t.count() >= 3)
		color.fromQColor(QColor::fromHsvF(t[0], t[1], t[2]));
	else if (cs == "HLS" && t.count() >= 3)
		color.fromQColor(QColor::fromHslF(t[0], t[2], t[1]));
	else if (cs == "Registration")
	{
		color.setColorF(1.0, 1.0, 1.0, 1.0);
		color.setRegistrationColor(true);
	}
	else
		return false;

	return true;
}
