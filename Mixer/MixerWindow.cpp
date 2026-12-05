#include "MixerWindow.h"
#include <QHBoxLayout>
#include <QLabel>
#include <QDir>
#include <QScrollArea>
#include <QStatusBar>
#include <QTimer>
#include <QToolButton>
#include "DeviceBackend.h"
#include "SlotPanel.h"
#include "StripWidget.h"

namespace mixer
{
MixerWindow::MixerWindow(MixerModel* model, DeviceBackend* backend, QWidget* parent)
	: QMainWindow(parent), model(model), backend(backend)
{
	setWindowTitle(tr("Equalizer APO Mixer"));
	resize(1100, 640);

	auto* central = new QWidget(this);
	auto* root = new QHBoxLayout(central);
	root->setContentsMargins(0, 0, 0, 0);
	root->setSpacing(0);

	// left: strips
	auto* area = new QScrollArea(central);
	area->setObjectName("stripArea");
	area->setWidgetResizable(true);
	area->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	stripHost = new QWidget;
	stripHost->setObjectName("stripHost");
	stripLayout = new QHBoxLayout(stripHost);
	stripLayout->setContentsMargins(6, 6, 6, 6);
	stripLayout->setSpacing(4);
	area->setWidget(stripHost);

	// right: device + slots
	panel = new SlotPanel(model, backend, central);

	root->addWidget(area, 1);
	root->addWidget(panel);
	setCentralWidget(central);

	connect(model, &MixerModel::stripAdded, this, [this]() { rebuildStrips(); });
	connect(model, &MixerModel::stripRemoved, this, [this]() { rebuildStrips(); });
	connect(model, &MixerModel::currentChanged, this, [this]() {
		updateSelection();
		panel->refresh();
	});
	connect(model, &MixerModel::stripChanged, this, [this](int i) {
		if (i >= 0 && i < strips.size())
			strips[i]->refresh();
		if (i == this->model->current())
			panel->refresh();
	});
	connect(backend, &DeviceBackend::message, this, [this](const QString& m) { statusBar()->showMessage(m, 6000); });

	meterTimer = new QTimer(this);
	meterTimer->setInterval(50);
	connect(meterTimer, &QTimer::timeout, this, [this]() {
		for (int i = 0; i < strips.size() && i < this->model->count(); i++)
			strips[i]->setLevel(this->backend->level(this->model->strip(i)));
	});
	meterTimer->start();

	// permanent status: driver missing / device changed
	auto* problem = new QLabel(this);
	problem->setStyleSheet("color: #e3a21a; padding-right: 8px;");
	statusBar()->addPermanentWidget(problem);
	auto* problemTimer = new QTimer(this);
	problemTimer->setInterval(2000);
	connect(problemTimer, &QTimer::timeout, this, [this, problem]() { problem->setText(this->backend->problem()); });
	problemTimer->start();

	statusBar()->showMessage(tr("Click + to add a virtual device, then pick the real device on the right."));
	rebuildStrips();
	panel->refresh();
}

void MixerWindow::rebuildStrips()
{
	for (StripWidget* s : strips)
	{
		stripLayout->removeWidget(s);
		s->deleteLater();
	}
	strips.clear();
	// remove the old "+" button / stretch
	while (QLayoutItem* it = stripLayout->takeAt(0))
	{
		if (it->widget())
			it->widget()->deleteLater();
		delete it;
	}

	for (int i = 0; i < model->count(); i++)
	{
		auto* w = new StripWidget(model, i, stripHost);
		connect(w, &StripWidget::clicked, model, &MixerModel::setCurrent);
		connect(w, &StripWidget::removeRequested, this, [this](int idx) {
			backend->removeVirtual(model->strip(idx));
			model->removeStrip(idx);
		});
		stripLayout->addWidget(w);
		strips.append(w);
	}

	auto* add = new QToolButton(stripHost);
	add->setObjectName("addStrip");
	add->setText("+");
	add->setToolTip(tr("Add a virtual device"));
	connect(add, &QToolButton::clicked, model, [this]() { model->addStrip(); });
	stripLayout->addWidget(add, 0, Qt::AlignTop);
	stripLayout->addStretch(1);

	updateSelection();
}

void MixerWindow::updateSelection()
{
	for (int i = 0; i < strips.size(); i++)
		strips[i]->setSelected(i == model->current());
}
}
