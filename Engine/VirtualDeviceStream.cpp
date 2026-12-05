#include "stdafx.h"
#include <initguid.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <functiondiscoverykeys_devpkey.h>
#include <ksmedia.h>
#include <avrt.h>
#include <wrl/client.h>
#include <cmath>
#include <cstring>
#include "FilterEngine.h"
#include "VirtualDeviceStream.h"

using Microsoft::WRL::ComPtr;

namespace eapo
{
namespace
{
	std::wstring deviceFriendlyName(IMMDevice* device)
	{
		ComPtr<IPropertyStore> store;
		if (FAILED(device->OpenPropertyStore(STGM_READ, &store)))
			return L"";
		PROPVARIANT v;
		PropVariantInit(&v);
		std::wstring name;
		if (SUCCEEDED(store->GetValue(PKEY_Device_FriendlyName, &v)) && v.vt == VT_LPWSTR && v.pwszVal != NULL)
			name = v.pwszVal;
		PropVariantClear(&v);
		return name;
	}

	bool isFloatFormat(const WAVEFORMATEX* f)
	{
		if (f->wFormatTag == WAVE_FORMAT_IEEE_FLOAT)
			return true;
		if (f->wFormatTag == WAVE_FORMAT_EXTENSIBLE)
			return reinterpret_cast<const WAVEFORMATEXTENSIBLE*>(f)->SubFormat == KSDATAFORMAT_SUBTYPE_IEEE_FLOAT;
		return false;
	}

	struct CoMem
	{
		WAVEFORMATEX* p = nullptr;
		~CoMem() { if (p) CoTaskMemFree(p); }
	};

	struct ComScope
	{
		ComScope() { hr = CoInitializeEx(NULL, COINIT_MULTITHREADED); }
		~ComScope() { if (SUCCEEDED(hr)) CoUninitialize(); }
		HRESULT hr;
	};

	struct MmThread
	{
		MmThread() { task = AvSetMmThreadCharacteristicsW(L"Pro Audio", &index); }
		~MmThread() { if (task) AvRevertMmThreadCharacteristics(task); }
		DWORD index = 0;
		HANDLE task = NULL;
	};

	bool isLostError(HRESULT hr)
	{
		return hr == AUDCLNT_E_DEVICE_INVALIDATED || hr == AUDCLNT_E_RESOURCES_INVALIDATED || hr == AUDCLNT_E_SERVICE_NOT_RUNNING;
	}
}

std::wstring changedName(const std::wstring& originalName)
{
	return originalName + L" (Changed)";
}

std::vector<EndpointInfo> listEndpoints(bool capture)
{
	std::vector<EndpointInfo> result;
	ComPtr<IMMDeviceEnumerator> enumerator;
	if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), NULL, CLSCTX_ALL, IID_PPV_ARGS(&enumerator))))
		return result;

	ComPtr<IMMDeviceCollection> collection;
	if (FAILED(enumerator->EnumAudioEndpoints(capture ? eCapture : eRender, DEVICE_STATE_ACTIVE, &collection)))
		return result;

	UINT count = 0;
	collection->GetCount(&count);
	for (UINT i = 0; i < count; i++)
	{
		ComPtr<IMMDevice> device;
		if (FAILED(collection->Item(i, &device)))
			continue;
		LPWSTR id = NULL;
		if (FAILED(device->GetId(&id)))
			continue;
		EndpointInfo info;
		info.id = id;
		info.name = deviceFriendlyName(device.Get());
		CoTaskMemFree(id);
		result.push_back(info);
	}
	return result;
}

VirtualDeviceStream::VirtualDeviceStream()
{
}

VirtualDeviceStream::~VirtualDeviceStream()
{
	stop();
}

bool VirtualDeviceStream::start(const StreamOptions& opts, std::wstring& error)
{
	stop();
	options = opts;
	lost = false;
	running = true;

	// 1) capture side: opens the virtual device (loopback), reads its format, creates the filter engine
	std::promise<std::wstring> captureReady;
	std::future<std::wstring> captureResult = captureReady.get_future();
	captureThread = std::thread(&VirtualDeviceStream::captureLoop, this, &captureReady);
	error = captureResult.get();
	if (!error.empty())
	{
		stop();
		return false;
	}

	// 2) render side: opens the physical device with the same format
	std::promise<std::wstring> renderReady;
	std::future<std::wstring> renderResult = renderReady.get_future();
	renderThread = std::thread(&VirtualDeviceStream::renderLoop, this, &renderReady);
	error = renderResult.get();
	if (!error.empty())
	{
		stop();
		return false;
	}
	return true;
}

void VirtualDeviceStream::stop()
{
	running = false;
	if (captureThread.joinable())
		captureThread.join();
	if (renderThread.joinable())
		renderThread.join();
	engine.reset();
}

