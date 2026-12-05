#pragma once
#include <map>
#include <QTimer>
#include <memory>
#include "DeviceBackend.h"

namespace eapo { class VirtualDeviceStream; }

namespace mixer
{
// Real backend (Windows):
//  - lists the real render/capture endpoints
//  - hands a free endpoint of the EapoVad driver pool ("Equalizer APO Output n") to every output strip
//  - runs one eapo::VirtualDeviceStream per strip: pool endpoint (loopback) -> filters -> real device
// Virtual INPUT devices need the driver's cable pairs, which do not exist yet; ensureVirtual() says so.
class WinBackend : public DeviceBackend
{
	Q_OBJECT
public:
	WinBackend(MixerModel* model, QObject* parent = nullptr);
	~WinBackend() override;

	QVector<PhysicalDevice> devices() override;
	bool ensureVirtual(Strip& strip, QString* error) override;
	void removeVirtual(Strip& strip) override;
	float level(const Strip& strip) override;
	QString problem() override;

	// Start the streams of all strips that already have a device (call once at startup)
	void restoreAll();

private:
	struct Running
	{
		std::unique_ptr<eapo::VirtualDeviceStream> stream;
		float shown = 0.0f;
	};
	struct Endpoint
	{
		QString id, name;
	};

	QVector<Endpoint> poolEndpoints(); // driver endpoints, assigned or not
	bool isDriverEndpoint(const QString& id, const QString& name) const;
	bool tryRename(const QString& endpointId, const QString& newName);
	void checkStreams();

	MixerModel* model;
	std::map<QString, Running> running; // key: strip id
	QTimer watchdog;
	QString lastRenameWarning;
};
}
