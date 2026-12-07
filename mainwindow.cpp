#include "mainwindow.h"
#include "./ui_mainwindow.h"

#include <QDateTime>
#include <QHostAddress>
#include <QPushButton>
#include <QTcpSocket>
#include <QTimer>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
    , clientSocket(nullptr)
    , multiRemaining(0)
    , multiTotal(0)
    , elapsedTimerStart(0)
    , currentBits(0)
    , foundNonce(0)
    , foundAttempts(0)
    , foundElapsed(0)
{
    ui->setupUi(this);

    statusLog = new QTextBrowser(ui->frame_5);
    statusLog->setGeometry(10, 33, 421, 92);
    statusLog->setStyleSheet("background-color: #1F2120; color: #d4d4d4;");

    progress = new QProgressBar(ui->frame_5);
    progress->setGeometry(10, 130, 421, 30);
    progress->setStyleSheet("background-color: #1F2120; color: #d4d4d4; border: 1px solid #444;");
    progress->setRange(0, 16);
    progress->setValue(0);
    progress->setFormat("leading zeros: %v / %m bits");

    resultView = new QTextBrowser(ui->frame_6);
    resultView->setGeometry(10, 33, 421, 287);
    resultView->setStyleSheet("background-color: #1F2120; color: #d4d4d4;");

    ui->textBrowser->setPlainText("example.com/register");
    ui->textBrowser->setReadOnly(false);
    ui->textEdit->setPlainText("16");

    minter = new HashcashMinter(this);
    server = new HashcashServer(this);

    connect(minter, &HashcashMinter::attemptMined,
            this, &MainWindow::onAttemptMined);
    connect(minter, &HashcashMinter::tokenFound,
            this, &MainWindow::onTokenFound);
    connect(minter, &HashcashMinter::finished,
            this, &MainWindow::onMiningFinished);
    connect(server, &HashcashServer::updateUiLog,
            this, &MainWindow::onServerLog);

    connect(ui->pushButton_3, &QPushButton::clicked,
            this, &MainWindow::onStartServerButtonClicked);
    connect(ui->pushButton, &QPushButton::clicked,
            this, &MainWindow::onSingleRequestClicked);
    connect(ui->pushButton_2, &QPushButton::clicked,
            this, &MainWindow::onMultipleRequestsClicked);

    appendStatus("[GUI] Ready. Start the server, then send requests.");
}

MainWindow::~MainWindow()
{
    server->disconnect(this);
    minter->disconnect(this);
    delete ui;
}

QString MainWindow::readResource() const
{
    const QString text = ui->textBrowser->toPlainText().trimmed();
    return text.isEmpty() ? QStringLiteral("example.com/register") : text;
}

int MainWindow::readBits() const
{
    bool ok = false;
    const int bits = ui->textEdit->toPlainText().trimmed().toInt(&ok);
    if (!ok || bits < 1)
        return 16;
    return qBound(1, bits, 26);
}

void MainWindow::appendStatus(const QString &line)
{
    statusLog->append(line);
}

void MainWindow::setMiningButtonsEnabled(bool enabled)
{
    ui->pushButton->setEnabled(enabled);
    ui->pushButton_2->setEnabled(enabled);
}

void MainWindow::resetProgress(int bits)
{
    currentBits = bits;
    progress->setRange(0, bits);
    progress->setValue(0);
    progress->setFormat("leading zeros: %v / %m bits");
}

void MainWindow::onStartServerButtonClicked()
{
    if (server->isListening()) {
        server->stopListening();
        ui->pushButton_3->setText("Start Server");
        cancelInFlight();
        return;
    }
    if (server->startListening(9999)) {
        ui->pushButton_3->setText("Stop Server");
        appendStatus("[GUI] Server listening on 127.0.0.1:9999 - requests can be sent.");
    }
}

void MainWindow::cancelInFlight()
{
    const bool busy = clientSocket || !ui->pushButton->isEnabled();
    if (clientSocket) {
        clientSocket->disconnect(this);
        clientSocket->abort();
        clientSocket->deleteLater();
        clientSocket = nullptr;
    }
    multiTotal = 0;
    multiRemaining = 0;
    minter->stop();
    setMiningButtonsEnabled(true);
    if (busy)
        appendStatus("[GUI] ongoing request cancelled.");
}

