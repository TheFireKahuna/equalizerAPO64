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

#include <QElapsedTimer>
#include <QVector>
#include <QWidget>

// Vertical peak/RMS meters with peak hold and clip indicator.
class LevelMeterWidget : public QWidget
{
	Q_OBJECT

public:
	explicit LevelMeterWidget(const QString& caption, QWidget* parent = nullptr);

	// linear amplitudes (1.0 = 0 dBFS)
	void setLevels(const float* peaks, const float* rms, int channelCount);
	void clearLevels();

	QSize sizeHint() const override;
	QSize minimumSizeHint() const override;

protected:
	void paintEvent(QPaintEvent* event) override;
	void mousePressEvent(QMouseEvent* event) override;

private:
	static float toDb(float linear);
	float dbToFraction(float db) const;

	QString caption;
	QVector<float> peakDb, rmsDb, holdDb;
	QVector<qint64> holdSince;
	QVector<bool> clipped;
	QElapsedTimer clock;
	qint64 lastUpdate = 0;
};

// Scrolling waveform (min/max columns) of input and output.
class ScopeWidget : public QWidget
{
	Q_OBJECT

public:
	explicit ScopeWidget(QWidget* parent = nullptr);

	// columns: count * 4 floats (minIn, maxIn, minOut, maxOut), oldest first
	void setColumns(const QVector<float>& columns);
	void clear();

	QSize sizeHint() const override;
	QSize minimumSizeHint() const override;

protected:
	void paintEvent(QPaintEvent* event) override;

private:
	QVector<float> columns;
};
