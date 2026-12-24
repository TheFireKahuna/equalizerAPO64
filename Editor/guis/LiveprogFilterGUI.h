/*
    This file is part of Equalizer APO.

    This program is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation; either version 2 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License along
    with this program; if not, write to the Free Software Foundation, Inc.,
    51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA.
*/

#pragma once

#include "Editor/IFilterGUI.h"
#include "filters/liveprog/LiveprogFilter.h"

class FilterTable;

namespace Ui {
class LiveprogFilterGUI;
}

class LiveprogFilterGUI : public IFilterGUI
{
	Q_OBJECT

public:
	explicit LiveprogFilterGUI(FilterTable* filterTable, const QString& path,
		const std::vector<std::pair<std::wstring, double>>& parameterValues);
	~LiveprogFilterGUI();

	void store(QString& command, QString& parameters) override;

private slots:
	void on_browseButton_clicked();

	void on_paramsButton_clicked();

private:
	double parameterValue(const std::wstring& key, double fallback) const;
	void updateLabels();
	QString absoluteScriptPath() const;

	FilterTable* filterTable;
	QString pathText; // script path as stored in the configuration (may be relative)
	Ui::LiveprogFilterGUI* ui;
	LiveprogScriptInfo scriptInfo;
	std::vector<std::pair<std::wstring, double>> parameterValues;
};
