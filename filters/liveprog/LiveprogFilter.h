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

#include "IFilter.h"
#include <string>
#include <vector>
#include <utility>

// A parameter declared by an EEL (Liveprog) script, e.g. "dB:-8<-30,15,1>Volume gain (dB)"
struct LiveprogParameter
{
	std::wstring key;
	std::wstring description;
	double defaultValue = 0.0;
	double value = 0.0;
	double minimum = 0.0;
	double maximum = 0.0;
	double step = 0.1;
	bool isList = false;
	std::vector<std::wstring> listOptions;

	bool hasDefault() const { return !std::isnan(defaultValue); }
};

// Parsed metadata of an EEL (Liveprog) script
struct LiveprogScriptInfo
{
	std::wstring path;
	std::wstring name;        // file name without extension
	std::wstring description; // "desc:" line
	std::vector<std::wstring> tags;
	std::vector<LiveprogParameter> parameters;
	std::wstring code;        // full script contents
	bool hasInitSection = false;
	bool hasSampleSection = false;
};

// Parser for the EEL (Liveprog) script header, shared between the filter and the Editor GUI
class LiveprogScript
{
public:
	static bool load(const std::wstring& path, LiveprogScriptInfo& info);

	// Finds a script relative to the config directory
	static std::wstring resolvePath(const std::wstring& configPath, const std::wstring& scriptPath);
};

class LiveprogFilter : public IFilter
{
public:
	LiveprogFilter(const std::wstring& scriptPath, const std::vector<std::pair<std::wstring, double>>& parameterValues);
	virtual ~LiveprogFilter();

	bool getInPlace() override { return true; }
	std::vector<std::wstring> initialize(float sampleRate, unsigned maxFrameCount, std::vector<std::wstring> channelNames) override;
	void process(double** output, double** input, unsigned frameCount) override;

	const std::wstring& getScriptPath() const { return scriptPath; }
	const std::vector<std::pair<std::wstring, double>>& getParameterValues() const { return parameterValues; }
	bool isCompiled() const { return compiled; }

private:
	void unload();
	bool load(float sampleRate, unsigned channelCount);
	void applyParameters(std::wstring& code) const;

	std::wstring scriptPath;
	std::vector<std::pair<std::wstring, double>> parameterValues;

	void* vm = nullptr;
	void* codeInit = nullptr;
	void* codeProcess = nullptr;
	std::vector<float*> splVars;
	float* srateVar = nullptr;

	unsigned channelCount = 0;
	bool compiled = false;
};
