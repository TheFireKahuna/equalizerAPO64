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
#include "LiveprogFilter.h"
#include "eel2/ns-eel.h"
#include "eel2/ns-eel-int.h"

#include <fstream>
#include <sstream>
#include <regex>
#include <cmath>
#include <Shlwapi.h>

#include "helpers/MemoryHelper.h"
#include "helpers/StringHelper.h"
#include "helpers/LogHelper.h"

using namespace std;

// Host stubs required by the EEL2 VM (single-threaded per VM usage)
extern "C" void NSEEL_HOSTSTUB_EnterMutex() { }
extern "C" void NSEEL_HOSTSTUB_LeaveMutex() { }

// stdout of a DLL is invisible, redirect script output to the debug log instead
extern "C" void writeCircularStringBuf(char* cmdCur)
{
	if (cmdCur != NULL)
	{
		wstring text = StringHelper::toWString(cmdCur, CP_UTF8);
		TraceFStatic(L"(liveprog) %s", text.c_str());
	}
}

static const unsigned MAX_CHANNELS = 64;

static wstring trim(const wstring& s)
{
	size_t start = s.find_first_not_of(L" \t\r\n");
	if (start == wstring::npos)
		return wstring();
	size_t end = s.find_last_not_of(L" \t\r\n");
	return s.substr(start, end - start + 1);
}

wstring LiveprogScript::resolvePath(const wstring& configPath, const wstring& scriptPath)
{
	if (PathIsRelativeW(scriptPath.c_str()))
	{
		wchar_t filePath[MAX_PATH];
		configPath._Copy_s(filePath, sizeof(filePath) / sizeof(wchar_t), MAX_PATH);
		if (configPath.size() < MAX_PATH)
			filePath[configPath.size()] = L'\0';
		else
			filePath[MAX_PATH - 1] = L'\0';
		PathRemoveFileSpecW(filePath);
		PathAppendW(filePath, scriptPath.c_str());
		return filePath;
	}
	return scriptPath;
}

