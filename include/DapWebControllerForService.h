#pragma once

#include "DapWebControll.h"
#ifdef Q_OS_ANDROID
#include "DapRpcTCPServer.h"
typedef class DapRpcTCPServer DapUiService;
#else
#include "DapRpcLocalServer.h"
typedef class DapRpcLocalServer DapUiService;
#endif

class DapWebControllerForService : public DapWebControll
{
    Q_OBJECT

public:
    explicit DapWebControllerForService(QObject *parent = nullptr);
    void setCommandList(QList<DapRpcService *> *commanList);
    void initConnectToServise(const QList<DapRpcService*>* services);

protected slots:
    void clientRequest(QString req, int clientIndex) override;

private slots:
    void respondFromServise(const QVariant& result);

private:
    void sendSignalToService(const QString &commandName, const QVariant& args);

    bool isValidValue(const QString& value, const int idUser);
private:
    QList<DapRpcService*>* m_servicePool = nullptr;

    QVector<QString> m_commandListWithoutId = {"GetVersions"};

    QMap<QString, QString> m_serviceSignals = {{"GetNetworks", "DapGetListNetworksCommand"}
                                               , {"GetWallets", "DapGetListWalletsCommand"}
                                               , {"GetVersions", "DapVersionController"}
                                               , {"GetDataWallet", "DapGetWalletInfoCommand"}
                                               , {"GetTransactions", "DapTransactionListCommand"}
                                               , {"GetMempoolList", "DapMempoolListCommand"}
                                               , {"GetFee", "DapGetFeeCommand"}
                                               , {"GetNetId", "DapNetIdCommand"}
                                               , {"CondTxCreate", "DapTXCondCreateCommand"}
                                               , {"SendTransaction", "DapCreateTransactionCommand"}
                                               , {"GetLedgerTxHash", "DapLedgerTxHashCommand"}
                                               , {"CreateCertificate", "DapCertificateManagerCommands"}
                                               , {"CreateOrder", "DapCreateVPNOrder"}
                                               , {"GetMempoolTxHash", "MempoolCheckCommand"}
                                               , {"GetOrdersList", "DapGetListOrdersCommand"}
                                               , {"GetCertificates", "DapCertificateManagerCommands"}
                                               , {"StakeLockHold", "DapStakeLockHoldCommand"}
                                               , {"GetListKeys", "DapGetListKeysCommand"}
                                               , {"NodeDump", "DapNodeDumpCommand"}
                                               , {"NodeList", "DapNodeListCommand"}
                                               , {"GetNodeIP", "DapGetNodeIPCommand"}
                                               , {"GetNodeStatus", "DapGetNodeStatus"}
                                               , {"StakeLockTake", "DapStakeLockTakeCommand"}
                                               , {"TxCreateJson", "DapCreateJsonTransactionCommand"}
                                               , {"GetNodeNetState", "DapGetNetworksStateCommand"}
                                               , {"NodeAdd", "DapAddNodeCommand"}
                                               , {"GetServiceLimits", "DapGetServiceLimitsCommand"}
                                               , {"VotingCreate", "DapVoitingCreateCommand"}
                                               , {"VotingVote", "DapVoitingVoteCommand"}
                                               , {"VotingList", "DapVoitingListCommand"}
                                               , {"VotingDump", "DapVoitingDumpCommand"}
                                               , {"RemoveItemQueue", "DapRemoveTransactionsQueueCommand"}
                                               , {"GetQueueHash", "DapTransactionsInfoQueueCommand"}
                                               , {"DexOrderPurchase", "DapXchangeOrderPurchase"}
                                               , {"GetDexOrderList", "DapGetXchangeOrdersList"}
                                               , {"GetDexPairs", "DapGetXchangeTokenPair"}
                                               , {"GetDexPairRate", "DapGetXchangeTokenPriceAverage"}
                                               , {"CreateOrderStaker", "DapOrderCreateStakerCommand"}
                                               , {"CreateOrderValidator", "DapCreateOrderValidatorCommand"}
                                               };

    QSet<QString> m_listCommand = {"DapGetListNetworksCommand"
                                    , "DapGetListWalletsCommand"
                                    , "DapVersionController"
                                    , "DapGetWalletInfoCommand"
                                    , "DapTransactionListCommand"
                                    , "DapMempoolListCommand"
                                    , "DapTXCondCreateCommand"
                                    , "DapLedgerTxHashCommand"
                                    , "DapCertificateManagerCommands"
                                    , "DapGetFeeCommand"
                                    , "DapNetIdCommand"
                                    , "DapCreateTransactionCommand"
                                    , "DapCreateVPNOrder"
                                    , "MempoolCheckCommand"
                                    , "DapGetListOrdersCommand"
                                    , "DapStakeLockHoldCommand"
                                    , "DapGetListKeysCommand"
                                    , "DapNodeDumpCommand"
                                    , "DapNodeListCommand"
                                    , "DapGetNodeIPCommand"
                                    , "DapGetNodeStatus"
                                    , "DapStakeLockTakeCommand"
                                    , "DapCreateJsonTransactionCommand"
                                    , "DapGetNetworksStateCommand"
                                    , "DapAddNodeCommand"
                                    , "DapGetServiceLimitsCommand"
                                    , "DapVoitingCreateCommand"
                                    , "DapVoitingVoteCommand"
                                    , "DapVoitingListCommand"
                                    , "DapVoitingDumpCommand"
                                    , "DapRemoveTransactionsQueueCommand"
                                    , "DapTransactionsInfoQueueCommand"
                                    , "DapXchangeOrderPurchase"
                                    , "DapGetXchangeOrdersList"
                                    , "DapGetXchangeTokenPair"
                                    , "DapGetXchangeTokenPriceAverage"
                                    , "DapOrderCreateStakerCommand"
                                    , "DapCreateOrderValidatorCommand"
                                    };

    const QString RESULT_KEY = "result";
    const QString WEB3_KEY = "web3";
    const QString ERROR_KEY = "error";
};
