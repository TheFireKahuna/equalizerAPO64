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

#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <cmath>
#include "Editor/ModernTheme.h"
#include "Editor/helpers/GUIHelper.h"
#include "LiveSignalWidgets.h"

static const float kMinDb = -60.0f;
static const float kMaxDb = 3.0f;

// ------------------------------------------------------------------ meters
LevelMeterWidget::LevelMeterWidget(const QString& caption, QWidget* parent)
	: QWidget(parent), caption(caption)
{
	clock.start();
	setAttribute(Qt::WA_OpaquePaintEvent, false);
}

QSize LevelMeterWidget::sizeHint() const
{
	return QSize(GUIHelper::scale(64), GUIHelper::scale(150));
}

QSize LevelMeterWidget::minimumSizeHint() const
{
	return QSize(GUIHelper::scale(44), GUIHelper::scale(90));
}

float LevelMeterWidget::toDb(float linear)
{
	return linear <= 0.000001f ? -120.0f : 20.0f * log10f(linear);
}

float LevelMeterWidget::dbToFraction(float db) const
{
	float f = (db - kMinDb) / (kMaxDb - kMinDb);
	return f < 0.0f ? 0.0f : (f > 1.0f ? 1.0f : f);
}

void LevelMeterWidget::setLevels(const float* peaks, const float* rms, int channelCount)
{
	if (channelCount != peakDb.size())
	{
		peakDb.fill(-120.0f, channelCount);
		rmsDb.fill(-120.0f, channelCount);
		holdDb.fill(-120.0f, channelCount);
		holdSince.fill(0, channelCount);
		clipped.fill(false, channelCount);
	}

	qint64 now = clock.elapsed();
	float dt = (now - lastUpdate) / 1000.0f;
	lastUpdate = now;
	if (dt > 0.25f)
		dt = 0.25f;

	for (int c = 0; c < channelCount; c++)
	{
		peakDb[c] = toDb(peaks[c]);
		rmsDb[c] = toDb(rms[c]);
		if (peaks[c] >= 1.0f)
			clipped[c] = true;

		// hold for 1.2 s, then fall with 24 dB/s
		if (peakDb[c] >= holdDb[c])
		{
			holdDb[c] = peakDb[c];
			holdSince[c] = now;
		}
		else if (now - holdSince[c] > 1200)
		{
			float fallen = holdDb[c] - 24.0f * dt;
			holdDb[c] = fallen > peakDb[c] ? fallen : peakDb[c];
		}
	}
	update();
}

void LevelMeterWidget::clearLevels()
{
	peakDb.clear();
	rmsDb.clear();
	holdDb.clear();
	holdSince.clear();
	clipped.clear();
	update();
}

void LevelMeterWidget::mousePressEvent(QMouseEvent*)
{
	clipped.fill(false);
	update();
}

