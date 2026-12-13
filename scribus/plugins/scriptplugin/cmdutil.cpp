/*
For general Scribus (>=1.3.2) copyright and licensing information please refer
to the COPYING file provided with the program. Following this notice may exist
a copyright and/or license notice that predates the release of Scribus 1.3.2
for which a new license (GPL+exception) is in place.
*/

#include "cmdutil.h"
#include "prefsmanager.h"
#include "pyesstring.h"
#include "resourcecollection.h"
#include "scpage.h"
#include "scribuscore.h"
#include "scribusdoc.h"
#include "scribusview.h"
#include "selection.h"
#include "tableborder.h"
#include "units.h"

#include <QHash>
#include <QMap>
#include <QPointer>

namespace
{
struct CachedPageItem
{
	QPointer<PageItem> item;
	int index { -1 };
};

PageItem* findPageItemByName(const ScribusDoc* currentDoc, const QString& name)
{
	if (!currentDoc || !currentDoc->Items || name.isEmpty())
		return nullptr;

	// Name lookups from scripts were a linear scan of Items, which made scripts that
	// address many items by name quadratic. Cache the item and its position in Items
	static QHash<QString, CachedPageItem> s_itemCache;
	static const ScribusDoc* s_cachedDoc = nullptr;
	static const QList<PageItem*>* s_cachedItems = nullptr;

	if (currentDoc != s_cachedDoc || currentDoc->Items != s_cachedItems)
	{
		s_itemCache.clear();
		s_cachedDoc = currentDoc;
		s_cachedItems = currentDoc->Items;
	}

	auto it = s_itemCache.constFind(name);
	if (it != s_itemCache.constEnd())
	{
		PageItem* cached = it.value().item.data();
		int idx = it.value().index;
		// The item must still be at the same position in Items and still have the same name
		if (cached != nullptr
			&& idx >= 0
			&& idx < currentDoc->Items->count()
			&& currentDoc->Items->at(idx) == cached
			&& cached->itemName() == name)
		{
			return cached;
		}
		s_itemCache.remove(name);
	}

	for (int i = 0; i < currentDoc->Items->count(); ++i)
	{
		PageItem* item = currentDoc->Items->at(i);
		if (item->itemName() == name)
		{
			// Entries for deleted or renamed items are only dropped when looked up again
			if (s_itemCache.size() > 2 * currentDoc->Items->count() + 1024)
				s_itemCache.clear();
			s_itemCache.insert(name, { QPointer<PageItem>(item), i });
			return item;
		}
	}
	return nullptr;
}
}

/// Convert a value in points to a value in the current document units
double PointToValue(double Val)
{
	return pts2value(Val, ScCore->primaryMainWindow()->doc->unitIndex());
}

/// Convert a value in the current document units to a value in points
double ValueToPoint(double Val)
{
	return value2pts(Val, ScCore->primaryMainWindow()->doc->unitIndex());
}

/// Convert an X coordinate part in page units to a document coordinate
/// in system units.
double pageUnitXToDocX(double pageUnitX)
{
	return ValueToPoint(pageUnitX) + ScCore->primaryMainWindow()->doc->currentPage()->xOffset();
}

// Convert doc units to page units
double docUnitXToPageX(double pageUnitX)
{
	return PointToValue(pageUnitX - ScCore->primaryMainWindow()->doc->currentPage()->xOffset());
}

/// Convert a Y coordinate part in page units to a document coordinate
/// in system units. The document coordinates have their origin somewhere
/// up and left of the first page, where page coordinates have their
/// origin on the top left of the current page.
double pageUnitYToDocY(double pageUnitY)
{
	return ValueToPoint(pageUnitY) + ScCore->primaryMainWindow()->doc->currentPage()->yOffset();
}

double docUnitYToPageY(double pageUnitY)
{
	return PointToValue(pageUnitY - ScCore->primaryMainWindow()->doc->currentPage()->yOffset());
}

PageItem *GetItem(const QString& name)
{
	ScribusDoc* currentDoc = ScCore->primaryMainWindow()->doc;
	if (!name.isEmpty())
		return findPageItemByName(currentDoc, name);
	if (!currentDoc->m_Selection->isEmpty())
		return currentDoc->m_Selection->itemAt(0);
	return nullptr;
}

void ReplaceColor(const QString& col, const QString& rep)
{
	QMap<QString, QString> colorMap;
	colorMap.insert(col, rep);

	ResourceCollection colorRsc;
	colorRsc.mapColor(col, rep);

	if (!ScCore->primaryMainWindow()->HaveDoc)
		return;
	ScribusDoc* doc = ScCore->primaryMainWindow()->doc;

	// Update tools colors
	PrefsManager::replaceToolColors(doc->itemToolPrefs(), colorRsc.colors());
	// Update objects and styles colors
	doc->replaceNamedResources(colorRsc);
	// Temporary code until LineStyle is effectively used
	doc->replaceLineStyleColors(colorMap);
}

