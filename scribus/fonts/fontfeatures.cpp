/*
For general Scribus (>=1.3.2) copyright and licensing information please refer
to the COPYING file provided with the program. Following this notice may exist
a copyright and/or license notice that predates the release of Scribus 1.3.2
for which a new license (GPL+exception) is in place.
*/
#include "fontfeatures.h"

#include <QVector>

#include <harfbuzz/hb.h>
#include <harfbuzz/hb-ot.h>

#include "scface.h"
#include "scribuscore.h"

quint64 FontFeatures::NoFeatures               = 0;
quint64 FontFeatures::CommonLigatures          = 1;
quint64 FontFeatures::ContextualLigatures      = ((quint64) 1 << 1);
quint64 FontFeatures::DiscretionaryLigatures   = ((quint64) 1 << 2);
quint64 FontFeatures::HistoricalLigatures      = ((quint64) 1 << 3);
quint64 FontFeatures::SmallCaps                = ((quint64) 1 << 4);
quint64 FontFeatures::SmallCapsFromCaps        = ((quint64) 1 << 5);
quint64 FontFeatures::PetiteCaps               = ((quint64) 1 << 6);
quint64 FontFeatures::PetiteCapsFromCaps       = ((quint64) 1 << 7);
quint64 FontFeatures::UnicaseCaps              = ((quint64) 1 << 8);
quint64 FontFeatures::TiltingCaps              = ((quint64) 1 << 9);
quint64 FontFeatures::LiningNumerals           = ((quint64) 1 << 10);
quint64 FontFeatures::OldStyleNumerals         = ((quint64) 1 << 11);
quint64 FontFeatures::ProportionalNumeralWidth = ((quint64) 1 << 12);
quint64 FontFeatures::TabularNumeralWidth      = ((quint64) 1 << 13);
quint64 FontFeatures::DiagonalFractions        = ((quint64) 1 << 14);
quint64 FontFeatures::StackedFractions         = ((quint64) 1 << 15);
quint64 FontFeatures::Subscript                = ((quint64) 1 << 16);
quint64 FontFeatures::Superscript              = ((quint64) 1 << 17);
quint64 FontFeatures::Ordinals                 = ((quint64) 1 << 18);
quint64 FontFeatures::SlashedZero              = ((quint64) 1 << 19);
quint64 FontFeatures::StyleSet01               = ((quint64) 1 << 20);
quint64 FontFeatures::StyleSet02               = ((quint64) 1 << 21);
quint64 FontFeatures::StyleSet03               = ((quint64) 1 << 22);
quint64 FontFeatures::StyleSet04               = ((quint64) 1 << 23);
quint64 FontFeatures::StyleSet05               = ((quint64) 1 << 24);
quint64 FontFeatures::StyleSet06               = ((quint64) 1 << 25);
quint64 FontFeatures::StyleSet07               = ((quint64) 1 << 26);
quint64 FontFeatures::StyleSet08               = ((quint64) 1 << 27);
quint64 FontFeatures::StyleSet09               = ((quint64) 1 << 28);
quint64 FontFeatures::StyleSet10               = ((quint64) 1 << 29);
quint64 FontFeatures::StyleSet11               = ((quint64) 1 << 30);
quint64 FontFeatures::StyleSet12               = ((quint64) 1 << 31);
quint64 FontFeatures::StyleSet13               = ((quint64) 1 << 32);
quint64 FontFeatures::StyleSet14               = ((quint64) 1 << 33);
quint64 FontFeatures::StyleSet15               = ((quint64) 1 << 34);
quint64 FontFeatures::StyleSet16               = ((quint64) 1 << 35);
quint64 FontFeatures::StyleSet17               = ((quint64) 1 << 36);
quint64 FontFeatures::StyleSet18               = ((quint64) 1 << 37);
quint64 FontFeatures::StyleSet19               = ((quint64) 1 << 38);
quint64 FontFeatures::StyleSet20               = ((quint64) 1 << 39);
quint64 FontFeatures::ContextualAlternates     = ((quint64) 1 << 40);

quint64 FontFeatures::LigaturesMask = FontFeatures::CommonLigatures + FontFeatures::ContextualLigatures +
                                      FontFeatures::DiscretionaryLigatures + FontFeatures::HistoricalLigatures;

