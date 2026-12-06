/*
Copyright (C) 2011 Elvis Stansvik <elvstone@gmail.com>

For general Scribus (>=1.3.2) copyright and licensing information please refer
to the COPYING file provided with the program. Following this notice may exist
a copyright and/or license notice that predates the release of Scribus 1.3.2
for which a new license (GPL+exception) is in place.
*/

#include <QMouseEvent>
#include <QKeyEvent>
#include <QPainter>
#include <QPointF>

#include "canvas.h"
#include "pageitem.h"
#include "pageitem_table.h"
#include "scribusdoc.h"
#include "scribusview.h"
#include "undomanager.h"

#include "canvasgesture_rowresize.h"

void RowResize::keyPressEvent(QKeyEvent* event)
{
	if (event->key() == Qt::Key_Escape)
	{
		// Cancel the resize.
		event->accept();
		m_view->stopGesture();
	}
	if (event->key() == Qt::Key_Shift)
	{
		// Re-copy row geometries since resizing behavior will change.
		m_rowHeights = table()->rowHeights();
		m_rowPositions = table()->rowPositions();
	}
}

void RowResize::keyReleaseEvent(QKeyEvent* event)
{
	if (event->key() == Qt::Key_Shift)
	{
		// Re-copy row geometries since resizing behavior will change.
		m_rowHeights = table()->rowHeights();
		m_rowPositions = table()->rowPositions();
	}
}

void RowResize::mouseReleaseEvent(QMouseEvent* event)
{
	event->accept();

	QPointF gridPoint = globalToTableGrid(event->globalPosition());

	// Perform the actual resize of the row.
	PageItem_Table::ResizeStrategy strategy;
	if (event->modifiers() & Qt::ShiftModifier)
		strategy = PageItem_Table::MoveFollowing;
	else
		strategy = PageItem_Table::ResizeFollowing;

	UndoTransaction activeTransaction;
	if (UndoManager::undoEnabled())
		activeTransaction = UndoManager::instance()->beginTransaction(table()->getUName(), table()->getUPixmap(), Um::TableRowHeight, QString(), Um::ITable);

	table()->doc()->dontResize = true;
	double requestedHeight = gridPoint.y() - table()->rowPosition(m_row);
	requestedHeight = qMax(requestedHeight, m_minRowHeight);
	table()->resizeRow(m_row, requestedHeight, strategy);

	if (strategy == PageItem_Table::MoveFollowing)
	{
		table()->adjustTableToFrame();
		table()->adjustFrameToTable();
	}
	table()->doc()->dontResize = false;
	table()->adjustFrameToTable();
	table()->doc()->setRedrawBounding(table());
	table()->update();

	if (activeTransaction)
		activeTransaction.commit();

	m_view->stopGesture();
}

void RowResize::mouseMoveEvent(QMouseEvent* event)
{
	event->accept();

	QPointF gridPoint = globalToTableGrid(event->globalPosition());

	double requestedHeight = gridPoint.y() - m_rowPositions.at(m_row);
	double actualHeight = 0.0;

	if (event->modifiers() & Qt::ShiftModifier)
		actualHeight = resizeRowMoveFollowing(requestedHeight);
	else
		actualHeight = resizeRowResizeFollowing(requestedHeight);

	// Display height tooltip.
	m_canvas->displayDoubleHUD(event->globalPosition(), tr("Height"), actualHeight);

	// Update canvas.
	m_canvas->update();
}

void RowResize::drawControls(QPainter* p)
{
	p->save();
	commonDrawControls(p, false);
	p->restore();

	// Paint the table outline using the changed row geometries.
	paintTableOutline(m_rowHeights, m_rowPositions,
		table()->columnWidths(), table()->columnPositions(), p);
}

void RowResize::setup(PageItem_Table* table, int row)
{
	Q_ASSERT(table);
	Q_ASSERT(row >= 0 && row < table->rows());

	setTable(table);
	m_row = row;

	// Cache the content-fit floors once -- text content can't change during
	// the drag, so there's no need to recompute every mouse move.
	bool hasContent = false;
	double natural = table->naturalRowHeight(row, &hasContent);
	m_minRowHeight = hasContent ? qMax(PageItem_Table::MinimumRowHeight, natural) : PageItem_Table::MinimumRowHeight;

	if (row < table->rows() - 1)
	{
		bool nextHasContent = false;
		double nextNatural = table->naturalRowHeight(row + 1, &nextHasContent);
		m_nextMinRowHeight = nextHasContent ? qMax(PageItem_Table::MinimumRowHeight, nextNatural) : PageItem_Table::MinimumRowHeight;
	}
	else
		m_nextMinRowHeight = PageItem_Table::MinimumRowHeight;

	// Make copies of the row geometries to be used during resize.
	m_rowHeights = table->rowHeights();
	m_rowPositions = table->rowPositions();
}

double RowResize::resizeRowMoveFollowing(double height)
{
	// Set row height.
	double newHeight = m_rowHeights[m_row] = qMax(m_minRowHeight, height);

	// Move following rows.
	double rowPosition = m_rowPositions.at(m_row);
	for (int row = m_row; row < m_rowPositions.size(); ++row)
	{
		m_rowPositions[row] = rowPosition;
		rowPosition += m_rowHeights.at(row);
	}

	return newHeight;
}

double RowResize::resizeRowResizeFollowing(double height)
{
	double oldHeight = m_rowHeights.at(m_row);
	double newHeight = 0.0;

	if (m_row < table()->rows() - 1)
	{
		// Following row exists, so height is bounded at both ends:
		//  - lower bound: this row's own content-fit floor,
		//  - upper bound: grow only until the following row hits its floor.
		double upperBound = oldHeight + m_rowHeights.at(m_row + 1) - m_nextMinRowHeight;
		if (upperBound < m_minRowHeight)
			upperBound = m_minRowHeight;
		newHeight = m_rowHeights[m_row] = qBound(m_minRowHeight, height, upperBound);

		// Resize/move following row.
		double heightChange = newHeight - oldHeight;
		m_rowPositions[m_row + 1] += heightChange;
		m_rowHeights[m_row + 1] -= heightChange;
	}
	else
	{
		// Last row, so height only bounded by this row's content-fit floor.
		newHeight = m_rowHeights[m_row] = qMax(m_minRowHeight, height);
	}

	return newHeight;
}
