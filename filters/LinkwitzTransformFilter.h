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
#include "BiQuad.h"
#include <string>
#include <vector>

#pragma AVRT_VTABLES_BEGIN
class LinkwitzTransformFilter : public IFilter
{
public:
	LinkwitzTransformFilter(double f0, double q0, double fp, double qp);
	virtual ~LinkwitzTransformFilter();

	bool getInPlace() override { return true; }
	std::vector<std::wstring> initialize(float sampleRate, unsigned maxFrameCount, std::vector<std::wstring> channelNames) override;
	void process(double** output, double** input, unsigned frameCount) override;

	double getF0() const { return f0; }
	double getQ0() const { return q0; }
	double getFp() const { return fp; }
	double getQp() const { return qp; }

	// computes the digital biquad coefficients (b0, b1, b2, a1, a2 in the
	// y[n] = b0*x[n] + b1*x[n-1] + b2*x[n-2] - a1*y[n-1] - a2*y[n-2] form)
	void computeCoefficients(double sampleRate, double(&coefficients)[5]);

private:
	double f0;
	double q0;
	double fp;
	double qp;

	unsigned channelCount;
	BiQuad* biQuads;
};
#pragma AVRT_VTABLES_END
