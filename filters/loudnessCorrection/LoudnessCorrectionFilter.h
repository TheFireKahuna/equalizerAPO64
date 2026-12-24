/*
    This file is part of Equalizer APO, a system-wide equalizer.
    Copyright (C) 2017  Alexander Walch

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

#include "ParameterArchive.h"
#include <IFilter.h>
#include <filters/BiQuad.h>

#include <regex>
#include <sstream>

#pragma AVRT_VTABLES_BEGIN
class LoudnessCorrectionFilter : public IFilter
{
public:
	struct FilterParameters
	{
		bool state;
		float referenceLevel;
		float referenceOffset;
		float attenuation;
		float lowShelfFreq = 75.0;
		float lowShelfSlope = 0.52;
		float lowShelfGainRatio = 0.55;
		float highShelfFreq = 10000.0;
		float highShelfSlope = 0.9;
		float highShelfGainRatio = 0.225;
		bool subsonicState = false;
		float subsonicCutoff = 25.0;
		int subsonicOrder = 2;
		float subsonicQ = 0.7071f;
		std::vector<char> serialize()
		{
			ParameterArchive archive; // possibility to get string from name of variable: std::string name=NAME(on);
			archive.add(state, L"State");
			archive.add(referenceLevel, L"ReferenceLevel");
			archive.add(referenceOffset, L"ReferenceOffset");
			archive.add(attenuation, L"Attenuation");
			archive.add(lowShelfFreq, L"LowShelfFreq");
			archive.add(lowShelfSlope, L"LowShelfSlope");
			archive.add(lowShelfGainRatio, L"LowShelfGainRatio");
			archive.add(highShelfFreq, L"HighShelfFreq");
			archive.add(highShelfSlope, L"HighShelfSlope");
			archive.add(highShelfGainRatio, L"HighShelfGainRatio");
			archive.add(subsonicState, L"SubsonicState");
			archive.add(subsonicCutoff, L"SubsonicCutoff");
			archive.add(subsonicOrder, L"SubsonicOrder");
			archive.add(subsonicQ, L"SubsonicQ");
			return archive.getSerializedParameters();
		}
		template<typename T> bool deSerialize(const T& parameters)
		{
			ParameterArchive archive(parameters);
			int error(0);
			error += archive.get(state, std::wregex(L"\\s*State\\s+(0|1)"));
			error += archive.get(referenceLevel, std::wregex(L"\\s*ReferenceLevel\\s+([-+0-9]+)"));
			error += archive.get(referenceOffset, std::wregex(L"\\s*ReferenceOffset\\s+([-+0-9]+)"));
			// attenuation is only an optional parameter
			int errorAtt = archive.get(attenuation, std::wregex(L"\\s*Attenuation\\s+((1((\\.|,)0+)?)|(0((\\.|,)[0-9]+)?))"));
			if (errorAtt > 0)
			{
				attenuation = 1.0;
			}
			// all remaining parameters are optional (defaults preserve the original behavior)
			int errorOpt = 0;
			errorOpt += archive.get(lowShelfFreq, std::wregex(L"\\s*LowShelfFreq\\s+([-+0-9]+((\\.|,)[0-9]+)?)"));
			errorOpt += archive.get(lowShelfSlope, std::wregex(L"\\s*LowShelfSlope\\s+([-+0-9]+((\\.|,)[0-9]+)?)"));
			errorOpt += archive.get(lowShelfGainRatio, std::wregex(L"\\s*LowShelfGainRatio\\s+([-+0-9]+((\\.|,)[0-9]+)?)"));
			errorOpt += archive.get(highShelfFreq, std::wregex(L"\\s*HighShelfFreq\\s+([-+0-9]+((\\.|,)[0-9]+)?)"));
			errorOpt += archive.get(highShelfSlope, std::wregex(L"\\s*HighShelfSlope\\s+([-+0-9]+((\\.|,)[0-9]+)?)"));
			errorOpt += archive.get(highShelfGainRatio, std::wregex(L"\\s*HighShelfGainRatio\\s+([-+0-9]+((\\.|,)[0-9]+)?)"));
			errorOpt += archive.get(subsonicState, std::wregex(L"\\s*SubsonicState\\s+(0|1)"));
			errorOpt += archive.get(subsonicCutoff, std::wregex(L"\\s*SubsonicCutoff\\s+([-+0-9]+((\\.|,)[0-9]+)?)"));
			errorOpt += archive.get(subsonicOrder, std::wregex(L"\\s*SubsonicOrder\\s+([0-9]+)"));
			errorOpt += archive.get(subsonicQ, std::wregex(L"\\s*SubsonicQ\\s+([-+0-9]+((\\.|,)[0-9]+)?)"));
			if (subsonicOrder < 1)
				subsonicOrder = 1;
			if (subsonicOrder > 8)
				subsonicOrder = 8;
			if (subsonicQ <= 0.0f)
				subsonicQ = 0.7071f;
			return error == 0 ? false : true;
		}
		FilterParameters()
			: _isInitialized(false) {};
		template<typename T> FilterParameters(T input)
		{
			_isInitialized = !deSerialize<T>(input);
		}
		bool isInitialized()
		{
			return _isInitialized;
		}
private:
		bool _isInitialized;
	};

	LoudnessCorrectionFilter(const FilterParameters& fParameters);
	virtual ~LoudnessCorrectionFilter();
	virtual bool getInPlace() {return true;}
	virtual std::vector<std::wstring> initialize(float sampleRate, unsigned maxFrameCount, std::vector<std::wstring> channelNames);
	virtual void process(double** output, double** input, unsigned frameCount);

private:
	void getLShelfParamter(const double& volume, double& frequence, double& q, double& gain, double& preAmp);
	void getHShelfParamter(const double& volume, double& frequence, double& q, double& gain);
	void upDateBiquadCoefficients(const double& freq, const double& bandwidthOrQOrS, const double& dbGain, bool highshelf);
	bool upDateNeutral();

	void* _parameterUpdateThreadHandle;
	static unsigned long __stdcall parameterUpdateThread(void* parameter);
	void* _stopParameterUpdateThreadEvent;
	void* _parameterchangedEvent;
	CRITICAL_SECTION _parameterUpdateSection;

	bool isSubsonicActive() const;

	FilterParameters _parameters;
	size_t _channelCount;
	float _sampleRate;
	double _attFactor;
	std::vector<BiQuad> _lowShelfBiquads;
	std::vector<BiQuad> _highShelfBiquads;
	// subsonic filter: one cascade of 2nd order high pass sections per channel
	std::vector<std::vector<BiQuad>> _subsonicBiquads;

	bool _neutral;
	bool _neutralUpDate;
	double _tempResult;
	double _aLS[4];
	double _a0LS;
	double _aHS[4];
	double _a0HS;
};
#pragma AVRT_VTABLES_END