/* 04/07/10 returns selection if is not name specified  pv  */
PageItem* GetUniqueItem(const QString& name)
{
	if (name.isEmpty())
	{
		if (!ScCore->primaryMainWindow()->doc->m_Selection->isEmpty())
			return ScCore->primaryMainWindow()->doc->m_Selection->itemAt(0);
		PyErr_SetString(NoValidObjectError, QString("Cannot use empty string for object name when there is no selection").toUtf8().constData());
		return nullptr;
	}
	return getPageItemByName(name);
}

PageItem* getPageItemByName(const QString& name)
{
	if (name.isEmpty())
	{
		PyErr_SetString(PyExc_ValueError, QString("Cannot accept empty name for pageitem").toUtf8().constData());
		return nullptr;
	}

	const ScribusDoc* currentDoc = ScCore->primaryMainWindow()->doc;
	if (PageItem* item = findPageItemByName(currentDoc, name))
		return item;

	PyErr_SetString(NoValidObjectError, QString("Object not found").toUtf8().constData());
	return nullptr;
}


/*!
 * Checks to see if a pageItem named 'name' exists and return true
 * if it does exist. Returns false if there is no such object, or
 * if the empty string ("") is passed.
 */
bool ItemExists(const QString& name)
{
	if (name.isEmpty())
		return false;

	const ScribusDoc* currentDoc = ScCore->primaryMainWindow()->doc;
	return findPageItemByName(currentDoc, name) != nullptr;
}

/*!
 * Checks to see if there is a document open.
 * If there is an open document, returns true.
 * If there is no open document, sets a Python
 * exception and returns false.
 * 2004-10-27 Craig Ringer
 */
bool checkHaveDocument()
{
	if (ScCore->primaryMainWindow()->HaveDoc)
		return true;
	// Caller is required to check for false return from this function
	// and return nullptr.
	PyErr_SetString(NoDocOpenError, QString("Command does not make sense without an open document").toUtf8().constData());
	return false;
}

bool checkValidPageNumber(int page)
{
	const auto numPages = ScCore->primaryMainWindow()->doc->Pages->count();
	if (page < 0 || page >= numPages)
	{
		PyErr_SetString(PyExc_ValueError, QObject::tr("%1 is not a valid page number.", "python error").arg(page).toUtf8().constData());
		return false;
	}
	return true;
}

QStringList getSelectedItemsByName()
{
	return ScCore->primaryMainWindow()->doc->m_Selection->getSelectedItemsByName();
}

bool setSelectedItemsByName(const QStringList& itemNames)
{
	ScribusDoc* currentDoc =  ScCore->primaryMainWindow()->doc;
	ScribusView* currentView = ScCore->primaryMainWindow()->view;

	currentView->deselectItems();

	// For each named item
	for (const QString& itemName : itemNames)
	{
		// Search for the named item
		PageItem* item = findPageItemByName(currentDoc, itemName);
		if (!item)
			return false;
		// And select it
		currentView->selectItem(item);
	}
	return true;
}

TableBorder parseBorder(PyObject* borderLines, bool* ok)
{
	TableBorder border;

	if (!PyList_Check(borderLines))
	{
		PyErr_SetString(PyExc_ValueError, QObject::tr("Expected a list of border lines", "python error").toUtf8().constData());
		*ok = false;
		return border;
	}

	// Get the sequence of border lines.
	PyObject* borderLinesList = PySequence_List(borderLines);
	if (borderLinesList == nullptr)
	{
		PyErr_SetString(PyExc_ValueError, QObject::tr("Expected a list of border lines", "python error").toUtf8().constData());
		*ok = false;
		return border;
	}

	// Parse each tuple describing a border line and append it to the border.
	Py_ssize_t nBorderLines = PyList_Size(borderLinesList);
	for (Py_ssize_t i = 0; i < nBorderLines; ++i)
	{
		double width = 0.0;
		double shade = 100.0;
		int style;
		PyESString color;
		PyObject* props = PyList_GET_ITEM(borderLinesList, i);
		if (!PyArg_ParseTuple(props, "dies|d", &width, &style, "utf-8", color.ptr(), &shade))
		{
			PyErr_SetString(PyExc_ValueError, QObject::tr("Border lines are specified as (width,style,color,shade) tuples", "python error").toUtf8().constData());
			*ok = false;
			return border;
		}
		if (width <= 0.0)
		{
			PyErr_SetString(PyExc_ValueError, QObject::tr("Border line width must be > 0.0", "python error").toUtf8().constData());
			*ok = false;
			return border;
		}
		border.addBorderLine(TableBorderLine(width, static_cast<Qt::PenStyle>(style), QString::fromUtf8(color.c_str()), shade));
	}
	Py_DECREF(borderLinesList);

	*ok = true;
	return border;
}

QString PyUnicode_asQString(PyObject* arg)
{
	const char* utf8Str = PyUnicode_AsUTF8(arg);
	if (!utf8Str)
		return QString();
	return QString::fromUtf8(utf8Str);
}

