#pragma once
#include <QFrame>
#include "MixerModel.h"

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QSlider;
class QToolButton;

namespace mixer
{
class LevelMeter;

// One mixer strip (= one virtual device): number, in/out badge, name, preset selector, fader, mute.
class StripWidget : public QFrame
{
	Q_OBJECT
public:
	StripWidget(MixerModel* model, int index, QWidget* parent = nullptr);

	void setIndex(int index);
	int index() const { return stripIndex; }
	void refresh(); // model -> widgets
	void setSelected(bool selected);
	void setLevel(float level);

signals:
	void clicked(int index);
	void removeRequested(int index);

protected:
	void mousePressEvent(QMouseEvent* event) override;
	void contextMenuEvent(QContextMenuEvent* event) override;

private:
	void fillPresets();

	MixerModel* model;
	int stripIndex;

	QLabel* number;
	QLabel* kind;
	QCheckBox* led;
	QLineEdit* name;
	QLabel* virtualName;
	QComboBox* preset;
	QToolButton* savePreset;
	LevelMeter* meter;
	QSlider* fader;
	QLabel* faderValue;
	QToolButton* mute;
};
}
