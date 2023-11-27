#ifndef DAPWEBCONTROLL_H
#define DAPWEBCONTROLL_H

#include <QObject>
#include <QRandomGenerator>
#include <QMetaEnum>
#include <QMetaObject>
#include <QUrlQuery>
#include <QMutex>

#include <dap_hash.h>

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
        GetVersions,
        NodeAdd,
        GetNodeIP,
        NodeDump,
        GetNodeNetState,
        GetFee,
        GetListKeys,
        GetNetId,
        GetServiceLimits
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

    QMutex blockListMutex;
    QStringList blockWebList;
    bool isBlocked(QString site);  

signals:
    void signalConnectRequest(QString site, int index);

public slots:
    void rcvAccept(bool accept, int index);
    void parseBlockList(QString str);

    void rcvFrontendConnectStatus(bool status);
    void rcvNodeStatus(QVariant);

};

#endif // DAPWEBCONTROLL_H
