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

#include "stdafx.h"
#include <sddl.h>
#include <cmath>
#include "LevelTap.h"

using namespace std;

namespace LevelTap
{
	static const wchar_t* kMappingName = L"Global\\EqualizerAPO.LevelTap.v1";

	uint64_t keyForPath(const wstring& libPath)
	{
		if (libPath.empty())
			return 0;

		wchar_t full[MAX_PATH * 2];
		DWORD len = GetFullPathNameW(libPath.c_str(), (DWORD)(sizeof(full) / sizeof(wchar_t)), full, NULL);
		wstring normalized = (len > 0 && len < sizeof(full) / sizeof(wchar_t)) ? wstring(full, len) : libPath;

		// FNV-1a over the lower-cased path
		uint64_t h = 1469598103934665603ULL;
		for (wchar_t c : normalized)
		{
			if (c == L'/')
				c = L'\\';
			c = (wchar_t)towlower(c);
			h ^= (uint64_t)(c & 0xFF);
			h *= 1099511628211ULL;
			h ^= (uint64_t)((c >> 8) & 0xFF);
			h *= 1099511628211ULL;
		}
		return h == 0 ? 1 : h;
	}

	// ------------------------------------------------------------------ writer
	static Region* getWriterRegion()
	{
		static Region* region = nullptr;
		static LONG state = 0; // 0 = not tried, 1 = in progress, 2 = done

		if (InterlockedCompareExchange(&state, 1, 0) == 0)
		{
			// readable for all interactive users, writable only for the audio service / system
			SECURITY_ATTRIBUTES sa = {sizeof(sa), NULL, FALSE};
			PSECURITY_DESCRIPTOR sd = NULL;
			if (ConvertStringSecurityDescriptorToSecurityDescriptorW(
				L"D:(A;;GA;;;SY)(A;;GA;;;LS)(A;;GA;;;BA)(A;;GR;;;AU)", SDDL_REVISION_1, &sd, NULL))
				sa.lpSecurityDescriptor = sd;

			HANDLE mapping = CreateFileMappingW(INVALID_HANDLE_VALUE, sa.lpSecurityDescriptor != NULL ? &sa : NULL,
				PAGE_READWRITE, 0, (DWORD)sizeof(Region), kMappingName);
			bool created = mapping != NULL && GetLastError() != ERROR_ALREADY_EXISTS;
			if (sd != NULL)
				LocalFree(sd);

			if (mapping != NULL)
			{
				void* view = MapViewOfFile(mapping, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(Region));
				if (view != NULL)
				{
					Region* r = (Region*)view;
					if (created)
					{
						// pages are zero initialised by the system
						r->slotCount = kSlotCount;
						r->slotSize = (uint32_t)sizeof(Slot);
						r->version = kVersion;
						MemoryBarrier();
						r->magic = kMagic;
					}
					if (r->magic == kMagic && r->version == kVersion)
						region = r;
				}
				// the mapping handle is intentionally kept open for the lifetime of the process
			}
			InterlockedExchange(&state, 2);
		}
		else
		{
			while (InterlockedCompareExchange(&state, 2, 2) != 2)
				Sleep(1);
		}
		return region;
	}

	LevelTapWriter::~LevelTapWriter()
	{
		detach();
	}

	bool LevelTapWriter::attach(const wstring& libPath, unsigned channelCount, float sampleRate)
	{
		detach();

		uint64_t key = keyForPath(libPath);
		if (key == 0)
			return false;

		region = getWriterRegion();
		if (region == nullptr)
			return false;

		token = (uint64_t)(uintptr_t)this ^ ((uint64_t)GetCurrentProcessId() << 48) ^ GetTickCount64();
		if (token == 0)
			token = 1;

		// reuse the slot of this plugin, else a free one, else the slot with the oldest key (round-robin by heartbeat)
		Slot* chosen = nullptr;
		for (int i = 0; i < kSlotCount && chosen == nullptr; i++)
			if (region->slotArray[i].keyHash.load() == key)
				chosen = &region->slotArray[i];
		for (int i = 0; i < kSlotCount && chosen == nullptr; i++)
		{
			uint64_t expected = 0;
			if (region->slotArray[i].keyHash.compare_exchange_strong(expected, key))
				chosen = &region->slotArray[i];
		}
		if (chosen == nullptr)
		{
			int best = 0;
			for (int i = 1; i < kSlotCount; i++)
				if (region->slotArray[i].heartbeat.load() < region->slotArray[best].heartbeat.load())
					best = i;
			chosen = &region->slotArray[best];
			chosen->keyHash.store(key);
		}

		meterChannels = channelCount < (unsigned)kMaxMeterChannels ? channelCount : (unsigned)kMaxMeterChannels;
		sampleRateInt = (unsigned)(sampleRate > 0 ? sampleRate : 48000);
		for (int c = 0; c < kMaxMeterChannels; c++)
		{
			peakInState[c] = peakOutState[c] = rmsInState[c] = rmsOutState[c] = 0.0f;
			chosen->peakIn[c].store(0.0f);
			chosen->peakOut[c].store(0.0f);
			chosen->rmsIn[c].store(0.0f);
			chosen->rmsOut[c].store(0.0f);
		}
		memset(chosen->scope, 0, sizeof(chosen->scope));
		scopeFrames = 0;
		accMinIn = accMaxIn = accMinOut = accMaxOut = 0.0f;

		chosen->sampleRate.store(sampleRateInt);
		chosen->channelCount.store(channelCount);
		chosen->tapChannelCount.store(channelCount < (unsigned)kTapChannels ? channelCount : (unsigned)kTapChannels);
		chosen->scopeWrite.store(0);
		chosen->tapWritePos.store(0);
		chosen->owner.store(token);
		slot = chosen;
		return true;
	}

