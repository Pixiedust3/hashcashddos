#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QProgressBar>
#include <QTextBrowser>

#include "Tcpserver.h"
#include "hashcash.h"

class QTcpSocket;

QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

private:
    Ui::MainWindow *ui;
    QTextBrowser *statusLog;
    QProgressBar *progress;
    QTextBrowser *resultView;
    HashcashMinter *minter;
    HashcashServer *server;
    QTcpSocket *clientSocket;
    int multiRemaining;
    int multiTotal;
    quint64 elapsedTimerStart;
    int currentBits;
    quint64 attemptCount;
    QList<quint64> multiAttempts;
    QList<qint64> multiTimes;
    QString foundToken;
    quint64 foundNonce;
    quint64 foundAttempts;
    qint64 foundElapsed;

    QString readResource() const;
    int readBits() const;
    void appendStatus(const QString &line);
    void setMiningButtonsEnabled(bool enabled);
    void resetProgress(int bits);
    void sendTokenToServer(const QString &token);
    void renderRunResult(const QString &verdict);
    void finishRun();
    void cancelInFlight();

private slots:
    void onStartServerButtonClicked();
    void onSingleRequestClicked();
    void onMultipleRequestsClicked();
    void onAttemptMined(const HashcashAttempt &attempt);
    void onTokenFound(const QString &token, quint64 nonce, int attempts);
    void onMiningFinished(bool found);
    void onServerLog(const QString &message);
    void onServerReply();
    void onSocketError();
};
#endif // MAINWINDOW_H
