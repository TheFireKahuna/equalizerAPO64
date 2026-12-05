#include "SlotPanel.h"
#include <QCheckBox>
#include <QComboBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QStandardItemModel>
#include <QStyle>
#include <QVBoxLayout>
#include "DeviceBackend.h"

namespace mixer
{
SlotPanel::SlotPanel(MixerModel* model, DeviceBackend* backend, QWidget* parent)
	: QWidget(parent), model(model), backend(backend)
{
	setObjectName("rightPanel");
	setFixedWidth(360);

	title = new QLabel(this);
	title->setObjectName("title");

	device = new QComboBox(this);
	device->setToolTip(tr("Choose the real device. An output creates a virtual output device, an input a virtual input device."));
	deviceHint = new QLabel(this);
	deviceHint->setObjectName("hint");
	deviceHint->setWordWrap(true);

	auto* lay = new QVBoxLayout(this);
	lay->setContentsMargins(8, 8, 8, 8);
	lay->setSpacing(6);
	lay->addWidget(title);
	lay->addWidget(device);
	lay->addWidget(deviceHint);

	const QVector<SlotType>& types = slotTypes();
	for (int i = 0; i < kSlotCount; i++)
	{
		Row r;
		r.frame = new QFrame(this);
		r.frame->setObjectName("slot");
		r.frame->setProperty("empty", true);
		auto* h = new QHBoxLayout(r.frame);
		h->setContentsMargins(6, 4, 6, 4);
		h->setSpacing(6);

		auto* idx = new QLabel(tr("Slot %1").arg(i + 1), r.frame);
		idx->setObjectName("slotIndex");
		idx->setFixedWidth(44);

		r.led = new QCheckBox(r.frame);
		r.led->setObjectName("led");
		r.type = new QComboBox(r.frame);
		for (const SlotType& t : types)
			r.type->addItem(t.label, t.id);
		r.type->setMinimumContentsLength(12);
		r.params = new QLineEdit(r.frame);
		r.params->setPlaceholderText(tr("parameters"));

		auto* top = new QHBoxLayout;
		top->setSpacing(6);
		top->addWidget(r.led);
		top->addWidget(idx);
		top->addWidget(r.type, 1);

		auto* v = new QVBoxLayout;
		v->setContentsMargins(0, 0, 0, 0);
		v->setSpacing(3);
		v->addLayout(top);
		v->addWidget(r.params);
		h->addLayout(v);
		lay->addWidget(r.frame);

		connect(r.type, QOverload<int>::of(&QComboBox::activated), this, [this, i](int c) { onTypeChosen(i, c); });
		connect(r.led, &QCheckBox::toggled, this, [this, i](bool on) {
			if (updating || this->model->current() < 0) return;
			this->model->strip(this->model->current()).fx[i].enabled = on;
			this->model->touch(this->model->current());
		});
		connect(r.params, &QLineEdit::textEdited, this, [this, i](const QString& t) {
			if (updating || this->model->current() < 0) return;
			this->model->strip(this->model->current()).fx[i].params = t;
			this->model->touch(this->model->current());
		});
		rows.append(r);
	}

	auto* previewButton = new QPushButton(tr("Show config.txt"), this);
	previewButton->setCheckable(true);
	preview = new QPlainTextEdit(this);
	preview->setReadOnly(true);
	preview->setVisible(false);
	preview->setMaximumHeight(130);
	connect(previewButton, &QPushButton::toggled, this, [this](bool on) { preview->setVisible(on); });
	lay->addWidget(previewButton);
	lay->addWidget(preview);
	lay->addStretch(1);

	connect(device, QOverload<int>::of(&QComboBox::activated), this, &SlotPanel::onDeviceChosen);
	fillDevices();
	refresh();
}

void SlotPanel::fillDevices()
{
	QSignalBlocker b(device);
	device->clear();
	device->addItem(tr("(none)"), QString());

	auto* m = qobject_cast<QStandardItemModel*>(device->model());
	auto addGroup = [&](const QString& label, Kind kind) {
		device->addItem(label);
		m->item(device->count() - 1)->setFlags(Qt::NoItemFlags); // header, not selectable
		for (const PhysicalDevice& d : backend->devices())
			if (d.kind == kind)
			{
				device->addItem(d.name, d.id);
				device->setItemData(device->count() - 1, int(kind), Qt::UserRole + 1);
			}
	};
	addGroup(tr("--- Outputs (creates a virtual output device) ---"), Kind::Output);
	addGroup(tr("--- Inputs (creates a virtual input device) ---"), Kind::Input);
}

void SlotPanel::onDeviceChosen(int comboIndex)
{
	int cur = model->current();
	if (cur < 0)
		return;

	QString id = device->itemData(comboIndex).toString();
	Strip& before = model->strip(cur);
	if (!before.physicalId.isEmpty())
		backend->removeVirtual(before); // release the old assignment (also when the device is just changed)
	if (id.isEmpty())
	{
		before.virtualId.clear();
		model->setDevice(cur, QString(), QString(), before.kind);
		return;
	}

	Kind kind = Kind(device->itemData(comboIndex, Qt::UserRole + 1).toInt());
	model->setDevice(cur, id, device->itemText(comboIndex), kind);

	QString error;
	Strip& after = model->strip(cur);
	if (!backend->ensureVirtual(after, &error))
		deviceHint->setText(tr("Could not create the virtual device: %1").arg(error));
	model->touch(cur); // ensureVirtual may have set virtualId / name
}

void SlotPanel::onTypeChosen(int slot, int comboIndex)
{
	int cur = model->current();
	if (cur < 0)
		return;
	QString id = rows[slot].type->itemData(comboIndex).toString();
	Slot& s = model->strip(cur).fx[slot];
	if (s.type != id)
	{
		s.type = id;
		const SlotType* t = findSlotType(id);
		s.params = t ? t->defaultParams : QString();
		s.enabled = true;
	}
	model->touch(cur);
}

void SlotPanel::updatePreview()
{
	int cur = model->current();
	preview->setPlainText(cur < 0 ? QString() : model->configText(model->strip(cur)));
}

void SlotPanel::refresh()
{
	updating = true;
	int cur = model->current();
	const bool has = cur >= 0;
	title->setText(has ? tr("Mixer - %1").arg(model->strip(cur).name) : tr("Mixer - add a device with +"));
	device->setEnabled(has);

	if (has)
	{
		const Strip& s = model->strip(cur);
		QSignalBlocker b(device);
		int i = device->findData(s.physicalId);
		device->setCurrentIndex(i < 0 ? 0 : i);
		deviceHint->setText(s.physicalId.isEmpty()
				? tr("Choose a device: an output creates a virtual output, an input a virtual input.")
				: tr("Virtual %1 device: \"%2\". Apps use it; the filters below only affect it.")
					  .arg(s.kind == Kind::Input ? tr("input") : tr("output"), s.name));
	}

	for (int i = 0; i < kSlotCount; i++)
	{
		Row& r = rows[i];
		r.frame->setEnabled(has);
		const Slot sl = has ? model->strip(cur).fx[i] : Slot();
		QSignalBlocker b1(r.type), b2(r.led), b3(r.params);
		int ti = r.type->findData(sl.type);
		r.type->setCurrentIndex(ti < 0 ? 0 : ti);
		r.led->setChecked(sl.enabled);
		if (r.params->text() != sl.params)
			r.params->setText(sl.params);
		bool empty = sl.type.isEmpty();
		r.params->setEnabled(has && !empty);
		r.led->setEnabled(has && !empty);
		r.frame->setProperty("empty", empty);
		r.frame->style()->unpolish(r.frame);
		r.frame->style()->polish(r.frame);
	}
	updatePreview();
	updating = false;
}
}
