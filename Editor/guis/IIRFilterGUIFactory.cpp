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

#include <QRegularExpression>

#include "helpers/MemoryHelper.h"

#include "../filters/IIRFilterFactory.h"

#include "IIRFilterGUI.h"
#include "IIRFilterGUIFactory.h"

using namespace std;

IIRFilterGUIFactory::IIRFilterGUIFactory()
{
}

QList<FilterTemplate> IIRFilterGUIFactory::createFilterTemplates()
{
	QList<FilterTemplate> list;
	list.append(FilterTemplate(tr("IIR filter (custom coefficients)"), "Filter: ON IIR Order 1 Coefficients 1 0 1 0", QStringList(tr("Parametric filters"))));
	return list;
}

IFilterGUI* IIRFilterGUIFactory::createFilterGUI(QString& command, QString& parameters)
{
	IIRFilterGUI* result = NULL;

	if (command.startsWith("Filter") && parameters.contains("IIR"))
	{
		QRegularExpression regexOrder("\\bOrder\\s+([0-9]+)");
		QRegularExpressionMatch orderMatch = regexOrder.match(parameters);
		QRegularExpression regexCoefficients("\\bCoefficients((?:\\s+[-+0-9.eE]+)+)");
		QRegularExpressionMatch coefficientsMatch = regexCoefficients.match(parameters);

		if (orderMatch.hasMatch() && coefficientsMatch.hasMatch())
		{
			unsigned order = orderMatch.captured(1).toUInt();
			QStringList parts = coefficientsMatch.captured(1).split(QLatin1Char(' '), Qt::SkipEmptyParts);
			if (order >= 1 && parts.size() == (int)(order + 1) * 2)
			{
				vector<double> coefficients;
				bool ok = true;
				for (const QString& part : parts)
				{
					double value = part.toDouble(&ok);
					if (!ok)
						break;
					coefficients.push_back(value);
				}

				if (ok)
					result = new IIRFilterGUI(order, coefficients);
			}
		}
	}

	return result;
}
