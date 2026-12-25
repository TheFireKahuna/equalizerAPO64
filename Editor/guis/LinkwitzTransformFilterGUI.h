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
class QDoubleSpinBox;
class QLabel;

class LinkwitzTransformFilterGUI : public IFilterGUI
{
	Q_OBJECT

public:
	explicit LinkwitzTransformFilterGUI(double f0, double q0, double fp, double qp);
	~LinkwitzTransformFilterGUI();
	void store(QString& command, QString& parameters) override;

private slots:
	void onChanged();

private:
	void updateHint();

	QDoubleSpinBox* f0SpinBox;
	QDoubleSpinBox* q0SpinBox;
	QDoubleSpinBox* fpSpinBox;
	QDoubleSpinBox* qpSpinBox;
	QLabel* hintLabel;
};
