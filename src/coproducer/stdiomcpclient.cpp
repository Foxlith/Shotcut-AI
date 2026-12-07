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

#include "stdiomcpclient.h"

#include "Logger.h"

#include <QJsonArray>
#include <QJsonDocument>

namespace Coproducer {

StdioMcpClient::StdioMcpClient(QObject *parent)
    : QObject(parent)
{
    connect(&m_process, &QProcess::readyReadStandardOutput, this, &StdioMcpClient::onReadyRead);
    connect(&m_process, &QProcess::finished, this, &StdioMcpClient::onFinished);
    connect(&m_process, &QProcess::errorOccurred, this, &StdioMcpClient::onErrorOccurred);
}

StdioMcpClient::~StdioMcpClient()
{
    stop();
}

void StdioMcpClient::start(const QString &program, const QStringList &arguments)
{
    if (m_state == State::Starting || m_state == State::Ready)
        return;
    m_state = State::Starting;
    m_buffer.clear();
    m_tools.clear();
    m_pendingCalls.clear();
    // Its log goes to stderr; only stdout carries messages.
    m_process.setProcessChannelMode(QProcess::SeparateChannels);
    m_process.setReadChannel(QProcess::StandardOutput);
    m_process.start(program, arguments);
    m_initializeId = send(QStringLiteral("initialize"),
                          QJsonObject{{"protocolVersion", "2025-06-18"},
                                      {"capabilities", QJsonObject()},
                                      {"clientInfo",
                                       QJsonObject{{"name", "shotcut-ai-chat"}, {"version", "1"}}}});
}

void StdioMcpClient::stop()
{
    if (m_process.state() != QProcess::NotRunning) {
        disconnect(&m_process, nullptr, this, nullptr);
        m_process.closeWriteChannel();
        if (!m_process.waitForFinished(1000))
            m_process.kill();
        m_process.waitForFinished(1000);
    }
    m_state = State::Off;
}

int StdioMcpClient::callTool(const QString &name, const QJsonObject &arguments)
{
    const int id = send(QStringLiteral("tools/call"),
                        QJsonObject{{"name", name}, {"arguments", arguments}});
    m_pendingCalls.insert(id, true);
    return id;
}

int StdioMcpClient::send(const QString &method, const QJsonObject &params)
{
    const int id = ++m_nextId;
    const QJsonObject message{{"jsonrpc", "2.0"},
                              {"id", id},
                              {"method", method},
                              {"params", params}};
    m_process.write(QJsonDocument(message).toJson(QJsonDocument::Compact) + '\n');
    return id;
}

void StdioMcpClient::notify(const QString &method)
{
    const QJsonObject message{{"jsonrpc", "2.0"}, {"method", method}};
    m_process.write(QJsonDocument(message).toJson(QJsonDocument::Compact) + '\n');
}

void StdioMcpClient::onReadyRead()
{
    m_buffer += m_process.readAllStandardOutput();
    int newline;
    while ((newline = m_buffer.indexOf('\n')) >= 0) {
        const auto line = m_buffer.left(newline).trimmed();
        m_buffer.remove(0, newline + 1);
        if (line.isEmpty())
            continue;
        const auto document = QJsonDocument::fromJson(line);
        if (document.isObject())
            handle(document.object());
    }
}

void StdioMcpClient::handle(const QJsonObject &message)
{
    if (!message.contains("id") || message.value("id").isNull())
        return; // A notification, such as the progress of a job.
    const int id = message.value("id").toInt();
    const auto error = message.value("error").toObject().value("message").toString();
    if (id == m_initializeId) {
        if (!error.isEmpty()) {
            fail(error);
            return;
        }
        notify(QStringLiteral("notifications/initialized"));
        m_listId = send(QStringLiteral("tools/list"), QJsonObject());
    } else if (id == m_listId) {
        if (!error.isEmpty()) {
            fail(error);
            return;
        }
        for (const auto &value : message.value("result").toObject().value("tools").toArray()) {
            const auto tool = value.toObject();
            m_tools.append({tool.value("name").toString(),
                            tool.value("description").toString(),
                            tool.value("inputSchema").toObject()});
        }
        m_state = State::Ready;
        LOG_INFO() << "Coproducer: the analysis server is ready with" << m_tools.size()
                   << "tool(s)";
        emit ready();
    } else if (m_pendingCalls.remove(id)) {
        emit toolFinished(id, message.value("result").toObject(), error);
    }
}

void StdioMcpClient::fail(const QString &message)
{
    LOG_WARNING() << "Coproducer: the analysis server is not available:" << message;
    const auto pending = m_pendingCalls.keys();
    m_pendingCalls.clear();
    const bool wasStarting = m_state == State::Starting;
    m_state = State::Failed;
    for (const int id : pending)
        emit toolFinished(id, QJsonObject(), message);
    if (wasStarting)
        emit failed(message);
}

void StdioMcpClient::onFinished(int exitCode, QProcess::ExitStatus)
{
    fail(tr("The analysis server stopped (exit code %1).").arg(exitCode));
}

void StdioMcpClient::onErrorOccurred(QProcess::ProcessError error)
{
    if (error == QProcess::FailedToStart)
        fail(tr("The analysis server could not start: %1").arg(m_process.errorString()));
}

} // namespace Coproducer
