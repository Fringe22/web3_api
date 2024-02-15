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

    // for tx_history
    struct HistoryData
    {
        HistoryData() = default;
        HistoryData(const QString& status, const QString& value, const QString& token, const QString& direction, const QString& address)
            : status(status), value(value), token(token), direction(direction), address(address)
        {}
        QString status = "";
        QString value = "";
        QString token = "";
        QString direction = "";
        QString address = "";
    };

    enum typeHistoryData
    {
        STATE_LOCK = 0,
        VALIDATOR,
        NET,
        EMISSION,
        NULL_ADDR,
        SOME_SERVICE_PAY,
        BASE,
        REWARD,
        FEE_REWARD
    };
    // for tx_history - end
public:
    explicit DapCommandController(QString nodeStatus, QObject * parent = nullptr);

    QString send_cmd(QString cmd);

    QJsonDocument getWallets();
    QJsonDocument getNetworks();
    QJsonDocument getDataWallets(QString walletName);
    QJsonDocument sendTransaction(QString walletName, QString to, QString value, QString tokenName, QString net);
    QJsonDocument getTransactions(QString addr, QString net);
    QJsonDocument sendJsonTransaction(QStringList jsonCommand);
    QJsonDocument getLedgetTxHash(QString hash, QString net);
    QJsonDocument getLedgetTxListAll(QString net);
    QJsonDocument getMempoolList(QString net, QString addr, QString chain);

    QJsonDocument getMempoolTxHash(QString net, QString hash);
    QJsonDocument createCondTx(QString net, QString tokenName, QString walletName, QString cert, QString value, QString unit, QString srv_uid);
    QJsonDocument getNodeStatus();
    QJsonDocument getVersions();

    QJsonDocument getCertificates(QString categoryCert);
    QJsonDocument createCertificate(QString type, QString name, QString categoryCert);

    QJsonDocument stakeLockTake(QString walletName, QString net, QString hash);
    QJsonDocument stakeLockHold(QString tokenName, QString walletName,  QString time_staking,  QString net, QString coins, QString reinvest, QString baseFlag);

    QJsonDocument getOrdersList(QString net, QString direction, QString srv_uid, QString unit, QString tokenName, QString price_min, QString price_max);
    QJsonDocument createOrder(const QString &net, const QString &direction, const QString &srv_uid, const QString &value, const QString &unit, const QString &tokenName,
                              const QString &addr, const QString &hashTx, const QString &expires, const QString &certName,
                              const QString &ext, const QString &region, const QString &continent, const QString &units);

    QJsonDocument nodeAdd(const QString &net, const QString &nodeAddr, const QString &ip, const QString &port);
    QJsonDocument getNodeIP(QString net, QString nodeAddr, QString jsonArray);
    QJsonDocument nodeDump(QString net);
    QJsonDocument getNodeNetState(QString net);

    QJsonDocument getFee(QString net);
    QJsonDocument getListKeys(QString net);
    QJsonDocument getNetId(QString net);
    QJsonDocument getServiceLimits(const QString& net, const QString& pr_hash, const QString& cl_hash, const QString& srv_uid);


    QJsonDocument processingResult(QString status, QString errorMsg, QJsonObject data);
    QJsonDocument processingResult(QString status, QString errorMsg, QJsonArray data);
    QJsonDocument processingResult(QString status, QString errorMsg, QString data);
    QJsonDocument processingResult(QString status, QString errorMsg);

public:
    QString s_pathJsonCmd;
    QString s_nodeStatus;

private:
    const QString BACKUP = "Backup";
    const QString REGULAR_WALLET_ACTIVE = R"(^Wallet: (\S+)( \((\S+)\))?)";  

};

class DapCertificateTypes
{
    Q_GADGET
public:
    //certificate type access
    enum AccessKeyType{
        Public = 0,
        PublicAndPrivate = 1, // this type is called "Private" !!!
        Both = 2, // used only for filtering !!!
        Error = -1
    };
    Q_ENUM(AccessKeyType);

    //certificate location dir
    enum DirType{
        DefaultDir = 0,
        ShareDir
    };
    Q_ENUM(DirType);


public:
    explicit DapCertificateTypes() {  }
    AccessKeyType getAccessKeyType(const QString &certFile);
    QJsonObject getSimpleCertificateInfo(const QFileInfo &info, const DapCertificateTypes::DirType& dirType);
};

#endif // DAPCOMMANDCONTROLLER_H
