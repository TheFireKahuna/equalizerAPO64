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

#include <QFrame>
#include <QTimer>
#include <string>
#include "helpers/LevelTap.h"

class QLabel;
class LevelMeterWidget;
class ScopeWidget;

// "Live signal" card shown next to a plugin's GUI: input/output meters and waveform
// of the audio that currently flows through the plugin inside the audio engine.
class PluginMonitorPanel : public QFrame
{
	Q_OBJECT

public:
	explicit PluginMonitorPanel(QWidget* parent = nullptr);

	void setLibraryPath(const std::wstring& libPath);
	// false if the plugin line was not configured with "LiveMonitor on" (nothing is published then)
	void setMonitoringEnabled(bool enabled);

	bool isLive() const;

signals:
	void liveChanged(bool live, int sampleRate);

private slots:
	void refresh();

private:
	enum State { Disabled, WaitingForEngine, Idle, Live };
	void setState(State state, const QString& detail);

	std::wstring libPath;
	bool enabled = true;
	State state = WaitingForEngine;
	int lastSampleRate = 0;

	LevelTap::LevelTapReader reader;
	int slot = -1;
	int ticksSinceLookup = 0;
	unsigned lastScopeWrite = 0;

	QTimer timer;
	QLabel* statusLabel;
	QWidget* liveDot;
	LevelMeterWidget* inMeter;
	LevelMeterWidget* outMeter;
	ScopeWidget* scope;
};