quint64 FontFeatures::CapsMask = FontFeatures::SmallCaps + FontFeatures::SmallCapsFromCaps +
                                 FontFeatures::PetiteCaps + FontFeatures::PetiteCapsFromCaps +
                                 FontFeatures::UnicaseCaps + FontFeatures::TiltingCaps;
quint64 FontFeatures::AllSmallCapsMask = FontFeatures::SmallCaps + FontFeatures::SmallCapsFromCaps;
quint64 FontFeatures::AllPetiteCapsMask = FontFeatures::PetiteCaps + FontFeatures::PetiteCapsFromCaps;

quint64 FontFeatures::GlyphPositionMask = FontFeatures::Subscript + FontFeatures::Superscript + FontFeatures::Ordinals;
quint64 FontFeatures::NumeralStyleMask = FontFeatures::LiningNumerals + FontFeatures::OldStyleNumerals;
quint64 FontFeatures::NumeralWidthMask = FontFeatures::ProportionalNumeralWidth + FontFeatures::TabularNumeralWidth;
quint64 FontFeatures::NumeralFractionsMask = FontFeatures::DiagonalFractions + FontFeatures::StackedFractions;

quint64 FontFeatures::StyleSetsMask = FontFeatures::StyleSet01 + FontFeatures::StyleSet02 + FontFeatures::StyleSet03 + FontFeatures::StyleSet04 + FontFeatures::StyleSet05 +
                                      FontFeatures::StyleSet06 + FontFeatures::StyleSet07 + FontFeatures::StyleSet08 + FontFeatures::StyleSet09 + FontFeatures::StyleSet10 +
	                                  FontFeatures::StyleSet11 + FontFeatures::StyleSet12 + FontFeatures::StyleSet13 + FontFeatures::StyleSet14 + FontFeatures::StyleSet15 +
	                                  FontFeatures::StyleSet16 + FontFeatures::StyleSet17 + FontFeatures::StyleSet18 + FontFeatures::StyleSet19 + FontFeatures::StyleSet20;

quint64 FontFeatures::fontFlagsFromList(const QStringList& features)
{
	quint64 flags = 0;

	for (int i = 0; i < features.count(); i++)
	{
		const QString& feature = features.at(i);

		if (feature == "liga")
			flags |= FontFeatures::CommonLigatures;
		else if (feature == "clig")
			flags |= FontFeatures::ContextualLigatures;
		else if (feature == "dlig")
			flags |= FontFeatures::DiscretionaryLigatures;
		else if (feature == "hlig")
			flags |= FontFeatures::HistoricalLigatures;

		else if (feature == "smcp")
			flags |= FontFeatures::SmallCaps;
		else if (feature == "c2sc")
			flags |= FontFeatures::SmallCapsFromCaps;
		else if (feature == "pcap")
			flags |= FontFeatures::PetiteCaps;
		else if (feature == "c2pc")
			flags |= FontFeatures::PetiteCapsFromCaps;
		else if (feature == "unic")
			flags |= FontFeatures::UnicaseCaps;
		else if (feature == "titl")
			flags |= FontFeatures::TiltingCaps;

		else if (feature == "lnum")
			flags |= FontFeatures::LiningNumerals;
		else if (feature == "onum")
			flags |= FontFeatures::OldStyleNumerals;

		else if (feature == "pnum")
			flags |= FontFeatures::ProportionalNumeralWidth;
		else if (feature == "tnum")
			flags |= FontFeatures::TabularNumeralWidth;

		else if (feature == "frac")
			flags |= FontFeatures::DiagonalFractions;
		else if (feature == "afrc")
			flags |= FontFeatures::StackedFractions;

		else if (feature == "subs")
			flags |= FontFeatures::Subscript;
		else if (feature == "sups")
			flags |= FontFeatures::Superscript;
		else if (feature == "ordn")
			flags |= FontFeatures::Ordinals;

		else if (feature == "zero")
			flags |= FontFeatures::SlashedZero;

		else if (feature == "ss01")
			flags |= FontFeatures::StyleSet01;
		else if (feature == "ss02")
			flags |= FontFeatures::StyleSet02;
		else if (feature == "ss03")
			flags |= FontFeatures::StyleSet03;
		else if (feature == "ss04")
			flags |= FontFeatures::StyleSet04;
		else if (feature == "ss05")
			flags |= FontFeatures::StyleSet05;
		else if (feature == "ss06")
			flags |= FontFeatures::StyleSet06;
		else if (feature == "ss07")
			flags |= FontFeatures::StyleSet07;
		else if (feature == "ss08")
			flags |= FontFeatures::StyleSet08;
		else if (feature == "ss09")
			flags |= FontFeatures::StyleSet09;
		else if (feature == "ss10")
			flags |= FontFeatures::StyleSet10;
		else if (feature == "ss11")
			flags |= FontFeatures::StyleSet11;
		else if (feature == "ss12")
			flags |= FontFeatures::StyleSet12;
		else if (feature == "ss13")
			flags |= FontFeatures::StyleSet13;
		else if (feature == "ss14")
			flags |= FontFeatures::StyleSet14;
		else if (feature == "ss15")
			flags |= FontFeatures::StyleSet15;
		else if (feature == "ss16")
			flags |= FontFeatures::StyleSet16;
		else if (feature == "ss17")
			flags |= FontFeatures::StyleSet17;
		else if (feature == "ss18")
			flags |= FontFeatures::StyleSet18;
		else if (feature == "ss19")
			flags |= FontFeatures::StyleSet19;
		else if (feature == "ss20")
			flags |= FontFeatures::StyleSet20;

		else if (feature == "calt")
			flags |= FontFeatures::ContextualAlternates;
	}

	return flags;
}

