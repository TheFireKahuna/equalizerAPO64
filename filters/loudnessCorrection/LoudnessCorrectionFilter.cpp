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

#include "stdafx.h"
#include "LoudnessCorrectionFilter.h"
#include "helpers/MemoryHelper.h"

#include "VolumeController.h"

#ifndef _USE_MATH_DEFINES
#define _USE_MATH_DEFINES
#endif
#include <math.h>

LoudnessCorrectionFilter::LoudnessCorrectionFilter(const FilterParameters& fParameters)
{
	_parameters = fParameters;
	if (_parameters.attenuation > 1.0)
	{
		_parameters.attenuation = 1.0;
	}
	if (_parameters.attenuation < 0.0)
	{
		_parameters.attenuation = 0.0;
	}
	InitializeCriticalSection(&_parameterUpdateSection);
}

LoudnessCorrectionFilter::~LoudnessCorrectionFilter()
{
	if (_stopParameterUpdateThreadEvent)
	{
		SetEvent(_stopParameterUpdateThreadEvent);
	}
	WaitForSingleObject(_parameterUpdateThreadHandle, INFINITE);
	DeleteCriticalSection(&_parameterUpdateSection);
	CloseHandle(_stopParameterUpdateThreadEvent);
	CloseHandle(_parameterUpdateThreadHandle);
	CloseHandle(_parameterchangedEvent);
}

std::vector<std::wstring> LoudnessCorrectionFilter::initialize(float sampleRate, unsigned maxFrameCount, std::vector<std::wstring> channelNames)
{
	this->_channelCount = channelNames.size();
	_lowShelfBiquads.resize(_channelCount);
	_highShelfBiquads.resize(_channelCount);
	_sampleRate = sampleRate;
	_attFactor = 1.0;
	_neutral = true;

	double freqLS = _parameters.lowShelfFreq, qLS = _parameters.lowShelfSlope, gainLS = 0;
	double freqHS = _parameters.highShelfFreq, qHS = _parameters.highShelfSlope, gainHS = 0;
	VolumeController VolumeController;
	double vol;
	HRESULT res = VolumeController.getVolume(vol);
	if (res == S_OK)
	{
		double preAmp;
		getLShelfParamter(vol, freqLS, qLS, gainLS, preAmp);
		_attFactor = exp(preAmp / 6 * log(2));
		getHShelfParamter(vol + (double)preAmp, freqHS, qHS, gainHS);
		_neutral = std::max<double>(std::abs(gainLS), std::abs(gainHS)) < 0.2 ? true : false;
	}

	for (unsigned i = 0; i < _channelCount; i++)
	{
		_lowShelfBiquads[i] = BiQuad(BiQuad::LOW_SHELF, gainLS, freqLS, _sampleRate, qLS, false);
		_highShelfBiquads[i] = BiQuad(BiQuad::HIGH_SHELF, gainHS, freqHS, _sampleRate, qHS, false);
	}

	_subsonicBiquads.clear();
	if (isSubsonicActive())
	{
		_subsonicBiquads.resize(_channelCount);
		for (unsigned i = 0; i < _channelCount; i++)
		{
			_subsonicBiquads[i].reserve(_parameters.subsonicOrder);
			for (int s = 0; s < _parameters.subsonicOrder; s++)
				_subsonicBiquads[i].push_back(BiQuad(BiQuad::HIGH_PASS, 0.0, _parameters.subsonicCutoff, _sampleRate, _parameters.subsonicQ, false));
		}
	}

	_stopParameterUpdateThreadEvent = CreateEvent(NULL, true, false, NULL);
	_parameterchangedEvent = CreateEvent(NULL, true, false, NULL);
	_parameterUpdateThreadHandle = CreateThread(NULL, 0, &parameterUpdateThread, this, 0, NULL);

	return channelNames;
}

bool LoudnessCorrectionFilter::isSubsonicActive() const
{
	return _parameters.state && _parameters.subsonicState && _parameters.subsonicCutoff > 0.0f && _parameters.subsonicOrder > 0;
}

void LoudnessCorrectionFilter::getLShelfParamter(const double& volume, double& frequence, double& q, double& gain, double& preAmp)
{
	frequence = _parameters.lowShelfFreq;
	q = _parameters.lowShelfSlope;
	double volDiff = _parameters.referenceLevel - _parameters.referenceOffset - volume;
	if (volDiff > 0)
	{
		// old: gain=volDiff*0.55*_parameters.attenuation;
		gain = volDiff * _parameters.lowShelfGainRatio / (1 - _parameters.lowShelfGainRatio) * _parameters.attenuation;
		preAmp = -gain;
	}
	else if (volDiff < 0)
	{
		preAmp = 0.0;
		gain = volDiff * _parameters.lowShelfGainRatio * exp(volDiff / 90.0) * _parameters.attenuation;
	}
	else
	{
		gain = 0;
	}
}
void LoudnessCorrectionFilter::getHShelfParamter(const double& volume, double& frequence, double& q, double& gain)
{
	frequence = _parameters.highShelfFreq;
	q = _parameters.highShelfSlope;
	double volDiff = _parameters.referenceLevel - _parameters.referenceOffset - volume;
	if (volDiff > 0)
	{
		gain = volDiff * _parameters.highShelfGainRatio * exp(-volDiff / 100.0) * _parameters.attenuation;
	}
	else if (volDiff < 0)
	{
		// the attenuation factor for falling volume keeps its original relative value (0.175/0.225) so that the default gain ratio (0.225) preserves the original behavior
		gain = volDiff * _parameters.highShelfGainRatio * (0.175 / 0.225) * exp(volDiff / 80.0) * _parameters.attenuation;
	}
	else
	{
		gain = 0;
	}
}

