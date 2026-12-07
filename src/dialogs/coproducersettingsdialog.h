/*
 * Copyright (c) 2026 Meltytech, LLC
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#ifndef COPRODUCERSETTINGSDIALOG_H
#define COPRODUCERSETTINGSDIALOG_H

#include <QDialog>
#include <QHash>

#include "models/extensionmodel.h"

class QComboBox;
class QDialogButtonBox;
class QLabel;
class QLineEdit;
class QNetworkAccessManager;
class QNetworkReply;
class QPushButton;
class QToolButton;
class QTreeView;
class QWidget;

namespace Coproducer {
class ChatProvider;
}

class CoproducerSettingsDialog : public QDialog
{
    Q_OBJECT

public:
    explicit CoproducerSettingsDialog(QWidget *parent = nullptr);

    // While a model refresh or connection test is underway, cancels only that
    // operation instead of closing the dialog.
    void reject() override;

private slots:
    void onProviderChanged(int index);
    void onModelRowClicked(const QModelIndex &index);
    void onModelContextMenu(const QPoint &pos);
    void onBrowseModelClicked();
    void onRefreshModelsClicked();
    void onRefreshOpenAiModelsClicked();
    void onTestClicked();
    void onAccepted();

private:
    void downloadModel(int index);
    void setCurrentModel(int index);
    void updateModelStatus();
    void refreshOpenAiModels(bool silent);
    void maybeAutoRefreshOpenAiModels();
    void testOpenAi();
    void testLocalModel();
    void testClaude();
    /// Sends "Reply with only the word OK." through \a provider and shows the result.
    void runProviderTest(Coproducer::ChatProvider *provider);
    void finishLocalTest();
    /// Keeps what was typed for the provider being left and shows the next one's.
    void swapProviderFields(const QString &next);
    void setBusy(bool busy);
    QString networkErrorMessage(QNetworkReply *reply, const QByteArray &body) const;
    void showErrorMessage(const QString &title, const QString &text);
    void setLocalModelPath(const QString &path);
    QString currentModelId() const;
    QString currentBaseUrl() const;

    QComboBox *m_providerCombo;
    QLabel *m_modelLabel = nullptr;
    QLabel *m_apiKeyLabel = nullptr;
    QLabel *m_baseUrlLabel = nullptr;
    QComboBox *m_modelEdit;
    QComboBox *m_baseUrlEdit;
    QLineEdit *m_apiKeyEdit;
    QLineEdit *m_localModelLabel;
    QWidget *m_localConfigWidget;
    QTreeView *m_modelTable;
    QToolButton *m_openAiRefreshButton = nullptr;
    QPushButton *m_testButton = nullptr;
    QLabel *m_testStatusLabel = nullptr;
    QDialogButtonBox *m_buttonBox = nullptr;
    ExtensionModel m_model;
    QNetworkAccessManager *m_network;
    QNetworkReply *m_activeReply = nullptr;
    bool m_activeCanceled = false;
    Coproducer::ChatProvider *m_testProvider = nullptr;
    QString m_lastAutoRefreshKey;
    // The model and key of each provider, while the dialog shows another one.
    QString m_shownProvider;
    QHash<QString, QString> m_models;
    QHash<QString, QString> m_keys;
    QLabel *m_claudeNote = nullptr;
};

#endif // COPRODUCERSETTINGSDIALOG_H
