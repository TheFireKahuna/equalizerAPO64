#include <QApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QStandardPaths>
#include <QTimer>
#include "DeviceBackend.h"
#ifdef EAPO_WINDOWS_BACKEND
#include "WinBackend.h"
#endif
#include "MixerModel.h"
#include "MixerWindow.h"
#include "Theme.h"

using namespace mixer;

// Sample content for screenshots / first look (--demo)
static void seedDemo(MixerModel& m)
{
	int a = m.addStrip();
	m.setDevice(a, "out-speakers", "Speakers (Realtek Audio)", Kind::Output);
	m.strip(a).volumeDb = -3.0;
	m.strip(a).fx[0] = {"peq", "ON PK Fc 80 Hz Gain 3.5 dB Q 0.9", true};
	m.strip(a).fx[1] = {"peq", "ON PK Fc 3200 Hz Gain -2 dB Q 2.0", true};
	m.strip(a).fx[2] = {"vst", "Library \"C:\\Program Files\\Common Files\\VST3\\Compressor.vst3\"", true};
	m.strip(a).fx[3] = {"delay", "10 ms", false};
	m.touch(a);

	int b = m.addStrip();
	m.setDevice(b, "out-headphones", "Headphones (USB DAC)", Kind::Output);
	m.strip(b).fx[0] = {"graphic", slotTypes()[3].defaultParams, true};
	m.touch(b);

	int c = m.addStrip();
	m.setDevice(c, "in-mic", "Microphone (Realtek Audio)", Kind::Input);
	m.strip(c).volumeDb = 4.5;
	m.strip(c).fx[0] = {"preamp", "-3 dB", true};
	m.touch(c);

	m.addStrip(); // an empty one
	m.setCurrent(0);
}

int main(int argc, char** argv)
{
	QApplication app(argc, argv);
	app.setApplicationName("EqualizerAPO-Mixer");
	app.setStyle("Fusion");
	app.setStyleSheet(themeStyleSheet());

	QCommandLineParser parser;
	QCommandLineOption dataDirOpt("data-dir", "Folder for mixer.json, presets and per-device configs", "dir");
	QCommandLineOption demoOpt("demo", "Fill with sample strips");
	QCommandLineOption shotOpt("screenshot", "Save a screenshot and quit", "file");
	parser.addOptions({dataDirOpt, demoOpt, shotOpt});
	parser.process(app);

	QString dataDir = parser.isSet(dataDirOpt)
		? parser.value(dataDirOpt)
		: QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);

	MixerModel model(dataDir);
	model.load();
#ifdef EAPO_WINDOWS_BACKEND
	WinBackend winBackend(&model);
	DeviceBackend& backend = winBackend;
#else
	StubBackend stubBackend; // development on other platforms
	DeviceBackend& backend = stubBackend;
#endif

	if (parser.isSet(demoOpt) && model.count() == 0)
		seedDemo(model);

	MixerWindow window(&model, &backend);
	window.show();

#ifdef EAPO_WINDOWS_BACKEND
	winBackend.restoreAll(); // start the streams of the saved strips
#endif

	if (parser.isSet(shotOpt))
	{
		QTimer::singleShot(400, [&]() {
			window.grab().save(parser.value(shotOpt));
			QApplication::quit();
		});
	}
	int rc = app.exec();
	model.save();
	return rc; // the backend stops its streams in its destructor
}
