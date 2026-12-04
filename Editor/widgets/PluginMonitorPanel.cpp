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

#include <QHBoxLayout>
#include <QLabel>
#include <QStyle>
#include <QVBoxLayout>
#include "Editor/helpers/GUIHelper.h"
#include "LiveSignalWidgets.h"
#include "PluginMonitorPanel.h"

PluginMonitorPanel::PluginMonitorPanel(QWidget* parent)
	: QFrame(parent)
{
	setObjectName("monitorPanel");

	QVBoxLayout* root = new QVBoxLayout(this);
	int m = GUIHelper::scale(10);
	root->setContentsMargins(m, m, m, m);
	root->setSpacing(GUIHelper::scale(8));

	QHBoxLayout* title = new QHBoxLayout();
	title->setSpacing(GUIHelper::scale(6));
	liveDot = new QWidget(this);
	liveDot->setObjectName("liveDot");
	liveDot->setAttribute(Qt::WA_StyledBackground, true);
	liveDot->setProperty("live", false);
	liveDot->setFixedSize(GUIHelper::scale(8), GUIHelper::scale(8));
	QLabel* titleLabel = new QLabel(tr("Live signal"), this);
	titleLabel->setObjectName("monitorTitle");
	title->addWidget(liveDot);
	title->addWidget(titleLabel);
	title->addStretch(1);
	root->addLayout(title);

	QHBoxLayout* meters = new QHBoxLayout();
	meters->setSpacing(GUIHelper::scale(6));
	inMeter = new LevelMeterWidget(tr("IN"), this);
	outMeter = new LevelMeterWidget(tr("OUT"), this);
	meters->addWidget(inMeter, 1);
	meters->addWidget(outMeter, 1);
	root->addLayout(meters, 1);

	scope = new ScopeWidget(this);
	root->addWidget(scope);

	statusLabel = new QLabel(this);
	statusLabel->setWordWrap(true);
	statusLabel->setForegroundRole(QPalette::PlaceholderText);
	QFont f = statusLabel->font();
	f.setPointSizeF(f.pointSizeF() * 0.9);
	statusLabel->setFont(f);
	root->addWidget(statusLabel);

	setFixedWidth(GUIHelper::scale(190));

	timer.setTimerType(Qt::PreciseTimer);
	timer.setInterval(33);
	connect(&timer, &QTimer::timeout, this, &PluginMonitorPanel::refresh);

	setState(WaitingForEngine, QString());
	timer.start();
}

void PluginMonitorPanel::setLibraryPath(const std::wstring& path)
{
	if (libPath == path)
		return;
	libPath = path;
	slot = -1;
	ticksSinceLookup = 1000;
	lastScopeWrite = 0;
}

void PluginMonitorPanel::setMonitoringEnabled(bool value)
{
	enabled = value;
	if (!enabled)
	{
		inMeter->clearLevels();
		outMeter->clearLevels();
		scope->clear();
		setState(Disabled, QString());
		timer.stop();
	}
	else
	{
		setState(WaitingForEngine, QString());
		timer.start();
	}
}

bool PluginMonitorPanel::isLive() const
{
	return state == Live;
}

void PluginMonitorPanel::setState(State newState, const QString& detail)
{
	bool wasLive = state == Live;
	state = newState;

	QString text;
	switch (newState)
	{
	case Disabled:
		text = tr("Live monitor is off. Enable it in Options and save the configuration.");
		break;
	case WaitingForEngine:
		text = tr("Waiting for the audio engine. Save the configuration so the plugin is loaded with live monitoring.");
		break;
	case Idle:
		text = tr("Plugin found, but no audio is playing.");
		break;
	case Live:
		text = detail;
		break;
	}
	statusLabel->setText(text);

	bool live = newState == Live;
	if (liveDot->property("live").toBool() != live)
	{
		liveDot->setProperty("live", live);
		liveDot->style()->unpolish(liveDot);
		liveDot->style()->polish(liveDot);
	}

	if (wasLive != live)
		emit liveChanged(live, lastSampleRate);
}

void PluginMonitorPanel::refresh()
{
	if (!enabled)
		return;

	if (!reader.isOpen() && !reader.open())
	{
		if (state != WaitingForEngine)
			setState(WaitingForEngine, QString());
		return;
	}

	// the slot of this plugin can appear later or move after a config reload
	if (slot < 0 || ++ticksSinceLookup >= 15)
	{
		slot = reader.findSlot(libPath);
		ticksSinceLookup = 0;
	}
	if (slot < 0)
	{
		if (state != WaitingForEngine)
			setState(WaitingForEngine, QString());
		inMeter->clearLevels();
		outMeter->clearLevels();
		scope->clear();
		return;
	}

	LevelTap::Snapshot snap;
	if (!reader.read(slot, snap) || !snap.valid)
		return;

	int ch = (int)qMin<unsigned>(snap.channelCount, LevelTap::kMaxMeterChannels);
	if (ch < 1)
		ch = 1;
	// keep the card compact: show up to two channels per side (the first two are the front channels)
	int shown = qMin(ch, 2);

	if (snap.live)
	{
		lastSampleRate = (int)snap.sampleRate;
		inMeter->setLevels(snap.peakIn, snap.rmsIn, shown);
		outMeter->setLevels(snap.peakOut, snap.rmsOut, shown);

		if (snap.scopeWrite != lastScopeWrite)
		{
			lastScopeWrite = snap.scopeWrite;
			const unsigned cols = 160;
			QVector<float> data(cols * 4);
			reader.readScope(slot, data.data(), cols);
			scope->setColumns(data);
		}

		setState(Live, tr("%1 kHz, %2 channels").arg(snap.sampleRate / 1000.0, 0, 'f', 1).arg(snap.channelCount));
	}
	else
	{
		float zero[LevelTap::kMaxMeterChannels] = {};
		inMeter->setLevels(zero, zero, shown);
		outMeter->setLevels(zero, zero, shown);
		if (state != Idle)
			setState(Idle, QString());
	}
}
