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

#include <QFontDatabase>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QSpinBox>

#include "Editor/helpers/GUIHelper.h"

#include "IIRFilterGUI.h"

using namespace std;

IIRFilterGUI::IIRFilterGUI(unsigned order, const vector<double>& coefficients)
	: IFilterGUI(),
	coefficients(coefficients)
{
	QHBoxLayout* layout = new QHBoxLayout(this);
	layout->setContentsMargins(0, 0, 0, 0);

	QLabel* orderLabel = new QLabel(tr("Order:"), this);
	layout->addWidget(orderLabel);

	orderSpinBox = new QSpinBox(this);
	orderSpinBox->setRange(1, 32);
	orderSpinBox->setValue((int)order);
	orderSpinBox->setToolTip(tr("The order of the IIR filter (the number of b/a coefficient pairs minus one)"));
	layout->addWidget(orderSpinBox);

	QLabel* coefficientsLabel = new QLabel(tr("Coefficients:"), this);
	layout->addWidget(coefficientsLabel);

	coefficientsLineEdit = new QLineEdit(this);
	coefficientsLineEdit->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
	coefficientsLineEdit->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
	QString text;
	for (size_t i = 0; i < coefficients.size(); i++)
	{
		if (i > 0)
			text += QLatin1Char(' ');
		text += QString::number(coefficients[i], 'g', 10);
	}
	coefficientsLineEdit->setText(text);
	coefficientsLineEdit->setToolTip(tr("The transfer function coefficients: b0 ... bn (numerators), then a0 ... an (denominators), separated by spaces"));
	connect(coefficientsLineEdit, &QLineEdit::textChanged, this, &IIRFilterGUI::on_coefficientsLineEdit_textChanged);
	layout->addWidget(coefficientsLineEdit, 1);

	connect(orderSpinBox, QOverload<int>::of(&QSpinBox::valueChanged), this, &IIRFilterGUI::on_orderSpinBox_valueChanged);
}

IIRFilterGUI::~IIRFilterGUI()
{
}

void IIRFilterGUI::validate()
{
	QStringList parts = coefficientsLineEdit->text().split(QLatin1Char(' '), Qt::SkipEmptyParts);
	coefficientsValid = parts.size() == (orderSpinBox->value() + 1) * 2;
	for (const QString& part : parts)
	{
		bool ok = false;
		part.toDouble(&ok);
		if (!ok)
		{
			coefficientsValid = false;
			break;
		}
	}

	coefficientsLineEdit->setStyleSheet(coefficientsValid ? QString() : QLatin1String("background: #804020;"));
}

void IIRFilterGUI::on_orderSpinBox_valueChanged(int value)
{
	validate();

	emit updateModel();
}

void IIRFilterGUI::on_coefficientsLineEdit_textChanged(const QString& text)
{
	validate();

	emit updateModel();
}

void IIRFilterGUI::store(QString& command, QString& parameters)
{
	command = "Filter";
	parameters = QString("ON IIR Order %1 Coefficients").arg(orderSpinBox->value());

	if (coefficientsValid)
	{
		QStringList parts = coefficientsLineEdit->text().split(QLatin1Char(' '), Qt::SkipEmptyParts);
		coefficients.clear();
		for (const QString& part : parts)
			coefficients.push_back(part.toDouble());

		parameters += QLatin1Char(' ') + parts.join(QLatin1Char(' '));
	}
	else
	{
		// keep the last valid coefficients so a broken line does not destroy the filter
		for (size_t i = 0; i < coefficients.size(); i++)
			parameters += QString(" %1").arg(QString::number(coefficients[i], 'g', 10));
	}
}
