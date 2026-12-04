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
#include "RegistryHelper.h"
#include "LogHelper.h"
#include "VSTPluginLibrary.h"

using namespace std;

std::unordered_map<std::wstring, std::weak_ptr<VSTPluginLibrary>> VSTPluginLibrary::instanceMap;
std::wstring VSTPluginLibrary::defaultPluginPath;

std::shared_ptr<VSTPluginLibrary> VSTPluginLibrary::getInstance(const wstring& libPath)
{
	shared_ptr<VSTPluginLibrary> ptr;

	auto it = instanceMap.find(libPath);
	if (it != instanceMap.end())
	{
		weak_ptr<VSTPluginLibrary> instance = it->second;
		ptr = instance.lock();
	}

	if (ptr == NULL)
	{
		ptr = shared_ptr<VSTPluginLibrary>(new VSTPluginLibrary(libPath));
		instanceMap[libPath] = ptr;
	}

	return ptr;
}

wstring VSTPluginLibrary::getDefaultPluginPath()
{
	if (defaultPluginPath == L"")
	{
		wstring installPath = RegistryHelper::readValue(APP_REGPATH, L"InstallPath");
		defaultPluginPath = installPath + L"\\VSTPlugins";
	}

	return defaultPluginPath;
}

std::wstring VSTPluginLibrary::getLibPath()
{
	return libPath;
}

bool VSTPluginLibrary::isVST3Path(const std::wstring& path)
{
	size_t dot = path.find_last_of(L'.');
	if (dot == wstring::npos)
		return false;

	wstring ext = path.substr(dot);
	for (wchar_t& c : ext)
		c = (wchar_t)towlower(c);
	return ext == L".vst3";
}

bool VSTPluginLibrary::isVST3() const
{
	return isVST3Path(libPath);
}

std::wstring VSTPluginLibrary::getLoadPath()
{
	if (!isVST3())
		return libPath;

	// A VST3 module is either a plain DLL renamed to .vst3 or a bundle folder
	// <name>.vst3\Contents\<arch>-win\<name>.vst3
	DWORD attributes = GetFileAttributesW(libPath.c_str());
	if (attributes == INVALID_FILE_ATTRIBUTES || (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0)
		return libPath;

#if defined(_M_ARM64)
	const wchar_t* arch = L"arm64-win";
#elif defined(_WIN64)
	const wchar_t* arch = L"x86_64-win";
#else
	const wchar_t* arch = L"x86-win";
#endif

	wstring folder = libPath;
	while (!folder.empty() && (folder.back() == L'\\' || folder.back() == L'/'))
		folder.pop_back();
	size_t slash = folder.find_last_of(L"\\/");
	wstring name = slash == wstring::npos ? folder : folder.substr(slash + 1);

	return folder + L"\\Contents\\" + arch + L"\\" + name;
}

bool VSTPluginLibrary::loadFunctions()
{
	if (isVST3())
	{
		GetPluginFactory = (getPluginFactoryFunc)GetProcAddress(module, "GetPluginFactory");
		initDll = (initDllFunc)GetProcAddress(module, "InitDll"); // optional
		exitDll = (exitDllFunc)GetProcAddress(module, "ExitDll"); // optional
		return GetPluginFactory != NULL;
	}

	VSTPluginMain = (vstPluginMain)GetProcAddress(module, "VSTPluginMain");
	if (VSTPluginMain == NULL)
		VSTPluginMain = (vstPluginMain)GetProcAddress(module, "main"); // legacy VST 2.x entry point

	return VSTPluginMain != NULL;
}

// SEH needs functions without objects that require unwinding
static bool callInitDll(VSTPluginLibrary::initDllFunc func)
{
	__try
	{
		return func();
	}
	__except (EXCEPTION_EXECUTE_HANDLER)
	{
		return false;
	}
}

static void callExitDll(VSTPluginLibrary::exitDllFunc func)
{
	__try
	{
		func();
	}
	__except (EXCEPTION_EXECUTE_HANDLER)
	{
	}
}

int VSTPluginLibrary::customInitialize()
{
	if (isVST3() && initDll != NULL && !dllInitialized)
	{
		if (!callInitDll(initDll))
			return LOADING_FAILED;
		dllInitialized = true;
	}

	return 0;
}

VSTPluginLibrary::~VSTPluginLibrary()
{
	if (dllInitialized && exitDll != NULL)
	{
		callExitDll(exitDll);
		dllInitialized = false;
	}
}

VSTPluginLibrary::VSTPluginLibrary(const wstring& libPath)
	: libPath(libPath)
{
}
