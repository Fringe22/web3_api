#ifndef DAPCOMMANDCONTROLLER_H
#define DAPCOMMANDCONTROLLER_H

#include <QObject>
#include <QJsonObject>
#include <QJsonDocument>
#include <QJsonArray>
#include <QRegularExpression>
#include <QRegularExpressionMatch>
#include <QRegularExpressionMatchIterator>
#include <QFile>
#include <QFileInfo>
#include <QFileInfoList>
#include <QDir>
#include <QString>
#include <iostream>
#include <QProcess>
#include <QDebug>
#include <QDateTime>

#ifdef Q_OS_WIN
#include "registry.h"
#endif

#include "dap_cert.h"
#include "dap_cert_file.h"
#include "CellframeNodeConfig.h"
#include "dap_chain_common.h"

class DapCommandController : public QObject
{
    Q_OBJECT

public:
    explicit DapCommandController(QString nodeStatus, QObject * parent = nullptr);

    QString send_cmd(QString cmd);

    QJsonDocument processingResult(QString status, QString errorMsg, QJsonObject data);
    QJsonDocument processingResult(QString status, QString errorMsg, QJsonArray data);
    QJsonDocument processingResult(QString status, QString errorMsg, QString data);
    QJsonDocument processingResult(QString status, QString errorMsg);

    QString s_nodeStatus{""};

};

#endif // DAPCOMMANDCONTROLLER_H
