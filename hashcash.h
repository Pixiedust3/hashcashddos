#ifndef HASHCASH_H
#define HASHCASH_H

#include <QObject>
#include <QString>

struct HashcashAttempt {
    quint64 nonce;
    QString hashHex;
    int leadingZeroBits;
};

Q_DECLARE_METATYPE(HashcashAttempt)

class HashcashMinter : public QObject {
    Q_OBJECT

public:
    explicit HashcashMinter(QObject *parent = nullptr);

    static QString challenge(const QString &resource, const QString &timestamp);
    static QString hashHex(const QString &data);
    static int leadingZeroBits(const QString &hashHex);
    static bool verify(const QString &token, int bits);

public slots:
    void start(const QString &resource, int bits);
    void stop();

signals:
    void attemptMined(const HashcashAttempt &attempt);
    void tokenFound(const QString &token, quint64 nonce, int attempts);
    void finished(bool found);

private slots:
    void mineChunk();

private:
    QString resource_;
    QString challenge_;
    int bits_;
    quint64 nonce_;
    int attempts_;
    bool running_;
};

#endif // HASHCASH_H
