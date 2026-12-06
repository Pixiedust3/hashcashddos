#ifndef TCPSERVER_H
#define TCPSERVER_H
#include <QHash>
#include <QObject>
#include <QTcpServer>
#include <QTcpSocket>
#include <vector>

class HashcashServer : public QObject {
    Q_OBJECT

public:
    explicit HashcashServer(QObject *parent = nullptr);
    ~HashcashServer();
    bool startListening(quint16 port);
    bool stopListening();
    bool hasPendingConnections() const;
    bool isListening() const;

signals:
    void updateUiLog(const QString &message);

private slots:
    void onNewConnection();
    void onConnectionDisconnected();
    void onDataReceived();

private:
    QTcpServer *mserver_;
    std::vector<QTcpSocket *> msocket_;
    QHash<QTcpSocket *, QByteArray> buffers_;
};

#endif // TCPSERVER_H