	void LevelTapWriter::detach()
	{
		if (slot != nullptr)
		{
			uint64_t expected = token;
			// keep the key so that the Editor can still find the slot, but mark it as not owned
			slot->owner.compare_exchange_strong(expected, 0);
			slot = nullptr;
		}
		region = nullptr;
	}

	#pragma AVRT_CODE_BEGIN
	void LevelTapWriter::process(double* const* input, double* const* output, unsigned channelCount, unsigned frameCount)
	{
		Slot* s = slot;
		if (s == nullptr || frameCount == 0 || s->owner.load(memory_order_relaxed) != token)
			return;

		const float blockSeconds = (float)frameCount / (float)sampleRateInt;
		// peak release of roughly 20 dB per 0.3 s
		const float release = powf(0.1f, blockSeconds / 0.3f);
		const float rmsSmooth = powf(0.1f, blockSeconds / 0.15f);

		for (unsigned c = 0; c < meterChannels && c < channelCount; c++)
		{
			const double* in = input[c];
			const double* out = output[c];
			double pIn = 0.0, pOut = 0.0, sIn = 0.0, sOut = 0.0;
			for (unsigned i = 0; i < frameCount; i++)
			{
				double a = in[i];
				double b = out[i];
				double aa = a < 0 ? -a : a;
				double bb = b < 0 ? -b : b;
				if (aa > pIn) pIn = aa;
				if (bb > pOut) pOut = bb;
				sIn += a * a;
				sOut += b * b;
			}

			float decayedIn = peakInState[c] * release;
			float decayedOut = peakOutState[c] * release;
			peakInState[c] = (float)pIn > decayedIn ? (float)pIn : decayedIn;
			peakOutState[c] = (float)pOut > decayedOut ? (float)pOut : decayedOut;

			float rIn = sqrtf((float)(sIn / frameCount));
			float rOut = sqrtf((float)(sOut / frameCount));
			rmsInState[c] = rIn > rmsInState[c] ? rIn : rmsInState[c] * rmsSmooth + rIn * (1.0f - rmsSmooth);
			rmsOutState[c] = rOut > rmsOutState[c] ? rOut : rmsOutState[c] * rmsSmooth + rOut * (1.0f - rmsSmooth);

			s->peakIn[c].store(peakInState[c], memory_order_relaxed);
			s->peakOut[c].store(peakOutState[c], memory_order_relaxed);
			s->rmsIn[c].store(rmsInState[c], memory_order_relaxed);
			s->rmsOut[c].store(rmsOutState[c], memory_order_relaxed);
		}

		// waveform history: one column per ~10 ms, mono mix of the first two channels
		const unsigned scopeBlock = sampleRateInt / 100;
		const bool two = channelCount > 1;
		for (unsigned i = 0; i < frameCount; i++)
		{
			float mi = (float)(two ? 0.5 * (input[0][i] + input[1][i]) : input[0][i]);
			float mo = (float)(two ? 0.5 * (output[0][i] + output[1][i]) : output[0][i]);
			if (scopeFrames == 0)
			{
				accMinIn = accMaxIn = mi;
				accMinOut = accMaxOut = mo;
			}
			else
			{
				if (mi < accMinIn) accMinIn = mi;
				if (mi > accMaxIn) accMaxIn = mi;
				if (mo < accMinOut) accMinOut = mo;
				if (mo > accMaxOut) accMaxOut = mo;
			}
			if (++scopeFrames >= scopeBlock)
			{
				uint32_t w = s->scopeWrite.load(memory_order_relaxed);
				float* col = s->scope[w % kScopeColumns];
				col[0] = accMinIn;
				col[1] = accMaxIn;
				col[2] = accMinOut;
				col[3] = accMaxOut;
				s->scopeWrite.store(w + 1, memory_order_release);
				scopeFrames = 0;
			}
		}

		// raw input tap for the Editor's plugin instance
		unsigned tapCh = channelCount < (unsigned)kTapChannels ? channelCount : (unsigned)kTapChannels;
		uint64_t pos = s->tapWritePos.load(memory_order_relaxed);
		for (unsigned c = 0; c < tapCh; c++)
		{
			const double* in = input[c];
			float* ring = s->tap[c];
			for (unsigned i = 0; i < frameCount; i++)
				ring[(pos + i) & (kTapFrames - 1)] = (float)in[i];
		}
		s->tapWritePos.store(pos + frameCount, memory_order_release);

		s->heartbeat.fetch_add(1, memory_order_relaxed);
	}
	#pragma AVRT_CODE_END

