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
#include "helpers/StringHelper.h"
#include "helpers/LogHelper.h"
#include "LiveprogFilter.h"
#include "LiveprogFilterFactory.h"

using namespace std;

// Syntax: Liveprog: <script path> [key=value ...]
vector<IFilter*> LiveprogFilterFactory::createFilter(const wstring& configPath, wstring& command, wstring& parameters)
{
	LiveprogFilter* filter = NULL;

	if (command == L"Liveprog")
	{
		// split off the script path (possibly quoted), then key=value pairs
		wstring value = StringHelper::trim(parameters);
		wstring scriptPath;
		if (!value.empty() && value[0] == L'"')
		{
			size_t endQuote = value.find(L'"', 1);
			if (endQuote == wstring::npos)
			{
				LogF(L"Unterminated quote in Liveprog parameters %s", parameters.c_str());
				return vector<IFilter*>(0);
			}
			scriptPath = value.substr(1, endQuote - 1);
			value = value.substr(endQuote + 1);
		}
		else
		{
			size_t space = value.find_first_of(L" \t");
			if (space == wstring::npos)
			{
				scriptPath = value;
				value.clear();
			}
			else
			{
				scriptPath = value.substr(0, space);
				value = value.substr(space + 1);
			}
		}

		if (scriptPath.empty())
		{
			LogF(L"No script path given in Liveprog string %s", parameters.c_str());
			return vector<IFilter*>(0);
		}

		static const wregex regexParam(L"(\\w+)\\s*=\\s*([-+0-9.eE]+)");
		auto begin = wsregex_iterator(value.begin(), value.end(), regexParam);
		auto end = wsregex_iterator();
		vector<pair<wstring, double>> parameterValues;
		for (auto it = begin; it != end; it++)
		{
			wchar_t* endPtr = NULL;
			double v = wcstod(it->str(2).c_str(), &endPtr);
			if (endPtr != NULL && *endPtr == L'\0')
				parameterValues.push_back(make_pair(it->str(1), v));
			else
				LogF(L"Invalid value for liveprog parameter %s", it->str(1).c_str());
		}

		wstring absolutePath = LiveprogScript::resolvePath(configPath, scriptPath);
		void* mem = MemoryHelper::alloc(sizeof(LiveprogFilter));
		filter = new(mem) LiveprogFilter(absolutePath, parameterValues);
	}

	if (filter == NULL)
		return vector<IFilter*>(0);
	return vector<IFilter*>(1, filter);
}
