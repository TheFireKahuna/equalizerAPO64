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
 * Minimal VST3 host used by VSTPluginInstance for *.vst3 modules.
 *
 * The header deliberately does not include any Steinberg header so that it can
 * be included from the audio engine and the editor without leaking the SDK.
 * The implementation (VST3Host.cpp) needs the VST3 SDK (see Wiki/VST3.txt).
 */

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

class VST3Host
{
public:
	// factoryProc is the module's GetPluginFactory export.
	// With createController the edit controller (and thus the GUI) is created;
	// the audio engine does not need it.
	VST3Host(void* (* factoryProc)(), bool createController);
	~VST3Host();

	bool initialize();

	int numInputs() const;
	int numOutputs() const;
	bool canProcessDouble() const;
	int latencySamples() const;
	int uniqueId() const;
	std::wstring name() const;

	void prepare(float sampleRate, int maxBlockSize);
	void start();
	void stop();

	void processFloat(float** inputs, float** outputs, int frameCount);
	void processDouble(double** inputs, double** outputs, int frameCount);

	// Opaque state blob (component + controller state)
	void getState(std::vector<uint8_t>& data);
	void setState(const uint8_t* data, size_t size);

	bool openEditor(void* hwnd, int* width, int* height);
	void closeEditor();

	void setAutomateFunc(std::function<void()> func);
	void setResizeFunc(std::function<void(int, int)> func);

private:
	struct Impl;
	Impl* impl;
};
