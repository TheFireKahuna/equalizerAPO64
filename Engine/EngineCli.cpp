// Smoke test for the virtual device engine (no driver needed for a first test: any render endpoint can be the "virtual" one,
// e.g. a VB-Cable input, or a second physical device).
//
//   EngineCli.exe --list
//   EngineCli.exe <virtual endpoint id> <physical endpoint id> <config.txt>
#include <cstdio>
#include <iostream>
#include "VirtualDeviceStream.h"

int wmain(int argc, wchar_t** argv)
{
	CoInitializeEx(NULL, COINIT_MULTITHREADED);

	if (argc == 2 && std::wstring(argv[1]) == L"--list")
	{
		for (const eapo::EndpointInfo& e : eapo::listRenderEndpoints())
			wprintf(L"%s\n    %s\n", e.name.c_str(), e.id.c_str());
		return 0;
	}

	if (argc < 4)
	{
		wprintf(L"usage: EngineCli --list | EngineCli <virtual id> <physical id> <config.txt>\n");
		return 1;
	}

	eapo::StreamOptions options;
	options.virtualDeviceId = argv[1];
	options.physicalDeviceId = argv[2];
	options.configPath = argv[3];
	for (const eapo::EndpointInfo& e : eapo::listRenderEndpoints())
		if (e.id == options.physicalDeviceId)
			options.deviceName = e.name;

	eapo::VirtualDeviceStream stream;
	std::wstring error;
	if (!stream.start(options, error))
	{
		wprintf(L"start failed: %s\n", error.c_str());
		return 2;
	}

	wprintf(L"running, press Enter to stop\n");
	std::wstring line;
	std::getline(std::wcin, line);
	wprintf(L"underruns: %llu overruns: %llu\n", stream.underruns(), stream.overruns());
	stream.stop();
	return 0;
}
