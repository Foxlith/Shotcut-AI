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

#ifndef STDIOMCPCLIENT_H
#define STDIOMCPCLIENT_H

#include "chatprovider.h"

#include <QHash>
#include <QJsonObject>
#include <QObject>
#include <QProcess>
#include <QStringList>

namespace Coproducer {

/// A client of an MCP server that runs as a child process and talks JSON-RPC, one message
/// per line, over stdin and stdout, such as shotcut-analysis (shotcut_analysis.py). The
/// chat panel uses it to give the AI the media analysis tools (silences, transcription,
/// scenes...).
class StdioMcpClient : public QObject
{
    Q_OBJECT

public:
    enum class State { Off, Starting, Ready, Failed };

    explicit StdioMcpClient(QObject *parent = nullptr);
    ~StdioMcpClient() override;

    /// Starts the server and asks for its tools; ready() or failed() follows.
    void start(const QString &program, const QStringList &arguments);
    void stop();
    State state() const { return m_state; }
    QList<ToolDefinition> tools() const { return m_tools; }
    /// Calls a tool; toolFinished() answers with the same id.
    int callTool(const QString &name, const QJsonObject &arguments);

signals:
    void ready();
    void failed(const QString &message);
    /// The MCP result ({"content": [...], "isError": ...}), or an error message.
    void toolFinished(int id, const QJsonObject &result, const QString &error);

private slots:
    void onReadyRead();
    void onFinished(int exitCode, QProcess::ExitStatus status);
    void onErrorOccurred(QProcess::ProcessError error);

private:
    int send(const QString &method, const QJsonObject &params);
    void notify(const QString &method);
    void handle(const QJsonObject &message);
    void fail(const QString &message);

    QProcess m_process;
    QByteArray m_buffer;
    State m_state = State::Off;
    int m_nextId = 0;
    int m_initializeId = -1;
    int m_listId = -1;
    QHash<int, bool> m_pendingCalls;
    QList<ToolDefinition> m_tools;
};

} // namespace Coproducer

#endif // STDIOMCPCLIENT_H
