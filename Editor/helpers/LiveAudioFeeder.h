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

#pragma once

#include <QObject>
#include <QTimer>
#include <string>
#include <vector>
#include "helpers/LevelTap.h"

class VSTPluginInstance;

// Feeds the live input signal of a plugin (published by the audio engine, see LevelTap.h)
// into the Editor's own instance of that plugin. The processed output is discarded; the point
// is that the plugin's GUI (spectrum analyzers, meters, gain reduction, ...) reacts to real audio.
class LiveAudioFeeder : public QObject
{
	Q_OBJECT

public:
	explicit LiveAudioFeeder(QObject* parent = nullptr);
	~LiveAudioFeeder();

	void setLibraryPath(const std::wstring& libPath);

	// The instance must stay valid until stop() is called.
	void start(VSTPluginInstance* instance);
	void stop();
	bool isRunning() const;
	// true while audio is actually being fed
	bool isFeeding() const;

private slots:
	void tick();

private:
	bool prepare(unsigned sampleRate);
	bool processBlock(unsigned frames);

	static const unsigned kMaxBlock = 2048;

	std::wstring libPath;
	VSTPluginInstance* instance = nullptr;
	LevelTap::LevelTapReader reader;
	int slot = -1;
	int ticksSinceLookup = 0;
	uint64_t position = 0;
	unsigned preparedSampleRate = 0;
	bool processing = false;
	bool feeding = false;
	bool crashed = false;
	QTimer timer;

	std::vector<float> inData, outData;
	std::vector<float*> inPtrs, outPtrs;
	std::vector<float> left, right;
};