unsigned long __stdcall LoudnessCorrectionFilter::parameterUpdateThread(void* parameter)
{
	LoudnessCorrectionFilter* lCorrection = (LoudnessCorrectionFilter*)parameter;
	VolumeController VolumeController;
	double volOld(lCorrection->_parameters.referenceLevel);
	double vol(lCorrection->_parameters.referenceLevel);
	double freqLS, qLS, gainLS, preAmp;
	double freqHS, qHS, gainHS;
	HRESULT res;
	while (WaitForSingleObject(lCorrection->_stopParameterUpdateThreadEvent, 0) == WAIT_TIMEOUT)
	{
		if (WaitForSingleObject(lCorrection->_parameterchangedEvent, 0) == WAIT_TIMEOUT)
		{
			res = VolumeController.getVolume(vol);
			if (res == S_OK)
			{
				if (vol != volOld)
				{
					lCorrection->getLShelfParamter(vol, freqLS, qLS, gainLS, preAmp);
					lCorrection->_attFactor = exp(preAmp / 6 * log(2));
					lCorrection->getHShelfParamter(vol + (double)preAmp, freqHS, qHS, gainHS);
					lCorrection->upDateBiquadCoefficients(freqHS, qHS, gainHS, true);
					lCorrection->upDateBiquadCoefficients(freqLS, qLS, gainLS, false);
					volOld = vol;

					lCorrection->_neutralUpDate = std::max<double>(std::abs(gainLS), std::abs(gainHS)) < 0.2 ? true : false;

					SetEvent(lCorrection->_parameterchangedEvent);
				}
			}
		}
		Sleep(10);
		// ==========================
	}
	return 0;
}

bool LoudnessCorrectionFilter::upDateNeutral()
{
	return _neutralUpDate;
}

#pragma AVRT_CODE_BEGIN
void LoudnessCorrectionFilter::process(double** output, double** input, unsigned frameCount)
{
	if (_parameters.state == false)
	{
		for (unsigned int j = 0; j < frameCount; j++)
		{
			for (unsigned i = 0; i < _channelCount; i++)
			{
				output[i][j] = input[i][j];
			}
		}
		output = input;
		return;
	}
	bool subsonicActive = isSubsonicActive();
	if (WaitForSingleObject(_parameterchangedEvent, 0) == WAIT_OBJECT_0)
	{
		for (unsigned i = 0; i < _channelCount; i++)
		{
			_lowShelfBiquads[i].setCoefficients(_aLS, _a0LS);
			_highShelfBiquads[i].setCoefficients(_aHS, _a0HS);
		}
		_neutral = upDateNeutral();
		ResetEvent(_parameterchangedEvent);
	}
	for (unsigned i = 0; i < _channelCount; i++)
	{
		double* inputChannel = input[i];
		double* outputChannel = output[i];
		for (unsigned j = 0; j < frameCount; j++)
		{
			_tempResult = _lowShelfBiquads[i].process(inputChannel[j]);
			_lowShelfBiquads[i].removeDenormals();
			_tempResult *= _attFactor;
			_tempResult = (double)_highShelfBiquads[i].process(_tempResult);
			_highShelfBiquads[i].removeDenormals();

			// the subsonic filter must not be bypassed by the "neutral" state of the loudness shelves
			if (subsonicActive)
			{
				for (size_t s = 0; s < _subsonicBiquads[i].size(); s++)
				{
					_tempResult = _subsonicBiquads[i][s].process(_tempResult);
					_subsonicBiquads[i][s].removeDenormals();
				}
				outputChannel[j] = _tempResult;
			}
			// if there is nearly no loudness correction necessary => set output=input to achive best quality
			else if (_neutral)
			{
				outputChannel[j] = inputChannel[j];
			}
			else
			{
				outputChannel[j] = _tempResult;
			}
		}
	}
}

void LoudnessCorrectionFilter::upDateBiquadCoefficients(const double& freq, const double& bandwidthOrQOrS, const double& dbGain, bool highshelf)
{
	double A;
	A = pow(10, dbGain / 40);

	double omega = 2 * M_PI * freq / _sampleRate;
	double sn = sin(omega);
	double cs = cos(omega);
	double alpha;
	double beta = -1;

	alpha = sn / 2 * sqrt((A + 1 / A) * (1 / bandwidthOrQOrS - 1) + 2);
	beta = 2 * sqrt(A) * alpha;

	double a0;
	TryEnterCriticalSection(&_parameterUpdateSection);
	if (highshelf)
	{
		a0 = (A + 1) - (A - 1) * cs + beta;
		_a0HS = (double)((A * ((A + 1) + (A - 1) * cs + beta)) / a0);
		_aHS[0] = (double)((-2 * A * ((A - 1) + (A + 1) * cs)) / a0);
		_aHS[1] = (double)((A * ((A + 1) + (A - 1) * cs - beta)) / a0);

		_aHS[2] = (double)((2 * ((A - 1) - (A + 1) * cs)) / a0);
		_aHS[3] = (double)(((A + 1) - (A - 1) * cs - beta) / a0);
	}
	else
	{
		a0 = (A + 1) + (A - 1) * cs + beta;
		_a0LS = (double)((A * ((A + 1) - (A - 1) * cs + beta)) / a0);
		_aLS[0] = (double)((2 * A * ((A - 1) - (A + 1) * cs)) / a0);
		_aLS[1] = (double)((A * ((A + 1) - (A - 1) * cs - beta)) / a0);

		_aLS[2] = (double)((-2 * ((A - 1) + (A + 1) * cs)) / a0);
		_aLS[3] = (double)(((A + 1) + (A - 1) * cs - beta) / a0);
	}
	LeaveCriticalSection(&_parameterUpdateSection);
}
#pragma AVRT_CODE_END
