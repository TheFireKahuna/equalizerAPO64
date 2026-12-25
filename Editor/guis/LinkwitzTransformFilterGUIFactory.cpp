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

#include "../filters/LinkwitzTransformFilterFactory.h"

#include "LinkwitzTransformFilterGUI.h"
#include "LinkwitzTransformFilterGUIFactory.h"

using namespace std;

LinkwitzTransformFilterGUIFactory::LinkwitzTransformFilterGUIFactory()
{
}

QList<FilterTemplate> LinkwitzTransformFilterGUIFactory::createFilterTemplates()
{
	QList<FilterTemplate> list;
	list.append(FilterTemplate(tr("Linkwitz transform"), "LinkwitzTransform: f0 50 Q0 0.7 fp 30 Qp 0.7", QStringList(tr("Parametric filters"))));
	return list;
}

IFilterGUI* LinkwitzTransformFilterGUIFactory::createFilterGUI(QString& command, QString& parameters)
{
	LinkwitzTransformFilterGUI* result = NULL;

	if (command == "LinkwitzTransform")
	{
		QRegularExpression regexF0("\\bf0\\s+([-+0-9.eE]+)");
		QRegularExpression regexQ0("\\bQ0\\s+([-+0-9.eE]+)");
		QRegularExpression regexFp("\\bfp\\s+([-+0-9.eE]+)");
		QRegularExpression regexQp("\\bQp\\s+([-+0-9.eE]+)");
		QRegularExpressionMatch mF0 = regexF0.match(parameters);
		QRegularExpressionMatch mQ0 = regexQ0.match(parameters);
		QRegularExpressionMatch mFp = regexFp.match(parameters);
		QRegularExpressionMatch mQp = regexQp.match(parameters);

		if (mF0.hasMatch() && mQ0.hasMatch() && mFp.hasMatch() && mQp.hasMatch())
		{
			bool ok = true;
			double f0 = mF0.captured(1).toDouble(&ok);
			double q0 = ok ? mQ0.captured(1).toDouble(&ok) : 0;
			double fp = ok ? mFp.captured(1).toDouble(&ok) : 0;
			double qp = ok ? mQp.captured(1).toDouble(&ok) : 0;

			if (ok)
				result = new LinkwitzTransformFilterGUI(f0, q0, fp, qp);
		}
	}

	return result;
}