quint64 FontFeatures::textFlagsFromList(const QStringList& features)
{
	quint64 flags = 0;
	flags |= CommonLigatures;
	flags |= ContextualLigatures;
	flags |= ContextualAlternates;

	for (int i = 0; i < features.count(); i++)
	{
		const QString& feature = features.at(i);

		if (feature == "-liga")
			flags &= ~FontFeatures::CommonLigatures;
		else if (feature == "-clig")
			flags &= ~FontFeatures::ContextualLigatures;
		else if (feature == "-calt")
			flags &= ~FontFeatures::ContextualAlternates;
		else if (feature == "+dlig")
			flags |= FontFeatures::DiscretionaryLigatures;
		else if (feature == "+hlig")
			flags |= FontFeatures::HistoricalLigatures;

		else if (feature == "+smcp")
			flags |= FontFeatures::SmallCaps;
		else if (feature == "+c2sc")
			flags |= FontFeatures::SmallCapsFromCaps;
		else if (feature == "+pcap")
			flags |= FontFeatures::PetiteCaps;
		else if (feature == "+c2pc")
			flags |= FontFeatures::PetiteCapsFromCaps;
		else if (feature == "+unic")
			flags |= FontFeatures::UnicaseCaps;
		else if (feature == "+titl")
			flags |= FontFeatures::TiltingCaps;

		else if (feature == "+lnum")
			flags |= FontFeatures::LiningNumerals;
		else if (feature == "+onum")
			flags |= FontFeatures::OldStyleNumerals;

		else if (feature == "+pnum")
			flags |= FontFeatures::ProportionalNumeralWidth;
		else if (feature == "+tnum")
			flags |= FontFeatures::TabularNumeralWidth;

		else if (feature == "+frac")
			flags |= FontFeatures::DiagonalFractions;
		else if (feature == "+afrc")
			flags |= FontFeatures::StackedFractions;

		else if (feature == "+subs")
			flags |= FontFeatures::Subscript;
		else if (feature == "+sups")
			flags |= FontFeatures::Superscript;
		else if (feature == "+ordn")
			flags |= FontFeatures::Ordinals;

		else if (feature == "+zero")
			flags |= FontFeatures::SlashedZero;

		else if (feature == "+ss01")
			flags |= FontFeatures::StyleSet01;
		else if (feature == "+ss02")
			flags |= FontFeatures::StyleSet02;
		else if (feature == "+ss03")
			flags |= FontFeatures::StyleSet03;
		else if (feature == "+ss04")
			flags |= FontFeatures::StyleSet04;
		else if (feature == "+ss05")
			flags |= FontFeatures::StyleSet05;
		else if (feature == "+ss06")
			flags |= FontFeatures::StyleSet06;
		else if (feature == "+ss07")
			flags |= FontFeatures::StyleSet07;
		else if (feature == "+ss08")
			flags |= FontFeatures::StyleSet08;
		else if (feature == "+ss09")
			flags |= FontFeatures::StyleSet09;
		else if (feature == "+ss10")
			flags |= FontFeatures::StyleSet10;
		else if (feature == "+ss11")
			flags |= FontFeatures::StyleSet11;
		else if (feature == "+ss12")
			flags |= FontFeatures::StyleSet12;
		else if (feature == "+ss13")
			flags |= FontFeatures::StyleSet13;
		else if (feature == "+ss14")
			flags |= FontFeatures::StyleSet14;
		else if (feature == "+ss15")
			flags |= FontFeatures::StyleSet15;
		else if (feature == "+ss16")
			flags |= FontFeatures::StyleSet16;
		else if (feature == "+ss17")
			flags |= FontFeatures::StyleSet17;
		else if (feature == "+ss18")
			flags |= FontFeatures::StyleSet18;
		else if (feature == "+ss19")
			flags |= FontFeatures::StyleSet19;
		else if (feature == "+ss20")
			flags |= FontFeatures::StyleSet20;
	}

	return flags;
}


