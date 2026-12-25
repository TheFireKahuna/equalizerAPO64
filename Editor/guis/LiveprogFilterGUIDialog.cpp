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

#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGuiApplication>
#include <QLabel>
#include <QScreen>
#include <QScrollArea>
#include <QVBoxLayout>
#include <cmath>

#include "Editor/helpers/GUIHelper.h"

#include "LiveprogFilterGUIDialog.h"

using namespace std;

LiveprogFilterGUIDialog::LiveprogFilterGUIDialog(const LiveprogScriptInfo& scriptInfo,
	const vector<pair<wstring, double>>& parameterValues, QWidget* parent)
	: QDialog(parent),
	parameterValues(parameterValues)
{
	setWindowTitle(QString::fromStdWString(scriptInfo.name));
	setModal(true);

	QVBoxLayout* layout = new QVBoxLayout(this);

	if (!scriptInfo.description.empty())
	{
		QLabel* descriptionLabel = new QLabel(QString::fromStdWString(scriptInfo.description), this);
		descriptionLabel->setWordWrap(true);
		layout->addWidget(descriptionLabel);
	}

	QScrollArea* scrollArea = new QScrollArea(this);
	scrollArea->setWidgetResizable(true);
	scrollArea->setFrameShape(QFrame::NoFrame);
	QWidget* content = new QWidget(scrollArea);
	QFormLayout* formLayout = new QFormLayout(content);
	formLayout->setLabelAlignment(Qt::AlignRight);

	for (const LiveprogParameter& parameter : scriptInfo.parameters)
	{
		double value = parameter.hasDefault() ? parameter.defaultValue : parameter.minimum;
		for (const pair<wstring, double>& entry : parameterValues)
		{
			if (entry.first == parameter.key)
			{
				value = entry.second;
				break;
			}
		}

		QString label = QString::fromStdWString(parameter.description);
		if (label.isEmpty())
			label = QString::fromStdWString(parameter.key);

		if (parameter.isList)
		{
			QComboBox* comboBox = new QComboBox(content);
			for (const wstring& option : parameter.listOptions)
				comboBox->addItem(QString::fromStdWString(option));
			int index = qRound(value);
			if (index >= 0 && index < comboBox->count())
				comboBox->setCurrentIndex(index);
			formLayout->addRow(label + ":", comboBox);
			editors.append(make_pair(parameter.key, Editor(comboBox, true)));
		}
		else
		{
			QDoubleSpinBox* spinBox = new QDoubleSpinBox(content);
			spinBox->setRange(parameter.minimum, parameter.maximum);
			int decimals = 2;
			if (parameter.step > 0.0 && parameter.step < 0.1)
				decimals = qBound(2, (int)ceil(-log10(parameter.step)) + 1, 6);
			spinBox->setDecimals(decimals);
			spinBox->setSingleStep(parameter.step > 0.0 ? parameter.step : 0.1);
			spinBox->setValue(value);
			formLayout->addRow(label + ":", spinBox);
			editors.append(make_pair(parameter.key, Editor(spinBox, false)));
		}
	}

	content->setLayout(formLayout);
	scrollArea->setWidget(content);
	layout->addWidget(scrollArea);

	QDialogButtonBox* buttonBox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
	connect(buttonBox, &QDialogButtonBox::accepted, this, &QDialog::accept);
	connect(buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
	layout->addWidget(buttonBox);

	// auto-size the dialog to fit the content, bounded by the available screen area
	QRect availableRect = screen() != NULL ? screen()->availableGeometry() : QGuiApplication::primaryScreen()->availableGeometry();
	QSize contentHint = content->sizeHint();
	int width = qMax(GUIHelper::scale(450), contentHint.width() + GUIHelper::scale(60));
	width = qMin(width, availableRect.width() * 3 / 4);
	int height = qMin(contentHint.height() + GUIHelper::scale(80), availableRect.height() * 4 / 5);
	resize(qMax(width, GUIHelper::scale(450)), qMax(height, GUIHelper::scale(240)));
}

vector<pair<wstring, double>> LiveprogFilterGUIDialog::getValues() const
{
	vector<pair<wstring, double>> values;
	values.reserve(editors.size());
	for (const auto& editor : editors)
	{
		double value = editor.second.isList ? (double)editor.second.comboBox->currentIndex()
			: editor.second.spinBox->value();
		values.push_back(make_pair(editor.first, value));
	}

	return values;
}
