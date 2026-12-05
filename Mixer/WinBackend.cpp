#include "stdafx.h"
#include <initguid.h>
#include <mmdeviceapi.h>
#include <functiondiscoverykeys_devpkey.h>
#include <propvarutil.h>
#include <wrl/client.h>
#include <QDir>
#include "../Engine/VirtualDeviceStream.h"
#include "WinBackend.h"

using Microsoft::WRL::ComPtr;

namespace mixer
{
static const wchar_t* kPoolName = L"Equalizer APO Output";

WinBackend::WinBackend(MixerModel* model, QObject* parent)
	: DeviceBackend(parent), model(model)
{
	watchdog.setInterval(2000);
	connect(&watchdog, &QTimer::timeout, this, [this]() { checkStreams(); });
	watchdog.start();
}

WinBackend::~WinBackend()
{
	for (auto& kv : running)
		kv.second.stream->stop();
	running.clear();
}

bool WinBackend::isDriverEndpoint(const QString& id, const QString& name) const
{
	if (name.contains(QString::fromWCharArray(kPoolName)))
		return true;
	for (int i = 0; i < model->count(); i++)
		if (model->strip(i).virtualId == id)
			return true;
	return false;
}

QVector<WinBackend::Endpoint> WinBackend::poolEndpoints()
{
	QVector<Endpoint> pool;
	for (const eapo::EndpointInfo& e : eapo::listEndpoints(false))
	{
		Endpoint ep{QString::fromStdWString(e.id), QString::fromStdWString(e.name)};
		if (isDriverEndpoint(ep.id, ep.name))
			pool.append(ep);
	}
	return pool;
}

QVector<PhysicalDevice> WinBackend::devices()
{
	QVector<PhysicalDevice> result;
	for (const eapo::EndpointInfo& e : eapo::listEndpoints(false))
	{
		QString id = QString::fromStdWString(e.id), name = QString::fromStdWString(e.name);
		if (!isDriverEndpoint(id, name))
			result.append({id, name, Kind::Output});
	}
	for (const eapo::EndpointInfo& e : eapo::listEndpoints(true))
		result.append({QString::fromStdWString(e.id), QString::fromStdWString(e.name), Kind::Input});
	return result;
}

bool WinBackend::ensureVirtual(Strip& strip, QString* error)
{
	removeVirtual(strip); // restart cleanly (device or config changed)

	if (strip.physicalId.isEmpty())
		return true;

	if (strip.kind == Kind::Input)
	{
		if (error)
			*error = tr("Virtual input devices need the driver's cable pairs, which are not implemented yet.");
		return false;
	}

	// pick the endpoint: keep the old one if it still exists, otherwise a free one
	QVector<Endpoint> pool = poolEndpoints();
	if (pool.isEmpty())
	{
		if (error)
			*error = tr("The virtual audio driver (EapoVad) is not installed.");
		return false;
	}

	QString chosen;
	QString wantedId = strip.virtualId;
	for (const Endpoint& e : pool)
		if (!wantedId.isEmpty() && e.id == wantedId)
			chosen = e.id;
	if (chosen.isEmpty())
	{
		for (const Endpoint& e : pool)
		{
			bool used = false;
			for (int i = 0; i < model->count(); i++)
				if (model->strip(i).id != strip.id && model->strip(i).virtualId == e.id)
					used = true;
			if (!used && e.name.contains(QString::fromWCharArray(kPoolName)))
			{
				chosen = e.id;
				break;
			}
		}
	}
	if (chosen.isEmpty())
	{
		if (error)
			*error = tr("All %1 virtual endpoints of the driver are in use.").arg(pool.size());
		return false;
	}

	model->ensureConfig(strip);

	eapo::StreamOptions options;
	options.virtualDeviceId = chosen.toStdWString();
	options.physicalDeviceId = strip.physicalId.toStdWString();
	options.configPath = QDir::toNativeSeparators(model->configPath(strip)).toStdWString();
	options.deviceName = strip.physicalName.toStdWString();

	Running r;
	r.stream.reset(new eapo::VirtualDeviceStream());
	std::wstring err;
	if (!r.stream->start(options, err))
	{
		if (error)
			*error = QString::fromStdWString(err);
		return false;
	}
	running.emplace(strip.id, std::move(r));
	strip.virtualId = chosen;

	if (tryRename(chosen, strip.name))
		emit message(tr("Virtual device \"%1\" is active.").arg(strip.name));
	else
		emit message(tr("Active on \"%1\". (Could not rename the Windows device; run the mixer as administrator.)").arg(strip.physicalName));
	return true;
}

void WinBackend::removeVirtual(Strip& strip)
{
	auto it = running.find(strip.id);
	if (it != running.end())
	{
		it->second.stream->stop();
		running.erase(it);
	}
}

float WinBackend::level(const Strip& strip)
{
	auto it = running.find(strip.id);
	if (it == running.end())
		return 0.0f;
	float peak = it->second.stream->takePeak();
	it->second.shown = peak > it->second.shown ? peak : it->second.shown * 0.85f; // fast attack, slow decay
	return it->second.shown;
}

QString WinBackend::problem()
{
	if (poolEndpoints().isEmpty())
		return tr("Virtual audio driver not installed");
	for (auto& kv : running)
		if (kv.second.stream->deviceLost())
			return tr("An audio device changed, reconnecting...");
	return QString();
}

void WinBackend::checkStreams()
{
	for (int i = 0; i < model->count(); i++)
	{
		Strip& s = model->strip(i);
		auto it = running.find(s.id);
		if (it != running.end() && it->second.stream->deviceLost())
		{
			QString error;
			if (ensureVirtual(s, &error))
				emit message(tr("\"%1\" reconnected.").arg(s.name));
		}
	}
}

void WinBackend::restoreAll()
{
	for (int i = 0; i < model->count(); i++)
	{
		Strip& s = model->strip(i);
		if (s.physicalId.isEmpty())
			continue;
		QString error;
		if (!ensureVirtual(s, &error))
			emit message(tr("\"%1\": %2").arg(s.name, error));
	}
}

// Best effort: the endpoint property stores are write protected for normal users.
bool WinBackend::tryRename(const QString& endpointId, const QString& newName)
{
	ComPtr<IMMDeviceEnumerator> enumerator;
	ComPtr<IMMDevice> device;
	ComPtr<IPropertyStore> store;
	if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), NULL, CLSCTX_ALL, IID_PPV_ARGS(&enumerator))))
		return false;
	if (FAILED(enumerator->GetDevice(endpointId.toStdWString().c_str(), &device)))
		return false;
	if (FAILED(device->OpenPropertyStore(STGM_WRITE, &store)))
		return false;

	PROPVARIANT v;
	if (FAILED(InitPropVariantFromString(newName.toStdWString().c_str(), &v)))
		return false;
	HRESULT hr = store->SetValue(PKEY_Device_DeviceDesc, v);
	if (SUCCEEDED(hr))
		hr = store->Commit();
	PropVariantClear(&v);
	return SUCCEEDED(hr);
}
}
