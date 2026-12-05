#include "MixerModel.h"
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>
#include <QUuid>

namespace mixer
{
const QVector<SlotType>& slotTypes()
{
	static const QVector<SlotType> types = {
		{QString(), QStringLiteral("(empty)"), QString(), QString()},
		{QStringLiteral("preamp"), QStringLiteral("Preamp"), QStringLiteral("Preamp"), QStringLiteral("-3 dB")},
		{QStringLiteral("peq"), QStringLiteral("Parametric EQ"), QStringLiteral("Filter"), QStringLiteral("ON PK Fc 1000 Hz Gain 0 dB Q 1.0")},
		{QStringLiteral("graphic"), QStringLiteral("Graphic EQ"), QStringLiteral("GraphicEQ"),
			QStringLiteral("25 0; 40 0; 63 0; 100 0; 160 0; 250 0; 400 0; 630 0; 1000 0; 1600 0; 2500 0; 4000 0; 6300 0; 10000 0; 16000 0")},
		{QStringLiteral("vst"), QStringLiteral("VST plugin"), QStringLiteral("VSTPlugin"), QStringLiteral("Library \"C:\\Program Files\\Common Files\\VST3\\plugin.vst3\"")},
		{QStringLiteral("convolution"), QStringLiteral("Convolution"), QStringLiteral("Convolution"), QStringLiteral("impulse.wav")},
		{QStringLiteral("delay"), QStringLiteral("Delay"), QStringLiteral("Delay"), QStringLiteral("10 ms")},
		{QStringLiteral("copy"), QStringLiteral("Channel mix"), QStringLiteral("Copy"), QStringLiteral("L=0.5*L+0.5*R R=0.5*L+0.5*R")},
		{QStringLiteral("custom"), QStringLiteral("Custom line"), QString(), QStringLiteral("# any config.txt line")},
	};
	return types;
}

const SlotType* findSlotType(const QString& id)
{
	for (const SlotType& t : slotTypes())
		if (t.id == id)
			return &t;
	return nullptr;
}

MixerModel::MixerModel(const QString& dataDir, QObject* parent)
	: QObject(parent), dataDir(dataDir)
{
	saveTimer.setSingleShot(true);
	saveTimer.setInterval(300);
	connect(&saveTimer, &QTimer::timeout, this, [this]() { save(); });
	QDir().mkpath(dataDir);
}

void MixerModel::setCurrent(int i)
{
	if (i == currentIndex || i < -1 || i >= strips.size())
		return;
	currentIndex = i;
	emit currentChanged(i);
}

int MixerModel::addStrip()
{
	Strip s;
	s.id = QUuid::createUuid().toString(QUuid::WithoutBraces).left(8);
	s.name = QStringLiteral("Insert %1").arg(strips.size() + 1);
	strips.append(s);
	int i = strips.size() - 1;
	emit stripAdded(i);
	setCurrent(i);
	touch(i);
	return i;
}

void MixerModel::removeStrip(int i)
{
	if (i < 0 || i >= strips.size())
		return;
	strips.removeAt(i);
	emit stripRemoved(i);
	currentIndex = -1;
	setCurrent(strips.isEmpty() ? -1 : qMin(i, strips.size() - 1));
	scheduleSave();
}

void MixerModel::setDevice(int i, const QString& id, const QString& name, Kind kind)
{
	Strip& s = strips[i];
	s.physicalId = id;
	s.physicalName = name;
	s.kind = kind;
	if (!s.customName)
		s.name = name.isEmpty() ? QStringLiteral("Insert %1").arg(i + 1) : name + QStringLiteral(" (Changed)");
	touch(i);
}

void MixerModel::setName(int i, const QString& name)
{
	Strip& s = strips[i];
	QString n = name.trimmed();
	if (n.isEmpty())
	{
		s.customName = false;
		s.name = s.physicalName.isEmpty() ? QStringLiteral("Insert %1").arg(i + 1) : s.physicalName + QStringLiteral(" (Changed)");
	}
	else
	{
		s.customName = true;
		s.name = n;
	}
	touch(i);
}

void MixerModel::touch(int i)
{
	if (i < 0 || i >= strips.size())
		return;
	if (!dirty.contains(strips[i].id))
		dirty.append(strips[i].id);
	emit stripChanged(i);
	scheduleSave();
}

void MixerModel::scheduleSave()
{
	saveTimer.start();
}

// ---- presets ---------------------------------------------------------------------------------------

static QJsonObject slotsToJson(const QVector<Slot>& fx)
{
	QJsonArray a;
	for (const Slot& sl : fx)
		a.append(QJsonObject{{"type", sl.type}, {"params", sl.params}, {"enabled", sl.enabled}});
	return QJsonObject{{"fx", a}};
}

static void slotsFromJson(const QJsonArray& a, QVector<Slot>& fx)
{
	fx = QVector<Slot>(kSlotCount);
	for (int k = 0; k < a.size() && k < kSlotCount; k++)
	{
		QJsonObject o = a[k].toObject();
		fx[k].type = o["type"].toString();
		fx[k].params = o["params"].toString();
		fx[k].enabled = o["enabled"].toBool(true);
	}
}

QStringList MixerModel::presetNames() const
{
	QDir d(dataDir + "/presets");
	QStringList names;
	for (const QString& f : d.entryList({"*.json"}, QDir::Files, QDir::Name | QDir::IgnoreCase))
		names << f.left(f.size() - 5);
	return names;
}

bool MixerModel::savePreset(const QString& name, int stripIndex)
{
	QString clean = name;
	clean.remove(QRegularExpression("[\\\\/:*?\"<>|]"));
	clean = clean.trimmed();
	if (clean.isEmpty() || stripIndex < 0 || stripIndex >= strips.size())
		return false;
	QDir().mkpath(dataDir + "/presets");
	QJsonObject o = slotsToJson(strips[stripIndex].fx);
	o["volumeDb"] = strips[stripIndex].volumeDb;
	QSaveFile f(dataDir + "/presets/" + clean + ".json");
	if (!f.open(QIODevice::WriteOnly))
		return false;
	f.write(QJsonDocument(o).toJson());
	if (!f.commit())
		return false;
	strips[stripIndex].preset = clean;
	touch(stripIndex);
	return true;
}

bool MixerModel::applyPreset(const QString& name, int stripIndex)
{
	QFile f(dataDir + "/presets/" + name + ".json");
	if (stripIndex < 0 || stripIndex >= strips.size() || !f.open(QIODevice::ReadOnly))
		return false;
	QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
	slotsFromJson(o["fx"].toArray(), strips[stripIndex].fx);
	strips[stripIndex].volumeDb = o["volumeDb"].toDouble(0.0);
	strips[stripIndex].preset = name;
	touch(stripIndex);
	return true;
}

// ---- config.txt ------------------------------------------------------------------------------------

QString MixerModel::configText(const Strip& s) const
{
	QString t;
	t += QStringLiteral("# Generated by the Equalizer APO mixer for \"%1\". Edit it in the mixer, not here.\n").arg(s.name);
	if (!s.enabled)
	{
		t += QStringLiteral("# strip bypassed\n");
		return t;
	}
	t += QStringLiteral("Preamp: %1 dB\n").arg(s.muted ? -120.0 : s.volumeDb, 0, 'f', 1);
	for (const Slot& sl : s.fx)
	{
		const SlotType* type = findSlotType(sl.type);
		if (!type || type->id.isEmpty())
			continue;
		QString line = type->configKey.isEmpty() ? sl.params : type->configKey + QStringLiteral(": ") + sl.params;
		t += (sl.enabled ? QString() : QStringLiteral("# ")) + line + '\n';
	}
	return t;
}

QString MixerModel::configPath(const Strip& s) const
{
	return dataDir + "/devices/" + s.id + "/config.txt";
}

void MixerModel::writeConfig(const Strip& s)
{
	QDir().mkpath(dataDir + "/devices/" + s.id);
	QSaveFile f(configPath(s));
	if (f.open(QIODevice::WriteOnly | QIODevice::Text))
	{
		f.write(configText(s).toUtf8());
		f.commit();
	}
}

void MixerModel::writeAllConfigs()
{
	for (const Strip& s : strips)
		writeConfig(s);
}

// ---- mixer.json ------------------------------------------------------------------------------------

void MixerModel::save()
{
	for (const QString& id : dirty)
		for (const Strip& s : strips)
			if (s.id == id)
				writeConfig(s);
	dirty.clear();

	QJsonArray arr;
	for (const Strip& s : strips)
	{
		QJsonObject o = slotsToJson(s.fx);
		o["id"] = s.id;
		o["name"] = s.name;
		o["customName"] = s.customName;
		o["kind"] = s.kind == Kind::Input ? "input" : "output";
		o["physicalId"] = s.physicalId;
		o["physicalName"] = s.physicalName;
		o["virtualId"] = s.virtualId;
		o["preset"] = s.preset;
		o["volumeDb"] = s.volumeDb;
		o["muted"] = s.muted;
		o["enabled"] = s.enabled;
		arr.append(o);
	}
	QSaveFile f(dataDir + "/mixer.json");
	if (f.open(QIODevice::WriteOnly))
	{
		f.write(QJsonDocument(QJsonObject{{"strips", arr}}).toJson());
		f.commit();
	}
}

void MixerModel::load()
{
	QFile f(dataDir + "/mixer.json");
	if (!f.open(QIODevice::ReadOnly))
		return;
	QJsonArray arr = QJsonDocument::fromJson(f.readAll()).object()["strips"].toArray();
	strips.clear();
	for (const QJsonValue& v : arr)
	{
		QJsonObject o = v.toObject();
		Strip s;
		s.id = o["id"].toString();
		s.name = o["name"].toString();
		s.customName = o["customName"].toBool();
		s.kind = o["kind"].toString() == "input" ? Kind::Input : Kind::Output;
		s.physicalId = o["physicalId"].toString();
		s.physicalName = o["physicalName"].toString();
		s.virtualId = o["virtualId"].toString();
		s.preset = o["preset"].toString();
		s.volumeDb = o["volumeDb"].toDouble();
		s.muted = o["muted"].toBool();
		s.enabled = o["enabled"].toBool(true);
		slotsFromJson(o["fx"].toArray(), s.fx);
		if (s.id.isEmpty())
			s.id = QUuid::createUuid().toString(QUuid::WithoutBraces).left(8);
		strips.append(s);
	}
	currentIndex = strips.isEmpty() ? -1 : 0;
}
}