bool LiveprogScript::load(const wstring& path, LiveprogScriptInfo& info)
{
	info = LiveprogScriptInfo();
	info.path = path;

	size_t lastSlash = path.find_last_of(L"\\/");
	info.name = lastSlash == wstring::npos ? path : path.substr(lastSlash + 1);
	size_t dot = info.name.find_last_of(L'.');
	if (dot != wstring::npos)
		info.name = info.name.substr(0, dot);

	FILE* stream = NULL;
	if (_wfopen_s(&stream, path.c_str(), L"rb") != 0 || stream == NULL)
	{
		LogFStatic(L"Unable to open liveprog script %s", path.c_str());
		return false;
	}

	string contentsNarrow;
	{
		char readBuf[4096];
		size_t bytesRead;
		while ((bytesRead = fread(readBuf, 1, sizeof(readBuf), stream)) > 0)
			contentsNarrow.append(readBuf, bytesRead);
	}
	fclose(stream);
	info.code = StringHelper::toWString(contentsNarrow, CP_UTF8);

	static const wregex regexDesc(L"^\\s*desc:\\s*(.+?)\\s*$");
	static const wregex regexTags(L"^\\s*//\\s*tags:\\s*(.+?)\\s*$");
	static const wregex regexSection(L"^\\s*@(\\w+)");
	static const wregex regexParamRange(
		L"^\\s*(\\w+):(-?[0-9]+\\.?[0-9]*)?<(-?[0-9]+\\.?[0-9]*),(-?[0-9]+\\.?[0-9]*),?(-?[0-9]+\\.?[0-9]*)?>\\s*(.+?)\\s*$");
	static const wregex regexParamList(
		L"^\\s*(\\w+):(-?[0-9]+\\.?[0-9]*)?<(-?[0-9]+\\.?[0-9]*),(-?[0-9]+\\.?[0-9]*),?(-?[0-9]+\\.?[0-9]*)?>\\{([^}]*)\\}\\s*(.+?)\\s*$");
	static const wregex regexAssign(L"^\\s*" + wstring(L"KEY") + L"\\s*=\\s*(-?[0-9]+\\.?[0-9]*)\\s*;");

	bool headerDone = false;
	wstring line;
	wistringstream stream2(info.code);
	while (getline(stream2, line))
	{
		wsmatch match;

		if (regex_search(line, match, regexSection))
		{
			if (match.str(1) == L"init")
				info.hasInitSection = true;
			else if (match.str(1) == L"sample")
				info.hasSampleSection = true;
			headerDone = true;
			continue;
		}

		if (headerDone)
			continue;

		if (info.description.empty() && regex_search(line, match, regexDesc))
			info.description = match.str(1);

		if (regex_search(line, match, regexTags))
		{
			wstring tags = match.str(1);
			size_t start = 0;
			while (start < tags.length())
			{
				size_t comma = tags.find(L',', start);
				wstring tag = trim(tags.substr(start, comma == wstring::npos ? wstring::npos : comma - start));
				if (!tag.empty())
					info.tags.push_back(tag);
				if (comma == wstring::npos)
					break;
				start = comma + 1;
			}
			continue;
		}

		LiveprogParameter parameter;
		if (regex_search(line, match, regexParamList))
		{
			parameter.key = match.str(1);
			if (!match.str(2).empty())
				parameter.defaultValue = wcstod(match.str(2).c_str(), NULL);
			else
				parameter.defaultValue = numeric_limits<double>::quiet_NaN();
			parameter.minimum = wcstod(match.str(3).c_str(), NULL);
			parameter.maximum = wcstod(match.str(4).c_str(), NULL);
			parameter.step = match.str(5).empty() ? 1.0 : wcstod(match.str(5).c_str(), NULL);
			parameter.isList = true;
			wstring options = match.str(6);
			size_t start = 0;
			while (start < options.length())
			{
				size_t comma = options.find(L',', start);
				wstring option = trim(options.substr(start, comma == wstring::npos ? wstring::npos : comma - start));
				if (!option.empty())
					parameter.listOptions.push_back(option);
				if (comma == wstring::npos)
					break;
				start = comma + 1;
			}
			parameter.description = match.str(7);
		}
		else if (regex_search(line, match, regexParamRange))
		{
			parameter.key = match.str(1);
			if (!match.str(2).empty())
				parameter.defaultValue = wcstod(match.str(2).c_str(), NULL);
			else
				parameter.defaultValue = numeric_limits<double>::quiet_NaN();
			parameter.minimum = wcstod(match.str(3).c_str(), NULL);
			parameter.maximum = wcstod(match.str(4).c_str(), NULL);
			parameter.step = match.str(5).empty() ? 0.1 : wcstod(match.str(5).c_str(), NULL);
			parameter.description = match.str(6);
		}
		else
			continue;

		if (parameter.minimum >= parameter.maximum)
			continue;

		// read the current value from the "key = value;" assignment in the script body
		wregex assignmentRegex(parameter.key + L"\\s*=\\s*(-?[0-9]+\\.?[0-9]*)\\s*;");
		wsmatch assignMatch;
		if (regex_search(info.code, assignMatch, assignmentRegex))
			parameter.value = wcstod(assignMatch.str(1).c_str(), NULL);
		else
			parameter.value = parameter.hasDefault() ? parameter.defaultValue : parameter.minimum;

		info.parameters.push_back(parameter);
	}

	return info.hasSampleSection;
}

LiveprogFilter::LiveprogFilter(const wstring& scriptPath, const vector<pair<wstring, double>>& parameterValues)
	: scriptPath(scriptPath), parameterValues(parameterValues)
{
}

LiveprogFilter::~LiveprogFilter()
{
	unload();
}

void LiveprogFilter::unload()
{
	if (vm != NULL)
	{
		if (codeInit != NULL)
			NSEEL_code_free((NSEEL_CODEHANDLE)codeInit);
		if (codeProcess != NULL)
			NSEEL_code_free((NSEEL_CODEHANDLE)codeProcess);
		NSEEL_VM_free((NSEEL_VMCTX)vm);
	}
	vm = NULL;
	codeInit = NULL;
	codeProcess = NULL;
	splVars.clear();
	srateVar = NULL;
	compiled = false;
}

void LiveprogFilter::applyParameters(wstring& code) const
{
	for (auto& entry : parameterValues)
	{
		if (isnan(entry.second))
			continue;

		wchar_t valueText[64];
		swprintf_s(valueText, L"%.8g", entry.second);
		wregex assignmentRegex(entry.first + L"\\s*=\\s*(-?[0-9]+\\.?[0-9]*)\\s*;");
		code = regex_replace(code, assignmentRegex, entry.first + L" = " + valueText + L";", regex_constants::format_first_only);
	}
}

