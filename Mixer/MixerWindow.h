#pragma once
#include <QMainWindow>
#include <QVector>
#include "MixerModel.h"

class QHBoxLayout;
class QTimer;

namespace mixer
{
class DeviceBackend;
class SlotPanel;
class StripWidget;

class MixerWindow : public QMainWindow
{
	Q_OBJECT
public:
	MixerWindow(MixerModel* model, DeviceBackend* backend, QWidget* parent = nullptr);

private:
	void rebuildStrips();
	void updateSelection();

	MixerModel* model;
	DeviceBackend* backend;
	QWidget* stripHost;
	QHBoxLayout* stripLayout;
	SlotPanel* panel;
	QVector<StripWidget*> strips;
	QTimer* meterTimer;
};
}
