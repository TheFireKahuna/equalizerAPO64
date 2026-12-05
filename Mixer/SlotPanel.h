#pragma once
#include <QWidget>
#include "MixerModel.h"

class QComboBox;
class QFrame;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QCheckBox;

namespace mixer
{
class DeviceBackend;

// Right side of the window: device selection on top, 10 effect fx below, config preview at the bottom.
class SlotPanel : public QWidget
{
	Q_OBJECT
public:
	SlotPanel(MixerModel* model, DeviceBackend* backend, QWidget* parent = nullptr);
	void refresh(); // shows the current strip

private:
	struct Row
	{
		QFrame* frame;
		QCheckBox* led;
		QComboBox* type;
		QLineEdit* params;
	};

	void fillDevices();
	void onDeviceChosen(int comboIndex);
	void onTypeChosen(int slot, int comboIndex);
	void updatePreview();

	MixerModel* model;
	DeviceBackend* backend;
	QLabel* title;
	QComboBox* device;
	QLabel* deviceHint;
	QVector<Row> rows;
	QPlainTextEdit* preview;
	bool updating = false;
};
}
