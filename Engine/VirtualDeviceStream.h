/*
    Equalizer APO (modern fork) - user-mode virtual device engine

    One VirtualDeviceStream = one "<Device> (Changed)" virtual endpoint:

        apps -> virtual endpoint (driver sink)
             -> WASAPI loopback capture (this class)
             -> FilterEngine with the config of THIS virtual device
             -> WASAPI render on the ORIGINAL physical endpoint

    The physical device is only used as an output; nothing is installed to it.
*/

#pragma once

#include <atomic>
#include <memory>
#include <string>
#include <thread>
#include <vector>
#include <future>
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

class FilterEngine;

namespace eapo
{
struct EndpointInfo
{
	std::wstring id;
	std::wstring name;
};

// All active render (capture == false) or capture (capture == true) endpoints. Call from a COM-initialized thread.
std::vector<EndpointInfo> listEndpoints(bool capture);
inline std::vector<EndpointInfo> listRenderEndpoints() { return listEndpoints(false); }

// Name convention of the virtual devices
std::wstring changedName(const std::wstring& originalName);

struct StreamOptions
{
	std::wstring virtualDeviceId; // endpoint id of "<name> (Changed)" (loopback source)
	std::wstring physicalDeviceId; // endpoint id of the original device (render target)
	std::wstring configPath; // config.txt of this virtual device
	std::wstring deviceName; // name of the original device (for "Device:" conditions in the config)
	unsigned targetLatencyMs = 40;
};

// Every thread creates its own COM objects (MTA), so start()/stop() may be called from any thread,
// including a Qt GUI thread (STA).
class VirtualDeviceStream
{
public:
	VirtualDeviceStream();
	~VirtualDeviceStream();

	bool start(const StreamOptions& options, std::wstring& error);
	void stop();
	bool isRunning() const { return running.load() && !lost.load(); }
	bool deviceLost() const { return lost.load(); } // one of the two devices was removed/changed

	// Peak (0..1) of the processed signal since the last call, for the level meter
	float takePeak() { return peak.exchange(0.0f); }

	unsigned long long underruns() const { return underrunCount.load(); }
	unsigned long long overruns() const { return overrunCount.load(); }

private:
	void captureLoop(std::promise<std::wstring>* ready);
	void renderLoop(std::promise<std::wstring>* ready);
	void fillRender(float* dst, unsigned frames);

	static constexpr unsigned kMaxBlock = 4096;
	static constexpr unsigned kRingFrames = 1u << 15; // power of two

	StreamOptions options;
	std::unique_ptr<FilterEngine> engine;

	std::thread captureThread;
	std::thread renderThread;
	std::atomic<bool> running{false};
	std::atomic<bool> lost{false};

	// format of the virtual device (set by the capture thread before it reports ready)
	std::vector<unsigned char> formatBytes; // a copy of the WAVEFORMATEX(TENSIBLE)
	unsigned channels = 0;
	unsigned sampleRate = 0;
	unsigned renderBufferFrames = 0;
	double targetFrames = 0.0;

	// single producer (capture thread) / single consumer (render thread) ring of interleaved float frames
	std::vector<float> ring;
	std::atomic<unsigned long long> writePos{0};
	std::atomic<unsigned long long> readPos{0};

	// render side state (only touched by the render thread)
	unsigned long long readFrame = 0;
	double frac = 0.0;
	bool primed = false;

	std::atomic<float> peak{0.0f};
	std::atomic<unsigned long long> underrunCount{0};
	std::atomic<unsigned long long> overrunCount{0};
};
}
