/*
For general Scribus (>=1.3.2) copyright and licensing information please refer
to the COPYING file provided with the program. Following this notice may exist
a copyright and/or license notice that predates the release of Scribus 1.3.2
for which a new license (GPL+exception) is in place.
*/
/***************************************************************************
 *   Copyright (C) 2005 by Riku Leino                                      *
 *   riku@scribus.info                                                     *
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 *   This program is distributed in the hope that it will be useful,       *
 *   but WITHOUT ANY WARRANTY; without even the implied warranty of        *
 *   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the         *
 *   GNU General Public License for more details.                          *
 *                                                                         *
 *   You should have received a copy of the GNU General Public License     *
 *   along with this program; if not, write to the                         *
 *   Free Software Foundation, Inc.,                                       *
 *   51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.             *
 ***************************************************************************/

#include "undomanager.h"
#include "undoobject.h"
#include "undostack.h"

UndoStack::UndoStack(int maxSize) : m_maxSize(maxSize)
{

}

bool UndoStack::action(UndoState *state)
{
	qDeleteAll(m_redoActions);
	m_redoActions.clear();
	m_undoActions.insert(m_undoActions.begin(), state);
	bool needsPopping = checkSize(); // only store maxSize_ amount of actions

	return needsPopping;
}

StateList::const_iterator UndoStack::findNext(const StateList& states, StateList::const_iterator start, int objectId)
{
	if (objectId == Um::GLOBAL_UNDO_MODE)
		return start;
	for (auto it = start; it != states.end(); ++it)
	{
		if ((*it)->involvesOnly(objectId))
			return it;
		if ((*it)->involves(objectId))
			break;
	}
	return states.end();
}

bool UndoStack::undo(uint steps, int objectId)
{
	for (uint i = 0; i < steps; ++i)
	{
		auto it = findNext(m_undoActions, m_undoActions.begin(), objectId);
		if (it == m_undoActions.end())
			break;
		UndoState *tmpUndoState = *it;
		m_undoActions.erase(it);
		m_redoActions.insert(m_redoActions.begin(), tmpUndoState); // push to the redo actions
		tmpUndoState->undo();
	}
	return true;
}

bool UndoStack::redo(uint steps, int objectId)
{
	for (uint i = 0; i < steps; ++i)
	{
		auto it = findNext(m_redoActions, m_redoActions.begin(), objectId);
		if (it == m_redoActions.end())
			break;
		UndoState *tmpRedoState = *it;
		m_redoActions.erase(it);
		m_undoActions.insert(m_undoActions.begin(), tmpRedoState); // push to the undo actions
		tmpRedoState->redo();
	}
	return true;
}

uint UndoStack::size() const
{
	return m_undoActions.size() + m_redoActions.size();
}

uint UndoStack::undoItems() const
{
	return m_undoActions.size();
}

uint UndoStack::redoItems() const
{
	return m_redoActions.size();
}

uint  UndoStack::maxSize() const
{
	return m_maxSize;
}

void UndoStack::setMaxSize(uint maxSize)
{
	m_maxSize = maxSize;
	checkSize(); // we may need to remove actions
}

bool UndoStack::checkSize()
{
	if (m_maxSize == 0) // 0 marks for infinite stack size
		return false;

	bool needsPopping = size () > m_maxSize;

	while (size() > m_maxSize)
	{
		if (!m_redoActions.empty()) // clear redo actions first
		{
			delete m_redoActions.back();
			m_redoActions.pop_back();
		}
		else
		{
			delete m_undoActions.back();
			m_undoActions.pop_back();
		}
	}

	return needsPopping;
}

void UndoStack::clear()
{
	qDeleteAll(m_undoActions);
	qDeleteAll(m_redoActions);
	m_undoActions.clear();
	m_redoActions.clear();
}

UndoState* UndoStack::getNextUndo(int objectId) const
{
	auto it = findNext(m_undoActions, m_undoActions.begin(), objectId);
	return (it != m_undoActions.end()) ? *it : nullptr;
}

UndoState* UndoStack::getNextRedo(int objectId) const
{
	auto it = findNext(m_redoActions, m_redoActions.begin(), objectId);
	return (it != m_redoActions.end()) ? *it : nullptr;
}

UndoStack::~UndoStack()
{
	// no dynamically allocated memory
}

