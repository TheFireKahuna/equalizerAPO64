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

#include <QDir>
#include <QFileDialog>
#include <QMessageBox>

#include "Editor/FilterTable.h"

#include "LiveprogFilterGUIDialog.h"
#include "LiveprogFilterGUI.h"
#include "ui_LiveprogFilterGUI.h"

using namespace std;

LiveprogFilterGUI::LiveprogFilterGUI(FilterTable* filterTable, const QString& path,
	const vector<pair<wstring, double>>& parameterValues)
	: IFilterGUI(),
	filterTable(filterTable),
	pathText(path),
	ui(new Ui::LiveprogFilterGUI),
	parameterValues(parameterValues)
{
	ui->setupUi(this);

	LiveprogScript::load(absoluteScriptPath().toStdWString(), scriptInfo);

	updateLabels();
}

LiveprogFilterGUI::~LiveprogFilterGUI()
{
	delete ui;
}

QString LiveprogFilterGUI::absoluteScriptPath() const
{
	QFileInfo fileInfo(filterTable->getConfigPath());
	QDir configDir = fileInfo.absoluteDir();
	QString path = pathText;
	if (path.length() > 0 && QDir::isRelativePath(path))
		fileInfo.setFile(configDir, path);
	else
		fileInfo.setFile(path);

	return fileInfo.absoluteFilePath();
}

double LiveprogFilterGUI::parameterValue(const wstring& key, double fallback) const
{
	for (const pair<wstring, double>& entry : parameterValues)
	{
		if (entry.first == key)
			return entry.second;
	}

	return fallback;
}

void LiveprogFilterGUI::updateLabels()
{
	if (pathText.isEmpty() || scriptInfo.path.empty())
	{
		ui->nameLabel->setText(tr("<no script selected>"));
		ui->descLabel->setText(QString());
		ui->descLabel->setToolTip(QString());
		ui->nameLabel->setToolTip(QString());
		ui->paramsButton->setEnabled(false);
	}
	else
	{
		QString name = QString::fromStdWString(scriptInfo.name);
		if (name.isEmpty())
			name = pathText;
		ui->nameLabel->setText(name);
		ui->nameLabel->setToolTip(absoluteScriptPath());
		QString description = QString::fromStdWString(scriptInfo.description);
		if (description == name || description == pathText)
			description = QString();
		ui->descLabel->setText(description);
		ui->descLabel->setToolTip(description);
		ui->paramsButton->setEnabled(!scriptInfo.parameters.empty());
	}
}

void LiveprogFilterGUI::store(QString& command, QString& parameters)
{
	command = "Liveprog";
	QString path = pathText;
	if (path.contains(' '))
		path = "\"" + path + "\"";
	parameters = path;

	for (const LiveprogParameter& parameter : scriptInfo.parameters)
	{
		double value = parameterValue(parameter.key, parameter.value);
		QString valueText = parameter.isList
			? QString::number((qlonglong)value)
			: QString::number(value, 'g', 10);
		parameters += QString(" %0=%1").arg(QString::fromStdWString(parameter.key), valueText);
	}
}

void LiveprogFilterGUI::on_browseButton_clicked()
{
	QFileInfo fileInfo(filterTable->getConfigPath());
	QDir configDir = fileInfo.absoluteDir();
	QString path = pathText;
	if (path.length() > 0)
		fileInfo.setFile(configDir, path);

	QFileDialog dialog(this, tr("Select EEL script"), fileInfo.absolutePath());
	dialog.setFileMode(QFileDialog::ExistingFile);
	dialog.setNameFilter(tr("EEL scripts (*.eel)"));
	if (path.length() > 0)
		dialog.selectFile(fileInfo.fileName());
	if (dialog.exec() != QDialog::Accepted)
		return;

	QString absolutePath = dialog.selectedFiles().first();
	QString relativePath = configDir.relativeFilePath(absolutePath);
	if (relativePath.startsWith("../../"))
		relativePath = absolutePath;
	pathText = QDir::toNativeSeparators(relativePath);

	scriptInfo = LiveprogScriptInfo();
	LiveprogScript::load(absoluteScriptPath().toStdWString(), scriptInfo);
	parameterValues.clear();
	for (const LiveprogParameter& parameter : scriptInfo.parameters)
		parameterValues.push_back(make_pair(parameter.key, parameter.value));

	updateLabels();
	emit updateModel();
}

void LiveprogFilterGUI::on_paramsButton_clicked()
{
	if (scriptInfo.parameters.empty())
		return;

	LiveprogFilterGUIDialog dialog(scriptInfo, parameterValues, this);
	if (dialog.exec() == QDialog::Accepted)
	{
		parameterValues = dialog.getValues();
		emit updateModel();
	}
}
