/*
    This file is part of Equalizer APO, a system-wide equalizer.
    Copyright (C) 2017  Jonas Thedering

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

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <algorithm>
#include <cstring>
#include "helpers/VSTPluginInstance.h"
#include "helpers/LogHelper.h"
#include "LiveAudioFeeder.h"

// Plug-ins may crash; keep that away from the Editor. No objects with destructors in these functions.
static bool safeProcess(VSTPluginInstance* instance, float** in, float** out, int frames)
{
	__try
	{
		if (instance->canReplacing())
			instance->processReplacing(in, out, frames);
		else
			instance->process(in, out, frames);
		return true;
	}
	__except (EXCEPTION_EXECUTE_HANDLER)
	{
		return false;
	}
}

static bool safePrepare(VSTPluginInstance* instance, float sampleRate, int block)
{
	__try
	{
		instance->prepareForProcessing(sampleRate, block);
		instance->startProcessing();
		return true;
	}
	__except (EXCEPTION_EXECUTE_HANDLER)
	{
		return false;
	}
}

static void safeStop(VSTPluginInstance* instance)
{
	__try
	{
		instance->stopProcessing();
	}
	__except (EXCEPTION_EXECUTE_HANDLER)
	{
	}
}

LiveAudioFeeder::LiveAudioFeeder(QObject* parent)
	: QObject(parent)
{
	left.resize(kMaxBlock);
	right.resize(kMaxBlock);

	timer.setTimerType(Qt::PreciseTimer);
	timer.setInterval(8);
	connect(&timer, &QTimer::timeout, this, &LiveAudioFeeder::tick);
}

LiveAudioFeeder::~LiveAudioFeeder()
{
	stop();
}

void LiveAudioFeeder::setLibraryPath(const std::wstring& path)
{
	if (path != libPath)
	{
		libPath = path;
		slot = -1;
		ticksSinceLookup = 1000;
	}
}

void LiveAudioFeeder::start(VSTPluginInstance* newInstance)
{
	if (instance == newInstance && timer.isActive())
		return;

	stop();
	instance = newInstance;
	crashed = false;
	position = 0;
	timer.start();
}

void LiveAudioFeeder::stop()
{
	timer.stop();
	if (instance != nullptr && processing)
		safeStop(instance);
	processing = false;
	feeding = false;
	preparedSampleRate = 0;
	instance = nullptr;
}

bool LiveAudioFeeder::isRunning() const
{
	return timer.isActive();
}

bool LiveAudioFeeder::isFeeding() const
{
	return feeding;
}

bool LiveAudioFeeder::prepare(unsigned sampleRate)
{
	if (processing)
		safeStop(instance);
	processing = false;

	int inCh = std::max(instance->numInputs(), 1);
	int outCh = std::max(instance->numOutputs(), 1);
	inData.assign((size_t)inCh * kMaxBlock, 0.0f);
	outData.assign((size_t)outCh * kMaxBlock, 0.0f);
	inPtrs.assign(inCh, nullptr);
	outPtrs.assign(outCh, nullptr);
	for (int c = 0; c < inCh; c++)
		inPtrs[c] = inData.data() + (size_t)c * kMaxBlock;
	for (int c = 0; c < outCh; c++)
		outPtrs[c] = outData.data() + (size_t)c * kMaxBlock;

	if (!safePrepare(instance, (float)sampleRate, (int)kMaxBlock))
	{
		crashed = true;
		return false;
	}

	processing = true;
	preparedSampleRate = sampleRate;
	return true;
}

bool LiveAudioFeeder::processBlock(unsigned frames)
{
	int inCh = instance->numInputs();
	// channel 0/1 carry the tapped signal, everything else is silent
	for (int c = 0; c < inCh; c++)
	{
		float* dst = inPtrs[c];
		if (c == 0)
			std::memcpy(dst, left.data(), frames * sizeof(float));
		else if (c == 1)
			std::memcpy(dst, right.data(), frames * sizeof(float));
		else
			std::memset(dst, 0, frames * sizeof(float));
	}

	return safeProcess(instance, inPtrs.data(), outPtrs.data(), (int)frames);
}

void LiveAudioFeeder::tick()
{
	if (instance == nullptr || crashed)
		return;

	if (!reader.isOpen() && !reader.open())
	{
		feeding = false;
		return;
	}

	if (slot < 0 || ++ticksSinceLookup >= 60)
	{
		slot = reader.findSlot(libPath);
		ticksSinceLookup = 0;
	}
	if (slot < 0)
	{
		feeding = false;
		return;
	}

	LevelTap::Snapshot snap;
	if (!reader.read(slot, snap) || !snap.live || snap.sampleRate == 0)
	{
		feeding = false;
		position = 0; // resync when the stream returns
		return;
	}

	if (!processing || preparedSampleRate != snap.sampleRate)
	{
		if (!prepare(snap.sampleRate))
		{
			feeding = false;
			return;
		}
	}

	// drain what the audio engine produced since the last tick (bounded so the GUI stays responsive)
	for (int i = 0; i < 4; i++)
	{
		unsigned n = reader.readTap(slot, position, left.data(), right.data(), kMaxBlock);
		if (n == 0)
			break;

		if (!processBlock(n))
		{
			crashed = true;
			feeding = false;
			processing = false;
			LogF(L"The VST plugin crashed while processing live monitor audio in the editor.");
			timer.stop();
			return;
		}
		feeding = true;
	}
}
