#include "hashcash.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QTimer>

HashcashMinter::HashcashMinter(QObject *parent)
    : QObject(parent)
    , bits_(0)
    , nonce_(0)
    , attempts_(0)
    , bestZeros_(0)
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

int HashcashMinter::leadingZeroBits(const unsigned char *data, int size)
{
    int bits = 0;
    for (int i = 0; i < size; ++i) {
        const unsigned char byte = data[i];
        if (byte == 0) {
            bits += 8;
            continue;
        }
        for (int b = 7; b >= 0; --b) {
            if (byte & (1u << b))
                return bits;
            ++bits;
        }
    }
    return bits;
}

bool HashcashMinter::verify(const QString &token, int bits)
{
    if (bits <= 0 || token.lastIndexOf(':') <= 0)
        return false;
    const QByteArray raw =
        QCryptographicHash::hash(token.toUtf8(), QCryptographicHash::Sha256);
    return leadingZeroBits(reinterpret_cast<const unsigned char *>(raw.constData()),
                           raw.size()) >= bits;
}

void HashcashMinter::start(const QString &resource, int bits)
{
    if (running_)
        return;
    resource_ = resource;
    bits_ = qBound(1, bits, 32);
    nonce_ = 0;
    attempts_ = 0;
    bestZeros_ = 0;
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
    const QByteArray base = challenge_.toUtf8();

    for (int i = 0; i < chunkSize; ++i) {
        QByteArray data = base;
        data += ':';
        data += QByteArray::number(nonce_);

        const QByteArray raw =
            QCryptographicHash::hash(data, QCryptographicHash::Sha256);
        ++attempts_;
        const int zeros = leadingZeroBits(
            reinterpret_cast<const unsigned char *>(raw.constData()), raw.size());

        if (attempts_ <= 12 || attempts_ % 200 == 0 || zeros > bestZeros_) {
            if (zeros > bestZeros_)
                bestZeros_ = zeros;
            emit attemptMined(HashcashAttempt{nonce_,
                                              QString::fromLatin1(raw.toHex()),
                                              zeros,
                                              attempts_});
        }

        if (zeros >= bits_) {
            running_ = false;
            emit tokenFound(challenge_ + ":" + QString::number(nonce_), nonce_, attempts_);
            emit finished(true);
            return;
        }
        ++nonce_;
    }

    QTimer::singleShot(0, this, &HashcashMinter::mineChunk);
}
