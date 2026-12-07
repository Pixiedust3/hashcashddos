#include "hashcash.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QTimer>

HashcashMinter::HashcashMinter(QObject *parent)
    : QObject(parent)
    , bits_(0)
    , nonce_(0)
    , attempts_(0)
    , running_(false)
{
    qRegisterMetaType<HashcashAttempt>("HashcashAttempt");
}

QString HashcashMinter::challenge(const QString &resource, const QString &timestamp)
{
    return QString("%1:%2").arg(resource, timestamp);
}

QString HashcashMinter::hashHex(const QString &data)
{
    return QString::fromLatin1(
        QCryptographicHash::hash(data.toUtf8(), QCryptographicHash::Sha256).toHex());
}

int HashcashMinter::leadingZeroBits(const QString &hashHexValue)
{
    int bits = 0;
    for (const QChar c : hashHexValue) {
        int v = QString(c).toInt(nullptr, 16);
        if (v == 0) {
            bits += 4;
            continue;
        }
        for (int i = 3; i >= 0; --i) {
            if (v & (1 << i))
                return bits;
            ++bits;
        }
        return bits;
    }
    return bits;
}

bool HashcashMinter::verify(const QString &token, int bits)
{
    const int sep = token.lastIndexOf(':');
    if (sep < 0)
        return false;
    const QString stamped = token.left(sep);
    const QString hash = hashHex(token);
    return leadingZeroBits(hash) >= bits && !stamped.isEmpty();
}

void HashcashMinter::start(const QString &resource, int bits)
{
    if (running_)
        return;
    resource_ = resource;
    bits_ = qBound(1, bits, 32);
    nonce_ = 0;
    attempts_ = 0;
    running_ = true;
    challenge_ = challenge(resource_, QDateTime::currentDateTimeUtc().toString(Qt::ISODate));
    QTimer::singleShot(0, this, &HashcashMinter::mineChunk);
}

void HashcashMinter::stop()
{
    if (!running_)
        return;
    running_ = false;
    emit finished(false);
}

void HashcashMinter::mineChunk()
{
    if (!running_)
        return;

    constexpr int chunkSize = 5000;
    for (int i = 0; i < chunkSize; ++i) {
        const QString data = QString("%1:%2").arg(challenge_).arg(nonce_);
        const QString hash = hashHex(data);
        const int zeros = leadingZeroBits(hash);
        ++attempts_;

        HashcashAttempt attempt{nonce_, hash, zeros};
        emit attemptMined(attempt);

        if (zeros >= bits_) {
            running_ = false;
            const QString token = QString("%1:%2").arg(challenge_).arg(nonce_);
            emit tokenFound(token, nonce_, attempts_);
            emit finished(true);
            return;
        }
        ++nonce_;
    }

    QTimer::singleShot(0, this, &HashcashMinter::mineChunk);
}
