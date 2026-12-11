/*
For general Scribus copyright and licensing information please refer
to the COPYING file provided with the program.
*/

#ifndef PALETTELOADER_COREL_XML_H
#define PALETTELOADER_COREL_XML_H

#include <QHash>
#include <QSet>
#include <QString>

#include "paletteloader.h"
#include "sccolor.h"

class QDomElement;

class PaletteLoader_Corel_xml : public PaletteLoader
{
	public:
		PaletteLoader_Corel_xml() = default;

		// Examine the passed file and test to see whether it appears to be
		// loadable with this loader. This test must be quick and simple.
		// It need not verify a file, just confirm that it looks like a
		// supported file type
		bool isFileSupported(const QString& fileName) const override;

		// Import colors from specified file
		bool importFile(const QString& fileName, bool merge) override;

	private:
		struct SpotColor
		{
				ScColor color;
				bool process { false };
		};

		QHash<QString, SpotColor> m_spotColors;
		QHash<QString, QString> m_strings;
		QSet<QString> m_importedNames;

		void readColorSpaces(const QDomElement& elem);
		void readLocalization(const QDomElement& elem);
		void readPage(const QDomElement& elem);
		bool readColor(const QDomElement& elem, ScColor& color) const;
};

#endif
