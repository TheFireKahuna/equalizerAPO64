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

#include "filters/liveprog/LiveprogFilter.h"

#include "LiveprogFilterGUI.h"
#include "LiveprogFilterGUIFactory.h"

using namespace std;

LiveprogFilterGUIFactory::LiveprogFilterGUIFactory()
{
}

void LiveprogFilterGUIFactory::initialize(FilterTable* filterTable)
{
	this->filterTable = filterTable;
}

QList<FilterTemplate> LiveprogFilterGUIFactory::createFilterTemplates()
{
	QList<FilterTemplate> list;
	list.append(FilterTemplate(tr("Liveprog (EEL script)"), "Liveprog: \"\"", QStringList(tr("Basic filters"))));
	return list;
}

IFilterGUI* LiveprogFilterGUIFactory::createFilterGUI(QString& command, QString& parameters)
{
	LiveprogFilterGUI* result = NULL;

	if (command == "Liveprog")
	{
		QString value = parameters.trimmed();
		QString path;
		if (value.startsWith('"'))
		{
			int endQuote = value.indexOf('"', 1);
			if (endQuote != -1)
			{
				path = value.mid(1, endQuote - 1);
				value = value.mid(endQuote + 1).trimmed();
			}
		}
		else
		{
			int space = value.indexOf(QRegularExpression("\\s"));
			if (space == -1)
			{
				path = value;
				value = QString();
			}
			else
			{
				path = value.left(space);
				value = value.mid(space + 1).trimmed();
			}
		}

		vector<pair<wstring, double>> parameterValues;
		QRegularExpression regexParam("(\\w+)\\s*=\\s*([-+0-9.eE]+)");
		QRegularExpressionMatchIterator it = regexParam.globalMatch(value);
		while (it.hasNext())
		{
			QRegularExpressionMatch match = it.next();
			bool ok = false;
			double v = match.captured(2).toDouble(&ok);
			if (ok)
				parameterValues.push_back(make_pair(match.captured(1).toStdWString(), v));
		}

		result = new LiveprogFilterGUI(filterTable, path, parameterValues);
	}

	return result;
}
