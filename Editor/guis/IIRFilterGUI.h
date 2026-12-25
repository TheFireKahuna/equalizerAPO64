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

#include "Editor/IFilterGUI.h"

class QLineEdit;
class QSpinBox;

class IIRFilterGUI : public IFilterGUI
{
	Q_OBJECT

public:
	explicit IIRFilterGUI(unsigned order, const std::vector<double>& coefficients);
	~IIRFilterGUI();
	void store(QString& command, QString& parameters) override;

private slots:
	void on_orderSpinBox_valueChanged(int value);
	void on_coefficientsLineEdit_textChanged(const QString& text);

private:
	void validate();

	QSpinBox* orderSpinBox;
	QLineEdit* coefficientsLineEdit;
	std::vector<double> coefficients;
	bool coefficientsValid = true;
};