bool LiveprogFilter::load(float sampleRate, unsigned channelCount)
{
	unload();

	LiveprogScriptInfo info;
	if (!LiveprogScript::load(scriptPath, info))
	{
		LogFStatic(L"Unable to load liveprog script %s", scriptPath.c_str());
		return false;
	}

	// split the script into its @init and @sample sections
	size_t initPos = info.code.find(L"@init");
	size_t samplePos = info.code.find(L"@sample");
	if (samplePos == wstring::npos)
	{
		LogFStatic(L"Liveprog script %s does not contain an @sample section", scriptPath.c_str());
		return false;
	}

	wstring initCode, processCode;
	if (initPos != wstring::npos && initPos < samplePos)
	{
		size_t initStart = info.code.find(L'\n', initPos);
		if (initStart == wstring::npos)
			initStart = info.code.length();
		else
			initStart++;
		initCode = info.code.substr(initStart, samplePos - initStart);
		size_t processStart = info.code.find(L'\n', samplePos);
		processCode = processStart == wstring::npos ? wstring() : info.code.substr(processStart + 1);
	}
	else if (initPos != wstring::npos)
	{
		size_t processStart = info.code.find(L'\n', samplePos);
		processCode = info.code.substr(processStart == wstring::npos ? info.code.length() : processStart + 1,
			initPos - (processStart == wstring::npos ? info.code.length() : processStart + 1));
		size_t initStart = info.code.find(L'\n', initPos);
		initCode = initStart == wstring::npos ? wstring() : info.code.substr(initStart + 1);
	}
	else
	{
		size_t processStart = info.code.find(L'\n', samplePos);
		processCode = processStart == wstring::npos ? wstring() : info.code.substr(processStart + 1);
	}

	applyParameters(initCode);
	applyParameters(processCode);

	string initNarrow = StringHelper::toString(initCode, CP_UTF8);
	string processNarrow = StringHelper::toString(processCode, CP_UTF8);

	vm = NSEEL_VM_alloc();
	if (vm == NULL)
	{
		LogF(L"Unable to allocate EEL2 virtual machine for script %s", scriptPath.c_str());
		return false;
	}

	compileContext* ctx = (compileContext*)vm;
	NSEEL_init_memRegion((NSEEL_VMCTX)vm);
	memset(ctx->ram_state, 0, sizeof(ctx->ram_state));

	srateVar = NSEEL_VM_regvar((NSEEL_VMCTX)vm, "srate");
	*srateVar = sampleRate;
	splVars.resize(min<unsigned>(channelCount, MAX_CHANNELS));
	for (unsigned i = 0; i < splVars.size(); i++)
	{
		wchar_t name[16];
		swprintf_s(name, L"spl%d", i);
		splVars[i] = NSEEL_VM_regvar((NSEEL_VMCTX)vm, StringHelper::toString(name, CP_UTF8).c_str());
	}

	this->channelCount = (unsigned)splVars.size();

	codeInit = NSEEL_code_compile_ex((NSEEL_VMCTX)vm, initNarrow.c_str(), 0, 1);
	if (codeInit == NULL)
	{
		char* error = NSEEL_code_getcodeerror((NSEEL_VMCTX)vm);
		LogF(L"Error compiling @init section of liveprog script %s: %s", scriptPath.c_str(),
			error != NULL ? StringHelper::toWString(error, CP_UTF8).c_str() : L"unknown error");
		return false;
	}
	NSEEL_code_execute((NSEEL_CODEHANDLE)codeInit);

	codeProcess = NSEEL_code_compile((NSEEL_VMCTX)vm, processNarrow.c_str(), 0);
	if (codeProcess == NULL)
	{
		char* error = NSEEL_code_getcodeerror((NSEEL_VMCTX)vm);
		LogF(L"Error compiling @sample section of liveprog script %s: %s", scriptPath.c_str(),
			error != NULL ? StringHelper::toWString(error, CP_UTF8).c_str() : L"unknown error");
		return false;
	}

	compiled = true;
	TraceF(L"Successfully compiled liveprog script %s", scriptPath.c_str());
	return true;
}

vector<wstring> LiveprogFilter::initialize(float sampleRate, unsigned maxFrameCount, vector<wstring> channelNames)
{
	load(sampleRate, (unsigned)channelNames.size());
	return channelNames;
}

#pragma AVRT_CODE_BEGIN
void LiveprogFilter::process(double** output, double** input, unsigned frameCount)
{
	if (!compiled)
	{
		for (unsigned i = 0; i < channelCount; i++)
			memcpy(output[i], input[i], sizeof(double) * frameCount);
		return;
	}

	unsigned channels = min<unsigned>(channelCount, (unsigned)splVars.size());
	for (unsigned j = 0; j < frameCount; j++)
	{
		for (unsigned i = 0; i < channels; i++)
			*splVars[i] = (float)input[i][j];

		NSEEL_code_execute((NSEEL_CODEHANDLE)codeProcess);

		for (unsigned i = 0; i < channels; i++)
		{
			float result = *splVars[i];
			// prevent broken scripts (NaN or inf) from producing garbage
			if (isnan(result) || isinf(result))
				output[i][j] = input[i][j];
			else
				output[i][j] = result;
		}
	}
}
#pragma AVRT_CODE_END