void MainWindow::onSingleRequestClicked()
{
    if (!server->isListening()) {
        appendStatus("[CLIENT] request blocked: server not running - press Start Server first.");
        resultView->clear();
        resultView->append("<b style='color:#ff5c5c'>NOT SENT - server is not running</b><br><br>"
                           "Press <b>Start Server</b> before sending a request.");
        return;
    }

    multiTotal = 0;
    multiRemaining = 0;
    const int bits = readBits();
    resetProgress(bits);
    resultView->clear();
    resultView->append(QString("<b>[REQUEST]</b> %1").arg(readResource()));
    resultView->append(QString("<b>[STATUS]</b> minting token - difficulty %1 bits<br>").arg(bits));

    appendStatus("--------------------------------------------------");
    appendStatus(QString("[CHALLENGE] resource=\"%1\" target=%2 bits")
                 .arg(readResource()).arg(bits));
    appendStatus("[CLIENT] Minting hashcash token (SHA-256, nonce search)...");

    elapsedTimerStart = QDateTime::currentMSecsSinceEpoch();
    setMiningButtonsEnabled(false);
    minter->start(readResource(), bits);
}

void MainWindow::onMultipleRequestsClicked()
{
    if (!server->isListening()) {
        appendStatus("[CLIENT] request blocked: server not running - press Start Server first.");
        resultView->clear();
        resultView->append("<b style='color:#ff5c5c'>NOT SENT - server is not running</b><br><br>"
                           "Press <b>Start Server</b> before sending requests.");
        return;
    }

    multiTotal = 5;
    multiRemaining = 5;
    multiAttempts.clear();
    multiTimes.clear();
    resultView->clear();
    resultView->append(QString("<b>[MULTI] Running %1 minted requests at %2 bits</b>")
                       .arg(multiTotal).arg(readBits()));

    const int bits = readBits();
    resetProgress(bits);

    appendStatus("--------------------------------------------------");
    appendStatus(QString("[MULTI] %1 requests, target=%2 bits each")
                 .arg(multiTotal).arg(bits));

    setMiningButtonsEnabled(false);
    elapsedTimerStart = QDateTime::currentMSecsSinceEpoch();
    minter->start(readResource(), bits);
}

void MainWindow::onAttemptMined(const HashcashAttempt &attempt)
{
    progress->setValue(qMax(progress->value(),
                            qMin(attempt.leadingZeroBits, currentBits)));
    appendStatus(QString("[ATTEMPT] nonce=%1  hash=%2  zeros=%3  (attempt %4)")
                 .arg(attempt.nonce)
                 .arg(attempt.hashHex)
                 .arg(attempt.leadingZeroBits)
                 .arg(attempt.attempts));
}

void MainWindow::onTokenFound(const QString &token, quint64 nonce, quint64 attempts)
{
    foundToken = token;
    foundNonce = nonce;
    foundAttempts = attempts;
    foundElapsed = QDateTime::currentMSecsSinceEpoch() - elapsedTimerStart;

    const QString hash = HashcashMinter::hashHex(token);
    const bool localPass = HashcashMinter::verify(token, currentBits);

    appendStatus(QString("[FOUND] nonce=%1 after %2 attempts in %3 ms")
                 .arg(nonce).arg(attempts).arg(foundElapsed));
    appendStatus(QString("[TOKEN] %1").arg(token));
    appendStatus(QString("[HASH]  %1").arg(hash));
    appendStatus(QString("[VERIFY] local re-hash -> %1, sending token to server...")
                     .arg(localPass ? "PASS" : "FAIL"));

    if (multiTotal > 0) {
        multiAttempts.append(attempts);
        multiTimes.append(foundElapsed);
    }

    sendTokenToServer(token);
}

void MainWindow::sendTokenToServer(const QString &token)
{
    clientSocket = new QTcpSocket(this);
    QTcpSocket *sock = clientSocket;

    connect(sock, &QTcpSocket::connected, this, [this, sock]() {
        const QByteArray payload = QString("%1|%2\n").arg(foundToken).arg(currentBits).toUtf8();
        sock->write(payload);
        sock->flush();
        appendStatus(QString("[CLIENT] sent %1 bytes to 127.0.0.1:9999, awaiting verdict...")
                     .arg(payload.size()));
    });
    connect(sock, &QTcpSocket::readyRead, this, &MainWindow::onServerReply);
    connect(sock, &QTcpSocket::errorOccurred, this, &MainWindow::onSocketError);

    QTimer::singleShot(8000, this, [this, sock]() {
        if (clientSocket != sock)
            return;
        appendStatus("[CLIENT] timeout: no reply from server within 8s.");
        clientSocket = nullptr;
        sock->deleteLater();
        renderRunResult("TIMEOUT");
        finishRun();
    });

    appendStatus("[CLIENT] Connecting to 127.0.0.1:9999...");
    sock->connectToHost(QHostAddress::LocalHost, 9999);
}

