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

#include "undotransaction.h"

#include <QDebug>
#include <QPixmap>
#include <QString>

#include "scconfig.h"
#include "undomanager.h"
#include "undoobject.h"
#include "undostate.h"

UndoTransaction::UndoTransaction() : Transaction(nullptr)
{};

UndoTransaction::UndoTransaction(TransactionData* data) : Transaction(data) 
{};

UndoTransaction::~UndoTransaction() 
{
	if (m_data && (m_data->ref.loadRelaxed() == 1))
		UndoTransaction::cancel(); // no virtual calls in destructor
}

bool UndoTransaction::cancel()
{
	if (!m_data)
		return false;
	
	TransactionData* data = static_cast<TransactionData*>(m_data.data());
	UndoManager* UM = data->UM;
	int stackLevel = data->stackLevel;

	switch (m_data->m_status)
	{
		case Transaction::STATE_OPEN:
		case Transaction::STATE_WILLFAIL:
			data->m_status = Transaction::STATE_FAILED;
			delete data->transactionState;
			data->transactionState = nullptr;
			//brutal for now:
			assert (stackLevel + 1 == signed(UM->m_transactions.size()));
			if (stackLevel < signed(UM->m_transactions.size()))
			{
				UM->m_transactions.erase(UM->m_transactions.begin() + stackLevel);
			}
			return true;
		default:
			// do nothing;
//			qDebug() << "UndoManager::cancelTransaction ** already closed **";
			return false;
	}
}

bool UndoTransaction::commit(const QString &targetName,
							 QPixmap *targetPixmap,
							 const QString &name,
							 const QString &description,
							 QPixmap *actionPixmap)
{
	if (m_data && m_data->m_status == Transaction::STATE_OPEN)
	{
		TransactionData* data = static_cast<TransactionData*>(m_data.data());
		if (targetName.length() > 0)
			data->transactionState->transactionTarget()->setUName(targetName);
		if (targetPixmap)
			data->transactionState->transactionTarget()->setUPixmap(targetPixmap);
		if (name.length() > 0)
			data->transactionState->setName(name);
		if (description.length() > 0)
			data->transactionState->setDescription(description);
		if (actionPixmap)
			data->transactionState->setPixmap(actionPixmap);
	}
	return commit();
}
				
	
bool UndoTransaction::commit()
{
	if (!m_data)
		return false;
	if (m_data->m_status == STATE_WILLFAIL)
		return cancel();
	if (m_data->m_status != STATE_OPEN)
		return false;

	auto* data = static_cast<TransactionData*>(m_data.data());
	UndoManager* manager = data->UM;
	if (!manager->m_undoEnabled)
	{
		cancel();
		return false;
	}

	assert(data->stackLevel + 1 == signed(manager->m_transactions.size()));
	if (manager->m_transactions.empty() || manager->m_transactions.back() != data)
		return false;

	manager->m_transactions.pop_back();
	data->m_status = STATE_COMMITTED;
	TransactionState* state = data->transactionState;
	data->transactionState = nullptr;
	if (state->sizet() == 0)
	{
		delete state;
		return true;
	}

	if (state->getName().isEmpty())
		state->useActionName();
	manager->action(state->transactionTarget(), state);
	return true;
}
