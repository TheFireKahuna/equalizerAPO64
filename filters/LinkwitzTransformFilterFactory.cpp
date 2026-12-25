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

#include "stdafx.h"
#include <regex>

#include "helpers/MemoryHelper.h"
#include "helpers/LogHelper.h"
#include "LinkwitzTransformFilter.h"
#include "LinkwitzTransformFilterFactory.h"

using namespace std;

static wregex regexF0(L"\\s*f0\\s+([-+0-9.eE\u00A0]+)");
static wregex regexQ0(L"\\s*Q0\\s+([-+0-9.eE\u00A0]+)");
static wregex regexFp(L"\\s*fp\\s+([-+0-9.eE\u00A0]+)");
static wregex regexQp(L"\\s*Qp\\s+([-+0-9.eE\u00A0]+)");

LinkwitzTransformFilterFactory::LinkwitzTransformFilterFactory()
{
}

vector<IFilter*> LinkwitzTransformFilterFactory::createFilter(const wstring& configPath, wstring& command, wstring& parameters)
{
	vector<IFilter*> filters;

	if (command == L"LinkwitzTransform")
	{
		wsmatch match;
		double f0 = 0, q0 = 0, fp = 0, qp = 0;
		bool ok = true;

		if (regex_search(parameters, match, regexF0))
			f0 = wcstod(match.str(1).c_str(), NULL);
		else
			ok = false;
		if (regex_search(parameters, match, regexQ0))
			q0 = wcstod(match.str(1).c_str(), NULL);
		else
			ok = false;
		if (regex_search(parameters, match, regexFp))
			fp = wcstod(match.str(1).c_str(), NULL);
		else
			ok = false;
		if (regex_search(parameters, match, regexQp))
			qp = wcstod(match.str(1).c_str(), NULL);
		else
			ok = false;

		if (!ok)
		{
			LogF(L"Invalid parameters for LinkwitzTransform filter, expected: LinkwitzTransform: f0 <F0> Q0 <Q0> fp <Fp> Qp <Qp>");
		}
		else if (f0 <= 0 || fp <= 0 || q0 <= 0 || qp <= 0)
		{
			LogF(L"Invalid parameters for LinkwitzTransform filter: all frequencies and Q factors must be positive");
		}
		else
		{
			void* mem = MemoryHelper::alloc(sizeof(LinkwitzTransformFilter));
			filters.push_back(new(mem) LinkwitzTransformFilter(f0, q0, fp, qp));
		}
	}

	return filters;
}
