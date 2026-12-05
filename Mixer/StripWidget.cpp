#include "StripWidget.h"
#include <QCheckBox>
#include <QComboBox>
#include <QContextMenuEvent>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QPainter>
#include <QSignalBlocker>
#include <QSlider>
#include <QStyle>
#include <QToolButton>
#include <QVBoxLayout>

namespace mixer
{
class LevelMeter : public QWidget
{
public:
	explicit LevelMeter(QWidget* parent = nullptr) : QWidget(parent) { setFixedWidth(10); }
	void setLevel(float l)
	{
		l = qBound(0.0f, l, 1.0f);
		if (l != level)
		{
			level = l;
			update();
		}
	}

protected:
	void paintEvent(QPaintEvent*) override
	{
		QPainter p(this);
		p.fillRect(rect(), QColor("#14181b"));
		int h = int(level * (height() - 2));
		QLinearGradient g(0, height(), 0, 0);
		g.setColorAt(0.0, QColor("#4fa30a"));
		g.setColorAt(0.7, QColor("#9be31a"));
		g.setColorAt(0.9, QColor("#e3c21a"));
		g.setColorAt(1.0, QColor("#e3351a"));
		p.fillRect(1, height() - 1 - h, width() - 2, h, g);
	}

private:
	float level = 0.0f;
};

StripWidget::StripWidget(MixerModel* model, int index, QWidget* parent)
	: QFrame(parent), model(model), stripIndex(index)
{
	setObjectName("strip");
	setFixedWidth(122);
	setProperty("selected", false);
	setProperty("bypassed", false);

	number = new QLabel(this);
	number->setObjectName("stripNumber");
	number->setAlignment(Qt::AlignCenter);

	kind = new QLabel(this);
	kind->setAlignment(Qt::AlignCenter);

	led = new QCheckBox(this);
	led->setObjectName("led");
	led->setToolTip(tr("Enable / bypass this virtual device"));

	name = new QLineEdit(this);
	name->setObjectName("stripName");
	name->setAlignment(Qt::AlignCenter);
	name->setToolTip(tr("Name of the virtual device. Empty = \"<device> (Changed)\""));

	virtualName = new QLabel(this);
	virtualName->setObjectName("virtualName");
	virtualName->setAlignment(Qt::AlignCenter);
	virtualName->setWordWrap(true);
	virtualName->setFixedHeight(28);
	virtualName->setAlignment(Qt::AlignCenter);

	preset = new QComboBox(this);
	preset->setToolTip(tr("Preset"));
	preset->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
	preset->setMinimumContentsLength(4);

	savePreset = new QToolButton(this);
	savePreset->setText(tr("Save"));
	savePreset->setToolTip(tr("Save the effects of this strip as a preset"));

	meter = new LevelMeter(this);
	fader = new QSlider(Qt::Vertical, this);
	fader->setRange(-600, 120); // tenths of dB
	fader->setPageStep(10);
	fader->setToolTip(tr("Volume (dB)"));
	faderValue = new QLabel(this);
	faderValue->setAlignment(Qt::AlignCenter);

	mute = new QToolButton(this);
	mute->setText("M");
	mute->setCheckable(true);
	mute->setToolTip(tr("Mute"));

	auto* top = new QHBoxLayout;
	top->setContentsMargins(0, 0, 0, 0);
	top->addWidget(number, 1);
	top->addWidget(kind);

	auto* faderRow = new QHBoxLayout;
	faderRow->setContentsMargins(0, 0, 0, 0);
	faderRow->addWidget(meter);
	faderRow->addWidget(fader, 1);

	auto* bottomRow = new QHBoxLayout;
	bottomRow->setContentsMargins(0, 0, 0, 0);
	bottomRow->setSpacing(4);
	bottomRow->addWidget(savePreset, 1);
	bottomRow->addWidget(mute);

	auto* lay = new QVBoxLayout(this);
	lay->setContentsMargins(5, 5, 5, 5);
	lay->setSpacing(4);
	lay->addLayout(top);
	lay->addWidget(name);
	lay->addWidget(virtualName);
	lay->addWidget(led, 0, Qt::AlignHCenter);
	lay->addWidget(preset);
	lay->addLayout(faderRow, 1);
	lay->addWidget(faderValue);
	lay->addLayout(bottomRow);

	connect(name, &QLineEdit::editingFinished, this, [this]() {
		this->model->setName(stripIndex, name->text());
	});
	connect(led, &QCheckBox::toggled, this, [this](bool on) {
		this->model->strip(stripIndex).enabled = on;
		this->model->touch(stripIndex);
	});
	connect(mute, &QToolButton::toggled, this, [this](bool on) {
		this->model->strip(stripIndex).muted = on;
		this->model->touch(stripIndex);
	});
	connect(fader, &QSlider::valueChanged, this, [this](int v) {
		this->model->strip(stripIndex).volumeDb = v / 10.0;
		this->model->touch(stripIndex);
	});
	connect(preset, QOverload<int>::of(&QComboBox::activated), this, [this](int i) {
		if (i > 0)
			this->model->applyPreset(preset->itemText(i), stripIndex);
	});
	connect(savePreset, &QToolButton::clicked, this, [this]() {
		bool ok = false;
		QString n = QInputDialog::getText(this, tr("Save preset"), tr("Preset name:"), QLineEdit::Normal,
			this->model->strip(stripIndex).preset, &ok);
		if (ok && !n.trimmed().isEmpty())
			this->model->savePreset(n, stripIndex);
	});

	refresh();
}

void StripWidget::setIndex(int index)
{
	stripIndex = index;
	refresh();
}

void StripWidget::fillPresets()
{
	QSignalBlocker b(preset);
	preset->clear();
	preset->addItem(tr("(preset)"));
	preset->addItems(model->presetNames());
	int i = preset->findText(model->strip(stripIndex).preset);
	preset->setCurrentIndex(i < 0 ? 0 : i);
}

void StripWidget::refresh()
{
	const Strip& s = model->strip(stripIndex);
	number->setText(QString::number(stripIndex + 1));

	kind->setObjectName(s.kind == Kind::Input ? "kindIn" : "kindOut");
	kind->setText(s.kind == Kind::Input ? "IN" : "OUT");
	kind->style()->unpolish(kind);
	kind->style()->polish(kind);

	{
		QSignalBlocker b1(name), b2(led), b3(mute), b4(fader);
		name->setText(s.name);
		name->setCursorPosition(0);
		name->setToolTip(s.name + "\n" + tr("Double-click to rename. Empty = \"<device> (Changed)\""));
		led->setChecked(s.enabled);
		mute->setChecked(s.muted);
		fader->setValue(int(s.volumeDb * 10.0 + (s.volumeDb < 0 ? -0.5 : 0.5)));
	}
	virtualName->setText(s.physicalName.isEmpty() ? tr("no device") : s.physicalName);
	faderValue->setText(QStringLiteral("%1 dB").arg(s.volumeDb, 0, 'f', 1));
	fillPresets();

	setProperty("bypassed", !s.enabled);
	style()->unpolish(this);
	style()->polish(this);
}

void StripWidget::setSelected(bool selected)
{
	setProperty("selected", selected);
	style()->unpolish(this);
	style()->polish(this);
	update();
}

void StripWidget::setLevel(float level)
{
	meter->setLevel(level);
}

void StripWidget::mousePressEvent(QMouseEvent* event)
{
	emit clicked(stripIndex);
	QFrame::mousePressEvent(event);
}

void StripWidget::contextMenuEvent(QContextMenuEvent* event)
{
	QMenu menu(this);
	QAction* remove = menu.addAction(tr("Delete this virtual device"));
	if (menu.exec(event->globalPos()) == remove)
		emit removeRequested(stripIndex);
}
}
