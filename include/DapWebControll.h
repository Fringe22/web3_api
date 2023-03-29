#ifndef DAPWEBCONTROLL_H
#define DAPWEBCONTROLL_H

#include <QObject>
#include <QProcess>
#include <QRegularExpression>
#include <QJsonArray>
#include <QDateTime>

#include <QTextStream>
#include <QString>
#include <QRandomGenerator>
#include <dap_hash.h>
#include <QFile>

#include <QMetaEnum>
#include <QMetaObject>

#include "DapWebServerController.h"
#include "DapCommandController.h"

class DapWebControll : public QObject
{
    Q_OBJECT
    Q_ENUMS(Commands)
    QMetaObject MetaObject;
    QMetaEnum MetaEnum;

public:
    explicit DapWebControll(QObject *parent = nullptr);

    enum Commands{
        Connect,
        GetNetworks,
        GetWallets,
        GetDataWallet,
        SendTransaction,
        GetTransactions,
        TxCreateJson,
        GetLedgerTxHash,
        GetLedgerTxListAll,
        GetCertificates,
        CreateCertificate,
        StakeLockTake,
        StakeLockHold,
        GetMempoolList,
        GetMempoolTxHash,
        CondTxCreate,
        GetOrdersList,
        CreateOrder,
        GetNodeStatus,
        GetVersions
    };

private slots:
  void clientRequest(QString req, int clientIndex);

private:
    QString getRandomString();
    QString getNewId();

private:

    bool s_connectFrontendStatus;
    QString s_nodeStatus;

    QStringList s_id;

    DapWebServerController * _tcpServer;
    DapCommandController * _cmdController;

signals:
    void signalConnectRequest(QString site, int index);

public slots:
    void rcvAccept(bool accept, int index);

    void rcvFrontendConnectStatus(bool status) {s_connectFrontendStatus = status; if(!status) s_id.clear();};
    void rcvNodeStatus(QVariant);

};

#endif // DAPWEBCONTROLL_H
