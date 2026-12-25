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

#include "stdafx.h"
#define _USE_MATH_DEFINES
#include <cmath>
#include <sstream>

#include "helpers/MemoryHelper.h"
#include "helpers/LogHelper.h"
#include "LinkwitzTransformFilter.h"

using namespace std;

#define IS_DENORMAL(d) (abs(d) < DBL_MIN)

LinkwitzTransformFilter::LinkwitzTransformFilter(double f0, double q0, double fp, double qp)
	: f0(f0), q0(q0), fp(fp), qp(qp), channelCount(0), biQuads(NULL)
{
}

LinkwitzTransformFilter::~LinkwitzTransformFilter()
{
	if (biQuads != NULL)
		MemoryHelper::free(biQuads);
}

void LinkwitzTransformFilter::computeCoefficients(double sampleRate, double(&coefficients)[5])
{
	// Second-order Linkwitz transform, equalizing the response of a source
	// system (f0, Q0, e.g. driver in a closed box) to that of a target system
	// (fp, Qp):
	// H(s) = Gp(s) / G0(s) = (f0/fp)^2 * (s^2/w0^2 + s/(w0*Q0) + 1) / (s^2/wp^2 + s/(wp*Qp) + 1)
	// transformed to the digital domain via the bilinear transform with
	// pre-warping at f0 so that the source alignment is matched exactly.
	// The asymptotic low frequency gain is 20*log10((f0/fp)^2) = 40*log10(f0/fp) dB.
	double c = 1.0 / tan(M_PI * f0 / sampleRate);
	double scale = (f0 / fp) * (f0 / fp);
	double A = scale; // (f0/fp)^2, factor of the target's w^2 term
	double B = f0 / (fp * qp); // (f0/fp)/Qp, factor of the target's w term

	// numerator: source system (scaled), denominator: target system
	double n0 = scale * (c * c + c / q0 + 1.0);
	double n1 = scale * (2.0 - 2.0 * c * c);
	double n2 = scale * (c * c - c / q0 + 1.0);

	double d0 = A * c * c + B * c + 1.0;
	double d1 = 2.0 - 2.0 * A * c * c;
	double d2 = A * c * c - B * c + 1.0;

	coefficients[0] = n0 / d0;
	coefficients[1] = n1 / d0;
	coefficients[2] = n2 / d0;
	coefficients[3] = d1 / d0;
	coefficients[4] = d2 / d0;
}

vector<wstring> LinkwitzTransformFilter::initialize(float sampleRate, unsigned maxFrameCount, vector<wstring> channelNames)
{
	channelCount = (unsigned)channelNames.size();

	if (biQuads != NULL)
		MemoryHelper::free(biQuads);
	biQuads = (BiQuad*)MemoryHelper::alloc(channelCount * sizeof(BiQuad));
	memset(biQuads, 0, channelCount * sizeof(BiQuad));

	double coefficients[5];
	computeCoefficients(sampleRate, coefficients);

	// BiQuad stores the coefficients as a0 (input gain), a[0] (x1), a[1] (x2),
	// a[2] (y1), a[3] (y2) with the y terms subtracted during processing
	double ain[4];
	ain[0] = coefficients[1];
	ain[1] = coefficients[2];
	ain[2] = coefficients[3];
	ain[3] = coefficients[4];
	for (unsigned i = 0; i < channelCount; i++)
	{
		biQuads[i].setCoefficients(ain, coefficients[0]);
		biQuads[i].removeDenormals();
	}

	wstringstream stream;
	stream << L"Linkwitz transform from " << f0 << L" Hz (Q " << q0 << L") to " << fp << L" Hz (Q " << qp << L"), b0=" << coefficients[0] << L" b1=" << coefficients[1] << L" b2=" << coefficients[2] << L" a1=" << coefficients[3] << L" a2=" << coefficients[4];
	TraceF(L"%s", stream.str().c_str());

	return channelNames;
}

#pragma AVRT_CODE_BEGIN
void LinkwitzTransformFilter::process(double** output, double** input, unsigned frameCount)
{
	for (unsigned i = 0; i < channelCount; i++)
	{
		double* inputChannel = input[i];
		double* outputChannel = output[i];
		BiQuad* biQuad = biQuads + i;
		for (unsigned j = 0; j < frameCount; j++)
		{
			double sample = inputChannel[j];
			outputChannel[j] = biQuad->process(sample);
			biQuad->removeDenormals();
		}
	}
}
#pragma AVRT_CODE_END
