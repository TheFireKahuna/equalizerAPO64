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

#define _USE_MATH_DEFINES
#include <cmath>
#include <QDoubleSpinBox>
#include <QHBoxLayout>
#include <QLabel>

#include "LinkwitzTransformFilterGUI.h"

using namespace std;

LinkwitzTransformFilterGUI::LinkwitzTransformFilterGUI(double f0, double q0, double fp, double qp)
	: IFilterGUI()
{
	QHBoxLayout* layout = new QHBoxLayout(this);
	layout->setContentsMargins(0, 0, 0, 0);

	layout->addWidget(new QLabel(tr("F0:"), this));
	f0SpinBox = new QDoubleSpinBox(this);
	f0SpinBox->setRange(1.0, 500.0);
	f0SpinBox->setDecimals(1);
	f0SpinBox->setSuffix(" Hz");
	f0SpinBox->setValue(f0);
	f0SpinBox->setToolTip(tr("Resonance frequency of the speaker/box system to be transformed"));
	layout->addWidget(f0SpinBox);

	layout->addWidget(new QLabel(tr("Q0:"), this));
	q0SpinBox = new QDoubleSpinBox(this);
	q0SpinBox->setRange(0.1, 10.0);
	q0SpinBox->setDecimals(3);
	q0SpinBox->setSingleStep(0.01);
	q0SpinBox->setValue(q0);
	q0SpinBox->setToolTip(tr("Q factor of the speaker/box system to be transformed (e.g. Qtc of the closed box)"));
	layout->addWidget(q0SpinBox);

	layout->addWidget(new QLabel(tr("Fp:"), this));
	fpSpinBox = new QDoubleSpinBox(this);
	fpSpinBox->setRange(1.0, 500.0);
	fpSpinBox->setDecimals(1);
	fpSpinBox->setSuffix(" Hz");
	fpSpinBox->setValue(fp);
	fpSpinBox->setToolTip(tr("Target resonance frequency (typically lower than F0 to extend the bass)"));
	layout->addWidget(fpSpinBox);

	layout->addWidget(new QLabel(tr("Qp:"), this));
	qpSpinBox = new QDoubleSpinBox(this);
	qpSpinBox->setRange(0.1, 10.0);
	qpSpinBox->setDecimals(3);
	qpSpinBox->setSingleStep(0.01);
	qpSpinBox->setValue(qp);
	qpSpinBox->setToolTip(tr("Target Q factor"));
	layout->addWidget(qpSpinBox);

	hintLabel = new QLabel(this);
	layout->addWidget(hintLabel, 1);

	connect(f0SpinBox, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &LinkwitzTransformFilterGUI::onChanged);
	connect(q0SpinBox, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &LinkwitzTransformFilterGUI::onChanged);
	connect(fpSpinBox, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &LinkwitzTransformFilterGUI::onChanged);
	connect(qpSpinBox, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &LinkwitzTransformFilterGUI::onChanged);

	updateHint();
}

LinkwitzTransformFilterGUI::~LinkwitzTransformFilterGUI()
{
}

void LinkwitzTransformFilterGUI::updateHint()
{
	// asymptotic low frequency gain of the transform: 20*log10((f0/fp)^2) dB
	double maxGainDb = 40.0 * log10(f0SpinBox->value() / fpSpinBox->value());
	hintLabel->setText(tr("max. boost: %1 dB @ 0 Hz").arg(maxGainDb, 0, 'f', 1));
}

void LinkwitzTransformFilterGUI::onChanged()
{
	updateHint();

	emit updateModel();
}

void LinkwitzTransformFilterGUI::store(QString& command, QString& parameters)
{
	command = "LinkwitzTransform";
	parameters = QString("f0 %1 Q0 %2 fp %3 Qp %4")
		.arg(f0SpinBox->value(), 0, 'g', 10)
		.arg(q0SpinBox->value(), 0, 'g', 10)
		.arg(fpSpinBox->value(), 0, 'g', 10)
		.arg(qpSpinBox->value(), 0, 'g', 10);
}