	// ------------------------------------------------------------------ reader
	LevelTapReader::LevelTapReader()
	{
	}

	LevelTapReader::~LevelTapReader()
	{
		if (region != nullptr)
			UnmapViewOfFile(region);
		if (mapping != nullptr)
			CloseHandle((HANDLE)mapping);
	}

	bool LevelTapReader::open()
	{
		if (region != nullptr)
			return true;

		HANDLE h = OpenFileMappingW(FILE_MAP_READ, FALSE, kMappingName);
		if (h == NULL)
			return false;

		void* view = MapViewOfFile(h, FILE_MAP_READ, 0, 0, sizeof(Region));
		if (view == NULL)
		{
			CloseHandle(h);
			return false;
		}

		const Region* r = (const Region*)view;
		if (r->magic != kMagic || r->version != kVersion || r->slotSize != sizeof(Slot))
		{
			UnmapViewOfFile(view);
			CloseHandle(h);
			return false;
		}

		mapping = h;
		region = r;
		return true;
	}

	bool LevelTapReader::isOpen() const
	{
		return region != nullptr;
	}

	int LevelTapReader::findSlot(const wstring& libPath) const
	{
		if (region == nullptr)
			return -1;

		uint64_t key = keyForPath(libPath);
		if (key == 0)
			return -1;

		for (int i = 0; i < kSlotCount; i++)
			if (region->slotArray[i].keyHash.load() == key)
				return i;
		return -1;
	}

	bool LevelTapReader::read(int slotIndex, Snapshot& snap)
	{
		snap = Snapshot();
		if (region == nullptr || slotIndex < 0 || slotIndex >= kSlotCount)
			return false;

		const Slot& s = region->slotArray[slotIndex];
		snap.valid = true;
		snap.sampleRate = s.sampleRate.load();
		snap.channelCount = s.channelCount.load();
		snap.tapChannelCount = s.tapChannelCount.load();
		snap.scopeWrite = s.scopeWrite.load(memory_order_acquire);
		for (int c = 0; c < kMaxMeterChannels; c++)
		{
			snap.peakIn[c] = s.peakIn[c].load(memory_order_relaxed);
			snap.peakOut[c] = s.peakOut[c].load(memory_order_relaxed);
			snap.rmsIn[c] = s.rmsIn[c].load(memory_order_relaxed);
			snap.rmsOut[c] = s.rmsOut[c].load(memory_order_relaxed);
		}

		uint32_t beat = s.heartbeat.load(memory_order_relaxed);
		uint64_t now = GetTickCount64();
		if (beat != lastHeartbeat[slotIndex])
		{
			lastHeartbeat[slotIndex] = beat;
			lastBeatTick[slotIndex] = now;
		}
		snap.live = s.owner.load() != 0 && lastBeatTick[slotIndex] != 0 && now - lastBeatTick[slotIndex] < 500;
		return true;
	}

	void LevelTapReader::readScope(int slotIndex, float* dest, unsigned count) const
	{
		if (region == nullptr || slotIndex < 0 || slotIndex >= kSlotCount || count > (unsigned)kScopeColumns)
			return;

		const Slot& s = region->slotArray[slotIndex];
		uint32_t w = s.scopeWrite.load(memory_order_acquire);
		for (unsigned i = 0; i < count; i++)
		{
			// column index counted from the oldest of the requested range
			int64_t idx = (int64_t)w - (int64_t)count + i;
			if (idx < 0)
			{
				dest[i * 4 + 0] = dest[i * 4 + 1] = dest[i * 4 + 2] = dest[i * 4 + 3] = 0.0f;
				continue;
			}
			const float* col = s.scope[idx % kScopeColumns];
			memcpy(dest + i * 4, col, 4 * sizeof(float));
		}
	}

	unsigned LevelTapReader::readTap(int slotIndex, uint64_t& position, float* left, float* right, unsigned maxFrames) const
	{
		if (region == nullptr || slotIndex < 0 || slotIndex >= kSlotCount)
			return 0;

		const Slot& s = region->slotArray[slotIndex];
		uint64_t write = s.tapWritePos.load(memory_order_acquire);

		// first call, writer restarted or we are about to be overrun: jump to the present
		if (position == 0 || position > write || write - position > (uint64_t)(kTapFrames - 4096))
		{
			position = write;
			return 0;
		}

		uint64_t avail = write - position;
		unsigned n = (unsigned)(avail < maxFrames ? avail : maxFrames);
		unsigned ch = s.tapChannelCount.load();
		for (unsigned i = 0; i < n; i++)
		{
			size_t idx = (size_t)((position + i) & (kTapFrames - 1));
			float l = s.tap[0][idx];
			left[i] = l;
			right[i] = ch > 1 ? s.tap[1][idx] : l;
		}
		position += n;
		return n;
	}
}