void LevelMeterWidget::paintEvent(QPaintEvent*)
{
	const ModernColors& col = ModernTheme::colors();
	QPainter p(this);
	p.setRenderHint(QPainter::Antialiasing, true);

	QFont f = font();
	f.setPointSizeF(f.pointSizeF() * 0.85);
	p.setFont(f);
	QFontMetrics fm(f);

	const int captionH = fm.height() + GUIHelper::scale(2);
	QRect area = rect().adjusted(0, captionH, 0, -fm.height() - GUIHelper::scale(2));

	// caption
	p.setPen(col.textMuted);
	p.drawText(QRect(0, 0, width(), captionH), Qt::AlignHCenter | Qt::AlignVCenter, caption);

	int n = peakDb.size();
	if (n == 0)
		n = 2; // draw empty bars so that the layout does not jump

	const int gap = GUIHelper::scale(3);
	const int barW = qMax(GUIHelper::scale(6), qMin(GUIHelper::scale(14), (area.width() - gap * (n + 1)) / n));
	const int total = barW * n + gap * (n - 1);
	int x0 = area.left() + (area.width() - total) / 2;
	const double radius = GUIHelper::scale(3);

	QLinearGradient grad(0, area.bottom(), 0, area.top());
	float f12 = dbToFraction(-12.0f), f3 = dbToFraction(-3.0f);
	grad.setColorAt(0.0, col.ok);
	grad.setColorAt(f12, col.ok);
	grad.setColorAt(qMin(1.0f, f12 + (f3 - f12) * 0.5f), col.warn);
	grad.setColorAt(f3, col.danger);
	grad.setColorAt(1.0, col.danger);

	for (int c = 0; c < n; c++)
	{
		QRectF bar(x0 + c * (barW + gap), area.top(), barW, area.height());

		p.setPen(Qt::NoPen);
		p.setBrush(col.surfaceAlt);
		p.drawRoundedRect(bar, radius, radius);

		if (c < peakDb.size())
		{
			// peak
			double h = dbToFraction(peakDb[c]) * bar.height();
			if (h > 0.5)
			{
				p.save();
				QPainterPath clip;
				clip.addRoundedRect(bar, radius, radius);
				p.setClipPath(clip);
				p.setBrush(grad);
				p.setOpacity(0.55);
				p.drawRect(QRectF(bar.left(), bar.bottom() - h, bar.width(), h));
				// rms
				double hr = dbToFraction(rmsDb[c]) * bar.height();
				p.setOpacity(1.0);
				p.drawRect(QRectF(bar.left() + bar.width() * 0.25, bar.bottom() - hr, bar.width() * 0.5, hr));
				p.restore();
			}

			// hold marker
			double hy = bar.bottom() - dbToFraction(holdDb[c]) * bar.height();
			if (holdDb[c] > kMinDb)
			{
				p.setBrush(col.text);
				p.drawRect(QRectF(bar.left(), hy - 1, bar.width(), 2));
			}

			// clip LED
			p.setBrush(clipped[c] ? col.danger : col.border);
			p.drawRoundedRect(QRectF(bar.left(), area.bottom() + GUIHelper::scale(2), bar.width(), GUIHelper::scale(3)), 1.5, 1.5);
		}
	}

	// dB readout of the loudest channel
	float maxPeak = -120.0f;
	for (float v : peakDb)
		maxPeak = qMax(maxPeak, v);
	QString text = maxPeak <= -100.0f ? QString::fromUtf8("-\u221E") : QString::number(maxPeak, 'f', 1);
	p.setPen(maxPeak >= -0.1f ? col.danger : col.text);
	p.drawText(QRect(0, height() - fm.height(), width(), fm.height()), Qt::AlignHCenter | Qt::AlignVCenter, text);
}

// ------------------------------------------------------------------- scope
ScopeWidget::ScopeWidget(QWidget* parent)
	: QWidget(parent)
{
}

QSize ScopeWidget::sizeHint() const
{
	return QSize(GUIHelper::scale(170), GUIHelper::scale(70));
}

QSize ScopeWidget::minimumSizeHint() const
{
	return QSize(GUIHelper::scale(100), GUIHelper::scale(48));
}

void ScopeWidget::setColumns(const QVector<float>& cols)
{
	columns = cols;
	update();
}

void ScopeWidget::clear()
{
	columns.clear();
	update();
}

void ScopeWidget::paintEvent(QPaintEvent*)
{
	const ModernColors& col = ModernTheme::colors();
	QPainter p(this);
	p.setRenderHint(QPainter::Antialiasing, true);

	QRectF r = rect().adjusted(0.5, 0.5, -0.5, -0.5);
	p.setPen(Qt::NoPen);
	p.setBrush(col.surfaceAlt);
	p.drawRoundedRect(r, GUIHelper::scale(6), GUIHelper::scale(6));

	double midY = r.center().y();
	double halfH = r.height() / 2.0 - 2;

	QPen gridPen(col.border);
	gridPen.setWidth(1);
	p.setPen(gridPen);
	p.drawLine(QPointF(r.left() + 4, midY), QPointF(r.right() - 4, midY));

	int n = columns.size() / 4;
	if (n == 0)
		return;

	double step = (r.width() - 8) / n;
	auto drawBand = [&](int minIdx, int maxIdx, const QColor& color, double alpha) {
		QColor c = color;
		c.setAlphaF(alpha);
		p.setPen(Qt::NoPen);
		p.setBrush(c);
		for (int i = 0; i < n; i++)
		{
			double lo = qBound(-1.0f, columns[i * 4 + minIdx], 1.0f);
			double hi = qBound(-1.0f, columns[i * 4 + maxIdx], 1.0f);
			double y1 = midY - hi * halfH;
			double y2 = midY - lo * halfH;
			if (y2 - y1 < 1.0)
			{
				y1 -= 0.5;
				y2 += 0.5;
			}
			p.drawRect(QRectF(r.left() + 4 + i * step, y1, qMax(1.0, step), y2 - y1));
		}
	};

	drawBand(0, 1, col.textMuted, 0.55); // input
	drawBand(2, 3, col.accent, 0.85); // output
}
