#pragma once
#ifdef __arm64__
#include <arm_acle.h>
#endif
#include <QtCore>
#include <functional>

struct Drive {
    QString id, name, path;
    qint64 size;
    quint64 registry;
    QString label() const;
};
struct Options {
    bool tpm=false, secureBoot=false, ram=false;
    bool offline=false, local=false, privacy=false, requiredOnly=false, noAds=false;
    QStringList names() const;
};
using Report = std::function<void(QString,int)>;
QList<Drive> drives();
void createMedia(QString iso, const Drive *target, Report report,
                 std::function<bool(QString)> confirm, Options options={});
void testCopy();
