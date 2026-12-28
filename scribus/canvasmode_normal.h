/*
 For general Scribus (>=1.3.2) copyright and licensing information please refer
 to the COPYING file provided with the program. Following this notice may exist
 a copyright and/or license notice that predates the release of Scribus 1.3.2
 for which a new license (GPL+exception) is in place.
 */
/***************************************************************************
*                                                                         *
*   This program is free software; you can redistribute it and/or modify  *
*   it under the terms of the GNU General Public License as published by  *
*   the Free Software Foundation; either version 2 of the License, or     *
*   (at your option) any later version.                                   *
*                                                                         *
***************************************************************************/



#ifndef CANVASMODE_NORMAL_H
#define CANVASMODE_NORMAL_H

#include <QObject>
#include <QTime>

#include "canvasmode.h"
#include "fpointarray.h"

class LineMove;
class PageItem;
class ResizeGesture;
class RulerGesture;
class ScribusMainWindow;
class ScribusView;


// This class encapsulate the old code for mouse interaction from scribusview.cpp

class CanvasMode_Normal :  public CanvasMode
{
	Q_OBJECT

public:
	explicit CanvasMode_Normal(ScribusView* view);
	~CanvasMode_Normal() override = default;

	void enterEvent(QEvent *) override;
	void leaveEvent(QEvent *) override;

	void activate(bool) override;
	void deactivate(bool) override;

	void keyPressEvent(QKeyEvent *e) override;
	void keyReleaseEvent(QKeyEvent *e) override;

	void mouseDoubleClickEvent(QMouseEvent *m) override;
	void mouseReleaseEvent(QMouseEvent *m) override;
	void mouseMoveEvent(QMouseEvent *m) override;
	void mousePressEvent(QMouseEvent *m) override;
	void drawControls(QPainter* p) override;

private:
	const unsigned SELECT_IN_GROUP { Qt::AltModifier }; // Qt::MetaModifier;
	const unsigned SELECT_MULTIPLE { Qt::ShiftModifier };
	const unsigned SELECT_BENEATH{ Qt::ControlModifier };

	inline bool GetItem(PageItem** pi);
	void handleCheckBoxPress(PageItem* currItem);
	void handlePushButtonPress(PageItem* currItem);
	void handleRadioButtonPress(PageItem* currItem);
	void handleCheckBoxRelease(PageItem* currItem);
	void handlePushButtonRelease(PageItem* currItem);
	void handleRadioButtonRelease(PageItem* currItem);
	void handleJavaAction(PageItem* currItem, int event);
	void handleNamedAction(PageItem* currItem);
	void handleLinkAnnotation(PageItem* currItem);
	void handleFocusOut(PageItem* currItem);
	void handleFocusIn(PageItem* currItem);
	void handleMouseLeave(PageItem* currItem);
	void handleMouseEnter(PageItem* currItem);
	bool SeleItem(QMouseEvent *m);
	void createContextMenu(PageItem *currItem, double mx, double my);

	/** Finds the nearest position to snap to, horizontally or vertically, for the selection being moved */
	struct NearestSnap
	{
		double start; ///< Left or top edge of the selection
		double center;
		double end; ///< Right or bottom edge of the selection
		double distance; ///< Distance to the nearest snap so far, initially the snapping tolerance
		double offset {0.0}; ///< How far to move the selection to snap
		double position {0.0}; ///< Where it snaps to
		int page {-1}; ///< Page for the snap line, or -1 for none

		/** Checks if one of the edges or the center of the selection can snap to this position */
		void checkPosition(double snapPosition, int snapPage);
		/** Uses this position if it is nearer to the point than the nearest snap so far */
		void useIfNearer(double point, double snapPosition, int snapPage);
	};

	bool canPreviewMove() const;
	/** Returns true if the selection paints outside its visual bounds, as with shadows or arrows */
	bool previewExceedsBounds() const;
	/** Checks guides, other items, page edges, margins, bleeds and the grid for the nearest position in each direction */
	void findNearestSnap(NearestSnap& x, NearestSnap& y, const QRectF& anchors, int pageIndex) const;
	/** Redraws the selection at its new position while it is being moved, live or as an outline */
	void updateMovePreview(const QRectF& bounds, bool feedbackChanged);
	void updateMovement(const FPoint& mouse, const QPointF& globalPos, Qt::KeyboardModifiers modifiers);

	FPoint m_mousePressPoint;
	FPoint m_mouseCurrentPoint;
	FPoint m_mouseSavedPoint;
	FPoint m_objectDeltaPos;
	bool m_movingImage {false};
	bool m_moveCancelled {false};

	LineMove* m_lineMoveGesture {nullptr};
	PageItem* m_hoveredItem {nullptr};
	ResizeGesture* m_resizeGesture {nullptr};
	RulerGesture* m_guideMoveGesture {nullptr};
	ScribusMainWindow* m_ScMW {nullptr};
	bool m_lastPosWasOverGuide {false};
	bool m_shiftSelItems {false};
	int m_frameResizeHandle {-1};

public slots:
	void importToPage();
};


#endif
