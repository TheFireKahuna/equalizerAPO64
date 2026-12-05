#include "DeviceBackend.h"

namespace mixer
{
QVector<PhysicalDevice> StubBackend::devices()
{
	return {
		{"out-speakers", "Speakers (Realtek Audio)", Kind::Output},
		{"out-headphones", "Headphones (USB DAC)", Kind::Output},
		{"out-hdmi", "LG ULTRAGEAR (NVIDIA High Definition Audio)", Kind::Output},
		{"in-mic", "Microphone (Realtek Audio)", Kind::Input},
		{"in-headset", "Headset Microphone (USB DAC)", Kind::Input},
	};
}

bool StubBackend::ensureVirtual(Strip& strip, QString* error)
{
	Q_UNUSED(error);
	emit message(tr("[demo] virtual %1 device \"%2\" created for \"%3\"")
					 .arg(strip.kind == Kind::Input ? tr("input") : tr("output"), strip.name, strip.physicalName));
	return true;
}

void StubBackend::removeVirtual(Strip& strip)
{
	emit message(tr("[demo] virtual device \"%1\" removed").arg(strip.name));
}
}