QStringList FontFeatures::textFeaturesFromFlags(quint64 flags)
{
	QStringList features;

	if ((flags & FontFeatures::CommonLigatures) == 0)
		features << "-liga";
	if ((flags & FontFeatures::ContextualLigatures) == 0)
		features << "-clig";
	if ((flags & FontFeatures::ContextualAlternates) == 0)
		features << "-calt";
	if (flags & FontFeatures::DiscretionaryLigatures)
		features << "+dlig";
	if (flags & FontFeatures::HistoricalLigatures)
		features << "+hlig";

	if (flags & FontFeatures::SmallCaps)
		features << "+smcp";
	if (flags & FontFeatures::SmallCapsFromCaps)
		features << "+c2sc";
	if (flags & FontFeatures::PetiteCaps)
		features << "+pcap";
	if (flags & FontFeatures::PetiteCapsFromCaps)
		features << "+c2pc";
	if (flags & FontFeatures::UnicaseCaps)
		features << "+unic";
	if (flags & FontFeatures::TiltingCaps)
		features << "+titl";

	if (flags & FontFeatures::LiningNumerals)
		features << "+lnum";
	if (flags & FontFeatures::OldStyleNumerals)
		features << "+onum";

	if (flags & FontFeatures::ProportionalNumeralWidth)
		features << "+pnum";
	if (flags & FontFeatures::TabularNumeralWidth)
		features << "+tnum";

	if (flags & FontFeatures::DiagonalFractions)
		features << "+frac";
	if (flags & FontFeatures::StackedFractions)
		features << "+afrc";

	if (flags & FontFeatures::Subscript)
		features << "+subs";
	if (flags & FontFeatures::Superscript)
		features << "+sups";
	if (flags & FontFeatures::Ordinals)
		features << "+ordn";

	if (flags & FontFeatures::SlashedZero)
		features << "+zero";

	if (flags & FontFeatures::StyleSet01)
		features << "+ss01";
	if (flags & FontFeatures::StyleSet02)
		features << "+ss02";
	if (flags & FontFeatures::StyleSet03)
		features << "+ss03";
	if (flags & FontFeatures::StyleSet04)
		features << "+ss04";
	if (flags & FontFeatures::StyleSet05)
		features << "+ss05";
	if (flags & FontFeatures::StyleSet06)
		features << "+ss06";
	if (flags & FontFeatures::StyleSet07)
		features << "+ss07";
	if (flags & FontFeatures::StyleSet08)
		features << "+ss08";
	if (flags & FontFeatures::StyleSet09)
		features << "+ss09";
	if (flags & FontFeatures::StyleSet10)
		features << "+ss10";
	if (flags & FontFeatures::StyleSet11)
		features << "+ss11";
	if (flags & FontFeatures::StyleSet12)
		features << "+ss12";
	if (flags & FontFeatures::StyleSet13)
		features << "+ss13";
	if (flags & FontFeatures::StyleSet14)
		features << "+ss14";
	if (flags & FontFeatures::StyleSet15)
		features << "+ss15";
	if (flags & FontFeatures::StyleSet16)
		features << "+ss16";
	if (flags & FontFeatures::StyleSet17)
		features << "+ss17";
	if (flags & FontFeatures::StyleSet18)
		features << "+ss18";
	if (flags & FontFeatures::StyleSet19)
		features << "+ss19";
	if (flags & FontFeatures::StyleSet20)
		features << "+ss20";

	return features;
}