void VirtualDeviceStream::captureLoop(std::promise<std::wstring>* ready)
{
	ComScope com;
	MmThread mm;

	ComPtr<IAudioClient> client;
	ComPtr<IAudioCaptureClient> capture;
	HANDLE captureEvent = CreateEventW(NULL, FALSE, FALSE, NULL);
	auto fail = [&](const wchar_t* text) {
		if (captureEvent) { CloseHandle(captureEvent); captureEvent = NULL; }
		ready->set_value(text);
	};

	ComPtr<IMMDeviceEnumerator> enumerator;
	ComPtr<IMMDevice> device;
	if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), NULL, CLSCTX_ALL, IID_PPV_ARGS(&enumerator))))
		return fail(L"Can't create the device enumerator");
	if (FAILED(enumerator->GetDevice(options.virtualDeviceId.c_str(), &device)))
		return fail(L"Virtual device not found");
	if (FAILED(device->Activate(__uuidof(IAudioClient), CLSCTX_ALL, NULL, (void**)client.GetAddressOf())))
		return fail(L"Can't activate the virtual device");

	CoMem format;
	if (FAILED(client->GetMixFormat(&format.p)) || format.p == nullptr)
		return fail(L"Can't read the format of the virtual device");
	if (!isFloatFormat(format.p))
		return fail(L"The virtual device does not use 32 bit float");

	channels = format.p->nChannels;
	sampleRate = format.p->nSamplesPerSec;
	unsigned channelMask = 0;
	if (format.p->wFormatTag == WAVE_FORMAT_EXTENSIBLE)
		channelMask = reinterpret_cast<const WAVEFORMATEXTENSIBLE*>(format.p)->dwChannelMask;
	formatBytes.assign((unsigned char*)format.p, (unsigned char*)format.p + sizeof(WAVEFORMATEX) + format.p->cbSize);

	if (FAILED(client->Initialize(AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_LOOPBACK | AUDCLNT_STREAMFLAGS_EVENTCALLBACK, 0, 0, format.p, NULL))
		|| FAILED(client->SetEventHandle(captureEvent))
		|| FAILED(client->GetService(IID_PPV_ARGS(&capture))))
		return fail(L"Can't start loopback capture on the virtual device");

	// filter engine with the config of this virtual device
	try
	{
		engine.reset(new FilterEngine());
		engine->setPreMix(false);
		engine->setDeviceInfo(false, true, options.deviceName, L"", options.physicalDeviceId, options.deviceName);
		engine->setStandalone(true);
		engine->initialize((float)sampleRate, channels, channels, channels, channelMask, kMaxBlock, options.configPath);
	}
	catch (...)
	{
		engine.reset();
		return fail(L"The filter engine could not be started");
	}

	ring.assign((size_t)kRingFrames * channels, 0.0f);
	writePos = 0;
	readPos = 0;
	readFrame = 0;
	frac = 0.0;
	primed = false;
	underrunCount = 0;
	overrunCount = 0;
	peak = 0.0f;
	targetFrames = (double)sampleRate * options.targetLatencyMs / 1000.0;

	std::vector<float> in((size_t)kMaxBlock * channels), out((size_t)kMaxBlock * channels);
	client->Start();
	ready->set_value(L"");

	while (running)
	{
		// no events while nothing is played to the virtual device
		if (WaitForSingleObject(captureEvent, 100) != WAIT_OBJECT_0)
			continue;

		UINT32 packet = 0;
		HRESULT hr = S_OK;
		while (running && SUCCEEDED(hr = capture->GetNextPacketSize(&packet)) && packet > 0)
		{
			BYTE* data = nullptr;
			UINT32 frames = 0;
			DWORD flags = 0;
			if (FAILED(hr = capture->GetBuffer(&data, &frames, &flags, NULL, NULL)))
				break;

			UINT32 done = 0;
			while (done < frames)
			{
				unsigned n = (std::min<UINT32>)(frames - done, kMaxBlock);
				if (flags & AUDCLNT_BUFFERFLAGS_SILENT)
					std::fill(in.begin(), in.begin() + (size_t)n * channels, 0.0f);
				else
					std::memcpy(in.data(), (const float*)data + (size_t)done * channels, (size_t)n * channels * sizeof(float));

				engine->process(out.data(), in.data(), n);

				float m = 0.0f;
				for (size_t k = 0, e = (size_t)n * channels; k < e; k++)
					m = (std::max)(m, std::fabs(out[k]));
				if (m > peak.load(std::memory_order_relaxed))
					peak.store(m, std::memory_order_relaxed);

				unsigned long long w = writePos.load(std::memory_order_relaxed);
				unsigned long long r = readPos.load(std::memory_order_acquire);
				if (kRingFrames - (w - r) >= n)
				{
					for (unsigned i = 0; i < n; i++)
						std::memcpy(&ring[(size_t)((w + i) & (kRingFrames - 1)) * channels], &out[(size_t)i * channels], channels * sizeof(float));
					writePos.store(w + n, std::memory_order_release);
				}
				else
					overrunCount++;

				done += n;
			}
			capture->ReleaseBuffer(frames);
		}
		if (FAILED(hr) && isLostError(hr))
		{
			lost = true;
			break;
		}
	}

	client->Stop();
	CloseHandle(captureEvent);
}

