#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QProgressBar>
#include <QTextBrowser>

#include "Tcpserver.h"
#include "hashcash.h"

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
    int multiRemaining;
    int multiTotal;
    quint64 elapsedTimerStart;
    int currentBits;
    quint64 attemptCount;
    int lastZeroBits;
    QList<quint64> multiAttempts;
    QList<qint64> multiTimes;
    bool loggingEnabled;

    QString readResource() const;
    int readBits() const;
    void appendStatus(const QString &line);
    void setMiningButtonsEnabled(bool enabled);
    void resetProgress(int bits);

private slots:
    void onStartServerButtonClicked();
    void onSingleRequestClicked();
    void onMultipleRequestsClicked();
    void onAttemptMined(const HashcashAttempt &attempt);
    void onTokenFound(const QString &token, quint64 nonce, int attempts);
    void onMiningFinished(bool found);
    void onServerLog(const QString &message);
};
#endif // MAINWINDOW_H
