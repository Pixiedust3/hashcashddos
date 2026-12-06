#include "Tcpserver.h"
#include "hashcash.h"
#include <algorithm>

HashcashServer::HashcashServer(QObject *parent)
    : QObject(parent)
{
    mserver_ = new QTcpServer(this);
    connect(mserver_, &QTcpServer::newConnection, this, &HashcashServer::onNewConnection);
}

HashcashServer::~HashcashServer()
{
    stopListening();
}

bool HashcashServer::startListening(quint16 port)
{
    if (mserver_->listen(QHostAddress::Any, port)) {
        emit updateUiLog(QString("[SERVER] Server listening on port %1...").arg(port));
        return true;
    }
    emit updateUiLog(QString("[SERVER] Failed to listen on port %1: %2")
                     .arg(port).arg(mserver_->errorString()));
    return false;
}

bool HashcashServer::stopListening()
{
    if (!mserver_->isListening())
        return false;
    for (QTcpSocket *socket : msocket_) {
        socket->disconnect(this);
        socket->disconnectFromHost();
    }
    msocket_.clear();
    mserver_->close();
    emit updateUiLog("[SERVER] Server stopped.");
    return true;
}

bool HashcashServer::hasPendingConnections() const
{
    return mserver_->hasPendingConnections();
}

bool HashcashServer::isListening() const
{
    return mserver_->isListening();
}

void HashcashServer::onNewConnection()
{
    while (mserver_->hasPendingConnections()) {
        QTcpSocket *socket = mserver_->nextPendingConnection();
        msocket_.push_back(socket);
        connect(socket, &QTcpSocket::disconnected,
                this, &HashcashServer::onConnectionDisconnected);
        connect(socket, &QTcpSocket::readyRead,
                this, &HashcashServer::onDataReceived);
        emit updateUiLog(QString("[SERVER] New connection from %1:%2")
                         .arg(socket->peerAddress().toString())
                         .arg(socket->peerPort()));
    }
}

void HashcashServer::onConnectionDisconnected()
{
    QTcpSocket *socket = qobject_cast<QTcpSocket *>(sender());
    if (!socket)
        return;
    msocket_.erase(std::remove(msocket_.begin(), msocket_.end(), socket), msocket_.end());
    buffers_.remove(socket);
    emit updateUiLog(QString("[SERVER] Connection from %1:%2 closed.")
                     .arg(socket->peerAddress().toString())
                     .arg(socket->peerPort()));
    socket->deleteLater();
}

void HashcashServer::onDataReceived()
{
    QTcpSocket *socket = qobject_cast<QTcpSocket *>(sender());
    if (!socket)
        return;

    QByteArray &buffer = buffers_[socket];
    buffer += socket->readAll();

    int newline = -1;
    while ((newline = buffer.indexOf('\n')) >= 0) {
        const QByteArray line = buffer.left(newline).trimmed();
        buffer.remove(0, newline + 1);
        if (line.isEmpty())
            continue;

        const int sep = line.lastIndexOf('|');
        QString verdict;
        if (sep < 0) {
            verdict = "REJECT";
        } else {
            const QString token = QString::fromUtf8(line.left(sep));
            const int bits = QString::fromUtf8(line.mid(sep + 1)).toInt();
            verdict = (bits > 0 && HashcashMinter::verify(token, bits)) ? "ACCEPT" : "REJECT";
        }

        emit updateUiLog(QString("[SERVER] verify token -> %1 (%2)")
                         .arg(verdict, QString::fromUtf8(line)));
        socket->write(verdict.toUtf8() + '\n');
        socket->flush();
    }
}
