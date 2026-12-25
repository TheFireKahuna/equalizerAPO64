/*
    This file is part of EqualizerAPO, a system-wide equalizer.
    Copyright (C) 2014  Jonas Thedering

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
#include <vector>
#include <string>
#ifndef _M_ARM64
#include <immintrin.h>
#endif

#pragma AVRT_VTABLES_BEGIN
class BiQuadFilter : public IFilter
{
public:
    BiQuadFilter(BiQuad::Type type, double dbGain, double freq, double bandwidthOrQOrS, bool isBandwidthOrS, bool isCornerFreq, unsigned order = 2, bool qGiven = true);
    virtual ~BiQuadFilter() = default;

    bool getInPlace() override { return true; }
    std::vector<std::wstring> initialize(float sampleRate, unsigned maxFrameCount, std::vector<std::wstring> channelNames) override;
    void process(double** output, double** input, unsigned frameCount) override;

    BiQuad::Type getType() const;
    double getDbGain() const;
    double getFreq() const;
    double getBandwidthOrQOrS() const;
    bool getIsBandwidthOrS() const;
    bool getIsCornerFreq() const;
    unsigned getOrder() const;

private:
    BiQuad::Type type;
    double dbGain;
    double freq;
    double bandwidthOrQOrS;
    bool isBandwidthOrS;
    bool isCornerFreq;
    unsigned order;
    bool qGiven;

    size_t channelCount;
    unsigned sectionCount;

    // Coefficient and state vectors (using unaligned SIMD loads/stores),
    // laid out per section: index = section * channelCount + channel
    std::vector<double> a0, a1, a2, b1, b2; // Coefficients
    std::vector<double> x1, x2, y1, y2;     // State variables

    void processSections(double** output, double** input, unsigned frameCount);

#if defined(__AVX512F__) && !defined(_M_ARM64)
    void process_avx512(double** output, double** input, unsigned frameCount, unsigned startChannel, unsigned numChannels, size_t base);
#endif
#if (defined(__AVX2__) || defined(__AVX512F__)) && !defined(_M_ARM64) // AVX2 is part of AVX
    void process_avx256(double** output, double** input, unsigned frameCount, unsigned startChannel, unsigned numChannels, size_t base);
#endif
    // Use AVX for the 128-bit FMA path if available, otherwise plain SSE2
#if !defined(_M_ARM64)
    void process_sse128(double** output, double** input, unsigned frameCount, unsigned startChannel, unsigned numChannels, size_t base);
#endif
    void process_scalar(double** output, double** input, unsigned frameCount, unsigned startChannel, size_t base);
};
#pragma AVRT_VTABLES_END
