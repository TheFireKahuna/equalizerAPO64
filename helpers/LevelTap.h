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

/*
 * LevelTap: a small shared-memory region that lets the Configuration Editor
 * look at the signal that flows through a VST plugin inside the audio engine.
 *
 *  - The APO (running inside audiodg.exe) writes into the region from its
 *    audio thread (LevelTapWriter, lock free, no allocations).
 *  - The Editor maps the region read-only (LevelTapReader) and uses it to
 *      * draw input/output level meters and a scrolling waveform and
 *      * feed the live input signal into its own instance of the plugin so
 *        that the plugin's own GUI (analyzers, meters, ...) moves.
 *
 * One "slot" exists per plugin library path.
 */

#include <atomic>
#include <cstdint>
#include <string>

namespace LevelTap
{
	constexpr int kSlotCount = 16;
	constexpr int kMaxMeterChannels = 8;
	constexpr int kTapChannels = 2;
	constexpr int kTapFrames = 16384; // must be a power of two
	constexpr int kScopeColumns = 256;
	constexpr uint32_t kMagic = 0x4C504145; // 'EAPL'
	constexpr uint32_t kVersion = 1;

	struct Slot
	{
		std::atomic<uint64_t> keyHash; // 0 = unused
		std::atomic<uint64_t> owner; // identifies the writer that currently feeds this slot
		std::atomic<uint32_t> heartbeat; // incremented once per processed block
		std::atomic<uint32_t> sampleRate;
		std::atomic<uint32_t> channelCount;
		std::atomic<uint32_t> tapChannelCount;
		std::atomic<uint32_t> scopeWrite; // total number of scope columns written
		std::atomic<uint64_t> tapWritePos; // total number of frames written to tap ring
		std::atomic<float> peakIn[kMaxMeterChannels];
		std::atomic<float> peakOut[kMaxMeterChannels];
		std::atomic<float> rmsIn[kMaxMeterChannels];
		std::atomic<float> rmsOut[kMaxMeterChannels];
		float scope[kScopeColumns][4]; // minIn, maxIn, minOut, maxOut
		float tap[kTapChannels][kTapFrames];
	};

	struct Region
	{
		uint32_t magic;
		uint32_t version;
		uint32_t slotCount;
		uint32_t slotSize;
		Slot slotArray[kSlotCount]; // not "slots": that is a Qt keyword macro
	};

	// Normalized (full path, lower case) hash of a plugin path. Never 0.
	uint64_t keyForPath(const std::wstring& libPath);

	// ---------------------------------------------------------------- APO side
	class LevelTapWriter
	{
	public:
		~LevelTapWriter();

		// Not realtime safe. Returns false if the region is not available.
		bool attach(const std::wstring& libPath, unsigned channelCount, float sampleRate);
		void detach();

		// Realtime safe. Does nothing if not attached.
		void process(double* const* input, double* const* output, unsigned channelCount, unsigned frameCount);

	private:
		Region* region = nullptr;
		Slot* slot = nullptr;
		uint64_t token = 0;
		unsigned meterChannels = 0;
		float releaseCoeffPerSecond = 0.0f;
		float peakInState[kMaxMeterChannels] = {};
		float peakOutState[kMaxMeterChannels] = {};
		float rmsInState[kMaxMeterChannels] = {};
		float rmsOutState[kMaxMeterChannels] = {};
		unsigned sampleRateInt = 48000;
		unsigned scopeFrames = 0;
		float accMinIn = 0.0f, accMaxIn = 0.0f, accMinOut = 0.0f, accMaxOut = 0.0f;
	};

	// ------------------------------------------------------------- Editor side
	struct Snapshot
	{
		bool valid = false;
		bool live = false; // heartbeat is advancing
		unsigned sampleRate = 0;
		unsigned channelCount = 0;
		unsigned tapChannelCount = 0;
		float peakIn[kMaxMeterChannels] = {};
		float peakOut[kMaxMeterChannels] = {};
		float rmsIn[kMaxMeterChannels] = {};
		float rmsOut[kMaxMeterChannels] = {};
		unsigned scopeWrite = 0;
	};

	class LevelTapReader
	{
	public:
		LevelTapReader();
		~LevelTapReader();

		bool open(); // safe to call repeatedly; retries if the APO has not created the region yet
		bool isOpen() const;

		int findSlot(const std::wstring& libPath) const;
		bool read(int slotIndex, Snapshot& snapshot);
		// copies the last 'count' scope columns (oldest first); each column is 4 floats
		void readScope(int slotIndex, float* dest, unsigned count) const;

		// Reads tap audio. 'position' is the reader's own frame counter; it is
		// initialised/re-synchronised automatically when it is too far behind.
		// Returns the number of frames copied (0 if nothing new).
		unsigned readTap(int slotIndex, uint64_t& position, float* left, float* right, unsigned maxFrames) const;

	private:
		void* mapping = nullptr;
		const Region* region = nullptr;
		uint32_t lastHeartbeat[kSlotCount] = {};
		uint64_t lastBeatTick[kSlotCount] = {};
	};
}
