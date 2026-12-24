/*
    This file is part of Equalizer APO.

    This program is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation; either version 2 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License along
    with this program; if not, write to the Free Software Foundation, Inc.,
    51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA.
*/

#pragma once

#include <QDialog>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QPair>
#include <vector>
#include <utility>

#include "filters/liveprog/LiveprogFilter.h"

// Dialog for editing the parameters declared by an EEL (Liveprog) script
class LiveprogFilterGUIDialog : public QDialog
{
	Q_OBJECT

public:
	explicit LiveprogFilterGUIDialog(const LiveprogScriptInfo& scriptInfo,
		const std::vector<std::pair<std::wstring, double>>& parameterValues, QWidget* parent = 0);

	std::vector<std::pair<std::wstring, double>> getValues() const;

private:
	struct Editor
	{
		QDoubleSpinBox* spinBox = nullptr;
		QComboBox* comboBox = nullptr;
		bool isList = false;

		Editor() {}
		Editor(QDoubleSpinBox* spinBox, bool isList) : spinBox(spinBox), isList(isList) {}
		Editor(QComboBox* comboBox, bool isList) : comboBox(comboBox), isList(isList) {}
	};

	std::vector<std::pair<std::wstring, double>> parameterValues;
	QList<QPair<std::wstring, Editor>> editors;
};