void VirtualDeviceStream::renderLoop(std::promise<std::wstring>* ready)
{
	ComScope com;
	MmThread mm;

	ComPtr<IAudioClient> client;
	ComPtr<IAudioRenderClient> render;
	HANDLE renderEvent = CreateEventW(NULL, FALSE, FALSE, NULL);
	auto fail = [&](const wchar_t* text) {
		if (renderEvent) { CloseHandle(renderEvent); renderEvent = NULL; }
		ready->set_value(text);
	};

	ComPtr<IMMDeviceEnumerator> enumerator;
	ComPtr<IMMDevice> device;
	if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), NULL, CLSCTX_ALL, IID_PPV_ARGS(&enumerator))))
		return fail(L"Can't create the device enumerator");
	if (FAILED(enumerator->GetDevice(options.physicalDeviceId.c_str(), &device)))
		return fail(L"Physical device not found");
	if (FAILED(device->Activate(__uuidof(IAudioClient), CLSCTX_ALL, NULL, (void**)client.GetAddressOf())))
		return fail(L"Can't activate the physical device");

	// Windows converts rate/format of our stream if the physical device uses a different one
	REFERENCE_TIME bufferDuration = (REFERENCE_TIME)options.targetLatencyMs * 10000 / 2;
	if (FAILED(client->Initialize(AUDCLNT_SHAREMODE_SHARED,
			AUDCLNT_STREAMFLAGS_EVENTCALLBACK | AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM | AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY,
			bufferDuration, 0, reinterpret_cast<WAVEFORMATEX*>(formatBytes.data()), NULL))
		|| FAILED(client->SetEventHandle(renderEvent))
		|| FAILED(client->GetBufferSize(&renderBufferFrames))
		|| FAILED(client->GetService(IID_PPV_ARGS(&render))))
		return fail(L"Can't start rendering on the physical device");

	client->Start();
	ready->set_value(L"");

	while (running)
	{
		if (WaitForSingleObject(renderEvent, 200) != WAIT_OBJECT_0)
			continue;

		UINT32 padding = 0;
		HRESULT hr = client->GetCurrentPadding(&padding);
		if (FAILED(hr))
		{
			if (isLostError(hr))
			{
				lost = true;
				break;
			}
			continue;
		}
		if (padding >= renderBufferFrames)
			continue;

		UINT32 frames = renderBufferFrames - padding;
		BYTE* dst = nullptr;
		hr = render->GetBuffer(frames, &dst);
		if (FAILED(hr))
		{
			if (isLostError(hr))
			{
				lost = true;
				break;
			}
			continue;
		}
		fillRender((float*)dst, frames);
		render->ReleaseBuffer(frames, 0);
	}

	client->Stop();
	CloseHandle(renderEvent);
}

// Pulls processed frames from the ring. The two endpoints run on different clocks, so the read speed is
// nudged by up to +-0.4 % depending on the ring fill level (linear interpolation) to keep the latency constant.
void VirtualDeviceStream::fillRender(float* dst, unsigned frames)
{
	const unsigned long long w = writePos.load(std::memory_order_acquire);

	double fill = (double)(w - readFrame) - frac;
	if (!primed)
	{
		if (fill >= targetFrames)
			primed = true;
		else
		{
			std::memset(dst, 0, (size_t)frames * channels * sizeof(float));
			return;
		}
	}

	if (fill > kRingFrames * 0.75) // we fell far behind: jump to the present
	{
		readFrame = w - (unsigned long long)targetFrames;
		frac = 0.0;
		fill = targetFrames;
	}

	double err = (fill - targetFrames) / targetFrames;
	err = (std::max)(-1.0, (std::min)(1.0, err));
	const double ratio = 1.0 + err * 0.004;

	unsigned i = 0;
	for (; i < frames; i++)
	{
		if (w - readFrame < 2)
		{
			// ring ran dry (nothing playing, or a glitch): output silence until it has refilled
			if (primed)
				underrunCount++;
			primed = false;
			break;
		}

		const float* a = &ring[(size_t)(readFrame & (kRingFrames - 1)) * channels];
		const float* b = &ring[(size_t)((readFrame + 1) & (kRingFrames - 1)) * channels];
		for (unsigned c = 0; c < channels; c++)
			dst[(size_t)i * channels + c] = a[c] + (b[c] - a[c]) * (float)frac;

		frac += ratio;
		while (frac >= 1.0)
		{
			frac -= 1.0;
			readFrame++;
		}
	}
	if (i < frames)
		std::memset(dst + (size_t)i * channels, 0, (size_t)(frames - i) * channels * sizeof(float));

	readPos.store(readFrame, std::memory_order_release);
}
}