QString FontFeatures::featureTag(const QString& textFeature)
{
	QString tag = textFeature.trimmed();
	if (tag.startsWith('+') || tag.startsWith('-'))
		tag.remove(0, 1);
	return tag.left(4);
}

QStringList FontFeatures::otherTextFeatures(const QStringList& features)
{
	const quint64 defaultFlags = textFlagsFromList(QStringList());
	QStringList others;
	for (const QString& feature : features)
	{
		if (!feature.isEmpty() && textFlagsFromList(QStringList(feature)) == defaultFlags)
			others << feature;
	}
	return others;
}

QStringList FontFeatures::mergeTextFeatures(const QStringList& features, const QStringList& others)
{
	QStringList tags;
	for (const QString& feature : features)
		tags << featureTag(feature);

	QStringList merged(features);
	for (const QString& other : others)
	{
		if (!tags.contains(featureTag(other)))
			merged << other;
	}
	return merged;
}

static QString nameFromFont(hb_face_t* hbFace, hb_ot_name_id_t nameId)
{
	const QByteArray guiLanguage = ScCore->getGuiLanguage().toLatin1();
	hb_language_t language = hb_language_from_string(guiLanguage.constData(), guiLanguage.length());

	unsigned int length = hb_ot_name_get_utf16(hbFace, nameId, language, nullptr, nullptr);
	if (length == 0)
	{
		language = hb_language_from_string("en", -1);
		length = hb_ot_name_get_utf16(hbFace, nameId, language, nullptr, nullptr);
	}
	if (length == 0)
	{
		unsigned int count = 0;
		const hb_ot_name_entry_t* entries = hb_ot_name_list_names(hbFace, &count);
		for (unsigned int i = 0; i < count && length == 0; ++i)
		{
			if (entries[i].name_id != nameId)
				continue;
			language = entries[i].language;
			length = hb_ot_name_get_utf16(hbFace, nameId, language, nullptr, nullptr);
		}
	}
	if (length == 0)
		return QString();

	// room for the null HarfBuzz adds at the end
	QVector<uint16_t> buffer(length + 1);
	unsigned int size = buffer.size();
	hb_ot_name_get_utf16(hbFace, nameId, language, &size, buffer.data());
	return QString::fromUtf16(reinterpret_cast<const char16_t*>(buffer.constData()), size).simplified();
}

QString FontFeatures::fontFeatureName(const ScFace& face, const QString& tag)
{
	hb_font_t* hbFont = reinterpret_cast<hb_font_t*>(face.hbFont());
	if (!hbFont)
		return QString();
	hb_face_t* hbFace = hb_font_get_face(hbFont);
	const hb_tag_t hbTag = hb_tag_from_string(tag.toLatin1().constData(), tag.length());

	unsigned int count = hb_ot_layout_table_get_feature_tags(hbFace, HB_OT_TAG_GSUB, 0, nullptr, nullptr);
	QVector<hb_tag_t> tags(count);
	hb_ot_layout_table_get_feature_tags(hbFace, HB_OT_TAG_GSUB, 0, &count, tags.data());

	// a font lists the feature once per script, not always with a name each time
	for (unsigned int i = 0; i < count; ++i)
	{
		if (tags.at(i) != hbTag)
			continue;
		hb_ot_name_id_t labelId = HB_OT_NAME_ID_INVALID;
		if (!hb_ot_layout_feature_get_name_ids(hbFace, HB_OT_TAG_GSUB, i, &labelId, nullptr, nullptr, nullptr, nullptr))
			continue;
		if (labelId == HB_OT_NAME_ID_INVALID)
			continue;
		const QString name = nameFromFont(hbFace, labelId);
		if (!name.isEmpty())
			return name;
	}
	return QString();
}
