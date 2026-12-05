#pragma once
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVector>

namespace mixer
{
enum class Kind { Output, Input };
constexpr int kSlotCount = 10;

// One kind of effect that can be put into a slot. It becomes one line of the device's config.txt.
struct SlotType
{
	QString id; // stored in mixer.json ("" = empty slot)
	QString label; // shown in the combo box
	QString configKey; // "Filter", "VSTPlugin", ... ("" = raw line)
	QString defaultParams;
};
const QVector<SlotType>& slotTypes();
const SlotType* findSlotType(const QString& id);

struct Slot
{
	QString type;
	QString params;
	bool enabled = true;
};

// One strip = one virtual device ("<original> (Changed)")
struct Strip
{
	QString id; // stable, used for the config directory
	QString name; // name of the virtual device
	bool customName = false; // false: name follows "<original> (Changed)"
	Kind kind = Kind::Output;
	QString physicalId, physicalName; // the real device behind it (empty: none chosen yet)
	QString virtualId; // endpoint id of the driver device that is assigned to this strip
	QString preset;
	double volumeDb = 0.0;
	bool muted = false;
	bool enabled = true; // bypass switch of the whole strip
	QVector<Slot> fx = QVector<Slot>(kSlotCount);
};

class MixerModel : public QObject
{
	Q_OBJECT
public:
	explicit MixerModel(const QString& dataDir, QObject* parent = nullptr);

	int count() const { return strips.size(); }
	Strip& strip(int i) { return strips[i]; }
	const Strip& strip(int i) const { return strips[i]; }
	int current() const { return currentIndex; }
	void setCurrent(int i);

	int addStrip();
	void removeStrip(int i);
	void setDevice(int i, const QString& id, const QString& name, Kind kind);
	void setName(int i, const QString& name);
	void touch(int i); // call after editing a strip directly

	QStringList presetNames() const;
	bool savePreset(const QString& name, int stripIndex);
	bool applyPreset(const QString& name, int stripIndex);

	// config.txt of a strip: Preamp (fader) + one line per slot
	QString configText(const Strip& s) const;
	QString configPath(const Strip& s) const;
	void ensureConfig(const Strip& s) { writeConfig(s); } // make sure config.txt exists and is current

	void load();
	void save();
	void writeAllConfigs();

signals:
	void stripAdded(int index);
	void stripRemoved(int index);
	void stripChanged(int index);
	void currentChanged(int index);

private:
	void scheduleSave();
	void writeConfig(const Strip& s);

	QString dataDir;
	QVector<Strip> strips;
	int currentIndex = -1;
	QTimer saveTimer;
	QVector<QString> dirty; // strip ids whose config has to be rewritten
};
}