void MainWindow::onServerReply()
{
    const QString verdict = QString::fromLatin1(clientSocket->readAll()).trimmed();
    if (verdict.isEmpty())
        return;

    appendStatus(QString("[VERIFY] server replied: %1").arg(verdict));
    clientSocket->disconnectFromHost();
    clientSocket->deleteLater();
    clientSocket = nullptr;

    renderRunResult(verdict);
    finishRun();
}

void MainWindow::onSocketError()
{
    if (!clientSocket)
        return;
    const QString error = clientSocket->errorString();
    appendStatus(QString("[CLIENT] connection failed: %1").arg(error));
    clientSocket->deleteLater();
    clientSocket = nullptr;
    renderRunResult(QString("ERROR: %1").arg(error));
    finishRun();
}

void MainWindow::renderRunResult(const QString &verdict)
{
    const bool accepted = (verdict == "ACCEPT");
    const bool failed = verdict.startsWith("ERROR") || verdict == "TIMEOUT";

    if (multiTotal > 0) {
        const QString color = accepted ? "#7ed957" : (failed ? "#ffb84d" : "#ff5c5c");
        resultView->append(QString("run %1: nonce=%2 attempts=%3 time=%4 ms -> "
                                   "<b style='color:%5'>%6</b>")
                           .arg(multiTotal - multiRemaining + 1)
                           .arg(foundNonce)
                           .arg(foundAttempts)
                           .arg(foundElapsed)
                           .arg(color)
                           .arg(failed ? verdict : (accepted ? "ACCEPTED" : "REJECTED")));
        return;
    }

    const QString hash = HashcashMinter::hashHex(foundToken);
    resultView->append(QString("<b>Token</b><br>%1<br><br>").arg(foundToken));
    resultView->append(QString("<b>SHA-256</b><br>%1<br><br>").arg(hash));
    resultView->append(QString("<b>Difficulty</b> %1 leading zero bits required<br>").arg(currentBits));
    resultView->append(QString("<b>Nonce</b> %1 &nbsp; <b>Attempts</b> %2 &nbsp; <b>Time</b> %3 ms<br><br>")
                       .arg(foundNonce).arg(foundAttempts).arg(foundElapsed));
    if (accepted)
        resultView->append("<b style='color:#7ed957;font-size:14pt'>SERVER: ACCEPT - request accepted</b>");
    else if (failed)
        resultView->append(QString("<b style='color:#ffb84d;font-size:14pt'>SERVER: %1</b>").arg(verdict));
    else
        resultView->append("<b style='color:#ff5c5c;font-size:14pt'>SERVER: REJECT - request rejected</b>");
}

void MainWindow::finishRun()
{
    if (multiTotal > 0) {
        --multiRemaining;
        if (multiRemaining > 0) {
            elapsedTimerStart = QDateTime::currentMSecsSinceEpoch();
            QTimer::singleShot(100, this, [this]() {
                if (multiRemaining <= 0)
                    return;
                if (!server->isListening()) {
                    multiTotal = 0;
                    multiRemaining = 0;
                    setMiningButtonsEnabled(true);
                    appendStatus("[GUI] multi run cancelled - server stopped.");
                    return;
                }
                minter->start(readResource(), currentBits);
            });
            return;
        }

        qint64 totalTime = 0;
        quint64 totalAttempts = 0;
        for (const qint64 t : multiTimes)
            totalTime += t;
        for (const quint64 a : multiAttempts)
            totalAttempts += a;

        resultView->append("<br><b>[SUMMARY]</b>");
        resultView->append(QString("runs: %1 &nbsp; total attempts: %2 &nbsp; total time: %3 ms")
                           .arg(multiTimes.size()).arg(totalAttempts).arg(totalTime));
        appendStatus(QString("[MULTI] complete: %1/%2 runs finished")
                     .arg(multiTimes.size()).arg(multiTotal));
        multiTotal = 0;
    }

    setMiningButtonsEnabled(true);
}

void MainWindow::onMiningFinished(bool found)
{
    if (!found) {
        appendStatus("[CLIENT] Mining stopped.");
        multiTotal = 0;
        multiRemaining = 0;
        setMiningButtonsEnabled(true);
    }
}

void MainWindow::onServerLog(const QString &message)
{
    appendStatus(message);
}
