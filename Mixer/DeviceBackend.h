#pragma once
#include <QObject>
#include <QVector>
#include "MixerModel.h"

namespace mixer
{
struct PhysicalDevice
{
	QString id;
	QString name;
	Kind kind;
};

// Everything the UI needs from the audio side. The real implementation (Windows) will:
//  - list the real endpoints (Engine/VirtualDeviceStream: listRenderEndpoints + capture)
//  - assign a free endpoint of the driver pool to a strip and name it "<name>"
//  - start/stop one VirtualDeviceStream per strip with the strip's config.txt
class DeviceBackend : public QObject
{
	Q_OBJECT
public:
	using QObject::QObject;
	~DeviceBackend() override = default;

	virtual QVector<PhysicalDevice> devices() = 0;
	// Creates (or renames) the virtual device of this strip. Returns false and fills error on failure.
	// May set strip.virtualId (the model is touched by the caller afterwards).
	virtual bool ensureVirtual(Strip& strip, QString* error) = 0;
	virtual void removeVirtual(Strip& strip) = 0;
	// 0..1 peak level of the strip's output, for the meter
	virtual float level(const Strip& strip) { Q_UNUSED(strip); return 0.0f; }
	// Short text for the status bar about the driver / engine state ("" = everything fine)
	virtual QString problem() { return QString(); }

signals:
	void message(const QString& text);
};

// Fake devices for developing/testing the UI without the driver.
class StubBackend : public DeviceBackend
{
	Q_OBJECT
public:
	using DeviceBackend::DeviceBackend;
	QVector<PhysicalDevice> devices() override;
	bool ensureVirtual(Strip& strip, QString* error) override;
	void removeVirtual(Strip& strip) override;
};
}
