#include "mainwindow.h"
#include "./ui_mainwindow.h"

#include <QDateTime>
#include <QPushButton>
#include <QTimer>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
    , multiRemaining(0)
    , multiTotal(0)
    , elapsedTimerStart(0)
    , currentBits(0)
    , attemptCount(0)
    , lastZeroBits(-1)
    , loggingEnabled(true)
{
    ui->setupUi(this);

    statusLog = new QTextBrowser(ui->frame_5);
    statusLog->setGeometry(10, 33, 421, 92);
    statusLog->setStyleSheet("background-color: #1F2120; color: #d4d4d4;");

    progress = new QProgressBar(ui->frame_5);
    progress->setGeometry(10, 130, 421, 30);
    progress->setStyleSheet("background-color: #1F2120; color: #d4d4d4; border: 1px solid #444;");
    progress->setRange(0, 20);
    progress->setValue(0);
    progress->setFormat("leading zeros: %v / %m bits");

    resultView = new QTextBrowser(ui->frame_6);
    resultView->setGeometry(10, 33, 421, 287);
    resultView->setStyleSheet("background-color: #1F2120; color: #d4d4d4;");

    ui->textBrowser->setReadOnly(false);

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

    appendStatus("[GUI] Ready. Set request name and difficulty, then start.");
}

MainWindow::~MainWindow()
{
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
        return 20;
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
    lastZeroBits = -1;
    progress->setRange(0, bits);
    progress->setValue(0);
    progress->setFormat("leading zeros: %v / %m bits");
}

void MainWindow::onStartServerButtonClicked()
{
    if (server->isListening()) {
        appendStatus("[SERVER] Already listening.");
        return;
    }
    if (server->startListening(9999))
        appendStatus("[GUI] Server up. Verification runs against the local demo.");
}

void MainWindow::onSingleRequestClicked()
{
    multiTotal = 0;
    multiRemaining = 0;
    attemptCount = 0;
    const int bits = readBits();
    resetProgress(bits);
    resultView->clear();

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
    multiTotal = 5;
    multiRemaining = 5;
    multiAttempts.clear();
    multiTimes.clear();
    resultView->clear();
    resultView->append(QString("<b>[MULTI] Running %1 minted requests</b>").arg(multiTotal));

    const int bits = readBits();
    resetProgress(bits);

    appendStatus("--------------------------------------------------");
    appendStatus(QString("[MULTI] %1 requests, target=%2 bits each")
                 .arg(multiTotal).arg(bits));

    setMiningButtonsEnabled(false);
    attemptCount = 0;
    elapsedTimerStart = QDateTime::currentMSecsSinceEpoch();
    minter->start(readResource(), bits);
}

void MainWindow::onAttemptMined(const HashcashAttempt &attempt)
{
    ++attemptCount;
    if (progress->value() != attempt.leadingZeroBits) {
        progress->setValue(qMin(attempt.leadingZeroBits, currentBits));
        lastZeroBits = attempt.leadingZeroBits;
    }
    if (!loggingEnabled)
        return;
    if (attemptCount <= 12 || attemptCount % 200 == 0
        || attempt.leadingZeroBits >= currentBits - 3) {
        appendStatus(QString("[ATTEMPT] nonce=%1  hash=%2  zeros=%3")
                     .arg(attempt.nonce)
                     .arg(attempt.hashHex)
                     .arg(attempt.leadingZeroBits));
    }
}

void MainWindow::onTokenFound(const QString &token, quint64 nonce, int attempts)
{
    const qint64 elapsed = QDateTime::currentMSecsSinceEpoch() - elapsedTimerStart;
    const QString hash = HashcashMinter::hashHex(token);
    const bool passed = HashcashMinter::verify(token, currentBits);

    appendStatus(QString("[FOUND] nonce=%1 after %2 attempts in %3 ms")
                 .arg(nonce).arg(attempts).arg(elapsed));
    appendStatus(QString("[TOKEN] %1").arg(token));
    appendStatus(QString("[HASH]  %1").arg(hash));
    appendStatus(QString("[VERIFY] server re-hashes token -> %1")
                     .arg(passed ? "PASS" : "FAIL"));

    if (multiTotal > 0) {
        multiAttempts.append(attempts);
        multiTimes.append(elapsed);
        resultView->append(QString("run %1: nonce=%2 attempts=%3 time=%4 ms -> <b style='color:#7ed957'>%5</b>")
                           .arg(multiTotal - multiRemaining + 1)
                           .arg(nonce)
                           .arg(attempts)
                           .arg(elapsed)
                           .arg(passed ? "ACCEPTED" : "REJECTED"));
    } else {
        resultView->append(QString("<b>Token</b><br>%1<br><br>").arg(token));
        resultView->append(QString("<b>SHA-256</b><br>%1<br><br>").arg(hash));
        resultView->append(QString("<b>Difficulty</b> %1 leading zero bits required<br>").arg(currentBits));
        resultView->append(QString("<b>Nonce</b> %1 &nbsp; <b>Attempts</b> %2 &nbsp; <b>Time</b> %3 ms<br><br>")
                           .arg(nonce).arg(attempts).arg(elapsed));
        resultView->append(passed
                               ? "<b style='color:#7ed957;font-size:14pt'>VERIFY: PASS - request ACCEPTED</b>"
                               : "<b style='color:#ff5c5c;font-size:14pt'>VERIFY: FAIL - request REJECTED</b>");
    }
}

void MainWindow::onMiningFinished(bool found)
{
    if (!found) {
        appendStatus("[CLIENT] Mining stopped without a solution.");
    }

    if (multiTotal > 0) {
        --multiRemaining;
        if (multiRemaining > 0) {
            attemptCount = 0;
            elapsedTimerStart = QDateTime::currentMSecsSinceEpoch();
            QTimer::singleShot(100, this, [this]() {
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
        resultView->append(QString("avg attempts per token: %1 &nbsp; avg time: %2 ms")
                           .arg(totalAttempts / qMax<size_t>(1, multiTimes.size()))
                           .arg(totalTime / qMax<size_t>(1, multiTimes.size())));
        appendStatus(QString("[MULTI] complete: %1/%2 accepted")
                     .arg(multiTimes.size()).arg(multiTotal));
        multiTotal = 0;
    }

    setMiningButtonsEnabled(true);
}

void MainWindow::onServerLog(const QString &message)
{
    appendStatus(message);
}
