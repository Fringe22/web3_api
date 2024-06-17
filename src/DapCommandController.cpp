#include "DapCommandController.h"

#ifdef __ANDROID__
#include "qandroidfunctions.h"
#include "qandroidjnienvironment.h"
#include "qandroidjniobject.h"
#endif

DapCommandController::DapCommandController(QString nodeStatus, QObject *parent)
    : QObject{parent}
{
    s_nodeStatus = nodeStatus;

#if defined(Q_OS_LINUX) && !defined(Q_OS_ANDROID)
    s_pathJsonCmd =  QString("/opt/%1/data/").arg(DAP_BRAND_LO);
#elif defined(Q_OS_MACOS)
    s_pathJsonCmd =  QString("/Users/%1/Applications/Cellframe.app/Contents/Resources/var/data/").arg(getenv("USER"));
#elif defined (Q_OS_WIN)
    s_pathJsonCmd =  QString("%1/%2/data/").arg(regWGetUsrPath()).arg(DAP_BRAND);
#endif

}

DapCertificateTypes::AccessKeyType DapCertificateTypes::getAccessKeyType(const QString &certFilePath)
{
    dap_cert_t* certFile = dap_cert_file_load(qPrintable(certFilePath));
    if (certFile == nullptr){
        qCritical() << "file not open" << certFilePath;
        return DapCertificateTypes::Error;
        //WARNING нужна более продвинутая обработка ошибок, но по умолчанию вызов этой функции проиходит сразу после получение списка файлов
    }

    AccessKeyType result;

    int privateKeySize = certFile->enc_key->priv_key_data_size;
    int publicKeySize = certFile->enc_key->pub_key_data_size;

    if (privateKeySize == 0 && publicKeySize > 0)
        result =  DapCertificateTypes::Public;
    else
    if (privateKeySize > 0 && publicKeySize > 0)
        result =  DapCertificateTypes::PublicAndPrivate;
    else
        result = DapCertificateTypes::Error;

    dap_cert_delete(certFile);

    return result;
}

QJsonObject DapCertificateTypes::getSimpleCertificateInfo(const QFileInfo &info, const DapCertificateTypes::DirType& dirType)
{
    return QJsonObject({
                            { "fileName", info.fileName() }
                          , { "completeBaseName", info.completeBaseName() }
                          , { "filePath", info.filePath() }
                          , { "dirType", dirType }
                          , { "accessKeyType", getAccessKeyType(info.filePath()) }
                      });
}

QString DapCommandController::send_cmd(QString cmd)
{
#ifdef Q_OS_ANDROID

    QAndroidJniObject cmd_jni = QAndroidJniObject::fromString(cmd);
    jstring myJString = cmd_jni.object<jstring>();

    QAndroidJniObject nodeJniObj("com/CellframeWallet/Node");
    if (!nodeJniObj.isValid())
    {
        qWarning()<<QString("nodeJni not valid!");
        return QString();
    }

    QString res=  nodeJniObj.callObjectMethod("cliCommand",
                                            "(Landroid/content/Context;Ljava/lang/String;)Ljava/lang/String;",
                                            QtAndroid::androidContext().object(), myJString).toString();
    QAndroidJniEnvironment env;
    if (env->ExceptionCheck())
    {
    // Handle exception here.
        qDebug("*** JNI exception ***");
        env->ExceptionDescribe();
        env->ExceptionClear();
        return QString();
    }
    else
    {
        return res;
    }

#else
    QProcess process;
    process.start(cmd);

    if(process.waitForFinished(10000))
        return QString::fromLatin1(process.readAll());
    else{
        qWarning()<<QString("Timeout request: %1").arg(cmd);
        return QString();
    }
#endif

}

QJsonDocument DapCommandController::processingResult(QString status, QString errorMsg, QJsonObject data)
{
    QJsonObject obj;
    obj.insert("status", status);
    obj.insert("errorMsg", errorMsg);
    obj.insert("data", data);
    QJsonDocument doc(obj);
    return doc;
}

QJsonDocument DapCommandController::processingResult(QString status, QString errorMsg, QJsonArray data)
{
    QJsonObject obj;
    obj.insert("status", status);
    obj.insert("errorMsg", errorMsg);
    obj.insert("data", data);
    QJsonDocument doc(obj);
    return doc;
}

QJsonDocument DapCommandController::processingResult(QString status, QString errorMsg, QString data)
{
    QJsonObject obj;
    obj.insert("status", status);
    obj.insert("errorMsg", errorMsg);
    obj.insert("data", data);
    QJsonDocument doc(obj);
    return doc;
}

QJsonDocument DapCommandController::processingResult(QString status, QString errorMsg)
{
    QJsonObject obj;
    obj.insert("status", status);
    obj.insert("errorMsg", errorMsg);
    obj.insert("data", "");
    QJsonDocument doc(obj);
    return doc;
}

QJsonDocument DapCommandController::getWallets()
{
    QString command = QString("%1 wallet list")
            .arg(CLI_PATH);

    auto result = send_cmd(command);
    if(result.isEmpty())
    {
        return processingResult("bad", "", QString("Node is offline"));
    }
    auto list = result.split('\n');
    auto regularWallet = QRegularExpression(R"(Wallet: (\S+).dwallet)");
    auto regularStatus = QRegularExpression(R"(status: (.+))");
    QString walletName;
    QJsonDocument docResult;
    QJsonArray jsonArr;
    for(auto& str: list)
    {
        str = str.trimmed();
        if(str.isEmpty())
        {
            continue;
        }

        auto matchWalletName = regularWallet.match(str);
        if(matchWalletName.hasMatch())
        {
            walletName = matchWalletName.captured(1);
            continue;
        }
        if(!walletName.isEmpty())
        {
            auto matchStatus = regularStatus.match(str);
            if(matchStatus.hasMatch())
            {
                QString status = matchStatus.captured(1);
                if(status == "protected-incative")
                {
                    status = "non-Active";
                }
                else if(status == "protected-active")
                {
                    status = "Active";
                }
                else if(status == "unprotected")
                {
                    status = "";
                }
                else
                {
                    continue;
                }
                QJsonObject tmpObject;
                tmpObject.insert("name", walletName);
                tmpObject.insert("status", status);
                jsonArr.append(QJsonValue(std::move(tmpObject)));
            }
        }
    }
    docResult = processingResult("ok", "", jsonArr);
    return docResult;
}

QJsonDocument DapCommandController::getNetworks()
{
    QString command = QString("%1 net list")
            .arg(CLI_PATH);

    QString result = send_cmd(command);

    QJsonDocument docResult;
    QJsonArray jsonArr;
    QStringList list;

    if (!result.contains("Socket connection err") &&
        result.contains("networks:"))
    {
        auto list = result.split('\n');
        for(int i = 0; i < list.size(); i++)
        {
            if(list[i].contains("networks:"))
            {
                auto nets = list[i+1].split(',');
                for(auto net: nets)
                {
                    jsonArr.append(net.trimmed());
                }
            }
        }
        docResult = processingResult("ok", "", jsonArr);
    }
    else
    {
        qWarning() << "Net list ERROR! Result:" << result;
        docResult = processingResult("bad", "Can't parse result. " + result);
    }

    return docResult;
}

QJsonDocument DapCommandController::getDataWallets(QString walletName)
{
    auto docList = getNetworks();
    auto objNetList = docList.object();
    auto netArray = objNetList["data"].toArray();

    QStringList netlist;
    QJsonArray arrObj;


    for (const auto& netValue: netArray)
    {
        QString net = netValue.toString();

        QString command = QString("%1 wallet info -w %2 -net %3")
                .arg(CLI_PATH)
                .arg(walletName)
                .arg(net);

        QString result = send_cmd(command);

        auto list = result.split('\n');

        auto getValue = [](const QString& str) ->QString
        {
            auto value = str.trimmed().split(": ");
            if(value.size() != 2)
            {
                qWarning() << "The data output format has changed";
                return QString();
            }
            return value[1].trimmed();
        };

        QString walletName, address, networkName;
        QString coins, datoshi, token;
        QJsonArray arrJson;
        for(auto& str: list)
        {
            if(str.contains("wallet:"))
            {
                walletName = getValue(str);
            }
            else if(str.contains("addr:"))
            {
                address = getValue(str);
            }
            else if(str.contains("network:"))
            {
                networkName = getValue(str);
            }
            else
            {
                if(str.contains("coins:"))
                {
                    coins = getValue(str);
                }
                else if(str.contains("datoshi:"))
                {
                    datoshi = getValue(str);
                }
                else if(str.contains("token:"))
                {
                    token = getValue(str);
                }

                if(!token.isEmpty() && !coins.isEmpty() && !datoshi.isEmpty())
                {
                    auto data = QJsonObject({
                        qMakePair(QString("balance"),    QJsonValue(coins)),
                        qMakePair(QString("datoshi"),    QJsonValue(datoshi)),
                        qMakePair(QString("tokenName"),  QJsonValue(token)),
                    });
                    arrJson.push_back(data);

                    token.clear();
                    coins.clear();
                    datoshi.clear();
                }
            }
        }
        if(!token.isEmpty() || !coins.isEmpty() || !datoshi.isEmpty())
        {
            qWarning() << "There are problems when parsing tokens";
        }

        if(networkName.isEmpty() || address.isEmpty())
        {
            return processingResult("bad", result);
        }

        QJsonObject obj;
        obj.insert("network", networkName);
        obj.insert("address", address);
        obj.insert("tokens", arrJson);
        arrObj.push_back(obj);
    }
    return processingResult("ok", "", arrObj);
}

QJsonDocument DapCommandController::sendTransaction(QString walletName, QString to, QString value, QString tokenName, QString net)
{

    QJsonDocument docFee = getFee(net);
    QString fee = "50000000000000000";

    if(docFee.object()["status"].toString() == "ok")
        fee = docFee.object()["data"].toObject()[net].toObject()["validator_fee"].toObject()["median_fee_datoshi"].toString();

    QString txCommand = QString("%1 tx_create -net %2 -from_wallet %3 "
                                "-to_addr %4 -token %5 -value %6 -fee %7").arg(CLI_PATH);

    txCommand = txCommand.arg(net);
    txCommand = txCommand.arg(walletName);
    txCommand = txCommand.arg(to);
    txCommand = txCommand.arg(tokenName);
    txCommand = txCommand.arg(value);
    txCommand = txCommand.arg(fee);

    QString resultTx = send_cmd(txCommand);
    QJsonDocument docResult;

    if(!resultTx.isEmpty())
    {
        QJsonObject res;

        QRegExp rx("transfer=(\\w+)");
        rx.indexIn(resultTx, 0);

        if(rx.cap(1) == "Ok"){
            QRegExp rxHash("tx_hash = 0x(\\w+)");
            rxHash.indexIn(resultTx, 0);
            res.insert("transfer", rx.cap(1));
            res.insert("hash", rxHash.cap(1));
            docResult = processingResult("ok", "", res);
        }else{
            docResult = processingResult("bad", resultTx, res);
        }
    }else{
        docResult = processingResult("bad", "", QString("Node is offline"));
    }

    return docResult;
}

QJsonDocument DapCommandController::getTransactions(QString addr, QString net)
{
    QString txHistoryCommand = QString("%1 tx_history -net %2 -addr %3").arg(CLI_PATH);

    txHistoryCommand = txHistoryCommand.arg(net);
    txHistoryCommand = txHistoryCommand.arg(addr);

    QString result = send_cmd(txHistoryCommand);
//    result.replace("\t", "");

    QJsonDocument docResult;
    QJsonArray txHistory;
    QSet<QString> hashSet;

    const QRegularExpression REGULAR_HISTORY_BEGIN = QRegularExpression(R"(status: (\S+))");
    const QRegularExpression REGULAR_NETWORK = QRegularExpression(R"(Network: (\S+) \((\S+)\) (\S+) Addr: (\S+))");

    const QMap<QString, QString> TYPES_SERVICE_TRANSACTION = {{"DAP_CHAIN_TX_OUT_COND_SUBTYPE_SRV_STAKE_POS_DELEGATE", " Service stake pos delegate"}
                                                              ,{"DAP_CHAIN_TX_OUT_COND_SUBTYPE_SRV_XCHANGE", "Service exchange,"}
                                                              ,{"DAP_CHAIN_TX_OUT_COND_SUBTYPE_SRV_PAY", "Service pay"}};
    const QString REWARD_HISTORY = "reward";
    const QRegularExpression REGULAR_WALLET_ADDRESS = QRegularExpression(R"([a-zA-Z0-9]{64})");
    const QString TYPE_M_TRANSACTION = "DAP_CHAIN_TX_OUT_COND_SUBTYPE_SRV_STAKE_LOCK";
    const QString TYPE_COMMISSION = "DAP_CHAIN_TX_OUT_COND_SUBTYPE_FEE";

    const QString DATA_KEY = "date";                    // - date transaction
    const QString DATE_TO_SECS_KEY = "date_to_secs";    // - time transaction
    const QString TX_HASH_KEY = "tx_hash";
    const QString TX_STATUS_KEY = "tx_status";
    const QString STATUS_KEY = "status";
    const QString NETWORK_KEY = "network";
    const QString WALLET_NAME_KEY = "wallet_name";
    const QString ATOM_KEY = "atom";
    const QString FEE_KEY = "fee";                      // - - commission validator
    const QString FEE_NET_KEY = "fee_net";              // - commission for network
    const QString FEE_TOKEN_KEY = "fee_token";          // - token type for fee
    const QString M_VALUE_KEY = "m_value";
    const QString M_TOKEN = "m_token";
    const QString DIRECTION_KEY = "direction";
    const QString VALUE_KEY = "value";                  // - main value
    const QString TOKEN_KEY = "token";                  // - - token type
    const QString ADDRESS_KEY = "address";
    const QString M_DIRECTION_KEY = "m_direction";

    struct NetCommissionInfo
    {
        QString address = "";
        QString value = "";
        QString tokenName = "";
    };

    auto parseNetCommissionInfo = [=](const QString& str) -> NetCommissionInfo
    {
        auto list = str.split("\n");
        NetCommissionInfo result;

        const QString VALIDATOR_TEXT = "validators:";

        auto getValue = [](QString& str) -> QString
        {
            auto tmpList = str.trimmed().split(":");
            if(tmpList.size() != 2)
            {
                qWarning() << "There are problems in the output. string: " << str;
                return QString();
            }
            return tmpList[1].trimmed();
        };

        bool isValidator = false;

        for(int i = 0; i < list.size(); i++)
        {
            if(!isValidator)
            {
                if(list[i].contains(VALIDATOR_TEXT))
                {
                    isValidator = true;
                    break;
                }
                else if(list[i].contains("coins:"))
                {
                    result.value = getValue(list[i]);
                }
                else if(list[i].contains("ticker:"))
                {
                    result.tokenName = getValue(list[i]);
                }
                else if(list[i].contains("addr:"))
                {
                    result.address = getValue(list[i]);
                }
            }
        }

        return result;
    };

    QString walletAddr = "";
    auto netInfo = parseNetCommissionInfo(send_cmd(QString("%1 net -net %2 get fee").arg(CLI_PATH).arg(net)));
    if(!result.isEmpty())
    {

        QRegularExpression regularAddr(R"(address: (\S+))");
        QRegularExpressionMatch matchAddr = regularAddr.match(result);
        if (!matchAddr.hasMatch())
        {
            qWarning() << "Can't parse addr" << result;
            docResult = processingResult("bad", QString("Can't parse addr"));
        }
        else
        {
            walletAddr = matchAddr.captured(1);
        }
        QStringList historyList = result.split("\n");
        // empty tx history
        if(!(historyList.size() > 1 && historyList[1].contains("empty")))
        {
            int size = historyList.size();

            QJsonObject txHeader;

            auto getStatus = [](const QString& command) -> QString
            {
                return command == "send" ? "Sent" : "Received";
            };

            bool isHashDouble = false;

            QMap<typeHistoryData, HistoryData> dataTransaction;

            auto setData = [&](){

                // Using these keys, we set options for filling in the history
                bool isStateLock = dataTransaction.contains(typeHistoryData::STATE_LOCK);
                bool isValidator = dataTransaction.contains(typeHistoryData::VALIDATOR);
                bool isNet = dataTransaction.contains(typeHistoryData::NET);
                bool isEmission = dataTransaction.contains(typeHistoryData::EMISSION);
                bool isNullAddr = dataTransaction.contains(typeHistoryData::NULL_ADDR);
                bool isBase = dataTransaction.contains(typeHistoryData::BASE);
                bool isServicePay = dataTransaction.contains(typeHistoryData::SOME_SERVICE_PAY);
                bool isReward = dataTransaction.contains(typeHistoryData::REWARD);
                bool isRewardFee = dataTransaction.contains(typeHistoryData::FEE_REWARD);


                if(isReward)
                {
                    txHeader.insert(VALUE_KEY, dataTransaction[typeHistoryData::REWARD].value);
                    txHeader.insert(TOKEN_KEY, dataTransaction[typeHistoryData::REWARD].token);
                    txHeader.insert(ADDRESS_KEY, "Reward");
                    txHeader.insert(STATUS_KEY, getStatus(dataTransaction[typeHistoryData::REWARD].status));
                    txHeader.insert(DIRECTION_KEY, dataTransaction[typeHistoryData::REWARD].direction);
                }

                if(isRewardFee)
                {
                    txHeader.insert(FEE_KEY, dataTransaction[typeHistoryData::FEE_REWARD].value);
                    txHeader.insert(FEE_TOKEN_KEY, dataTransaction[typeHistoryData::REWARD].token);
                }

                if(isStateLock)
                {
                    txHeader.insert(VALUE_KEY, dataTransaction[typeHistoryData::STATE_LOCK].value);
                    txHeader.insert(TOKEN_KEY, dataTransaction[typeHistoryData::STATE_LOCK].token);
                    txHeader.insert(ADDRESS_KEY, "Stake lock");
                    txHeader.insert(STATUS_KEY, getStatus(dataTransaction[typeHistoryData::STATE_LOCK].status));
                    txHeader.insert(DIRECTION_KEY, dataTransaction[typeHistoryData::STATE_LOCK].direction);
                }

                if(isNet)
                {
                    txHeader.insert(FEE_NET_KEY, dataTransaction[typeHistoryData::NET].value);
                }

                if(isValidator)
                {
                    txHeader.insert(FEE_TOKEN_KEY, dataTransaction[typeHistoryData::VALIDATOR].token);
                    txHeader.insert(FEE_KEY, dataTransaction[typeHistoryData::VALIDATOR].value);
                }

                if(isValidator && !isStateLock && !isEmission && !isNullAddr && !isBase && !isServicePay)
                {
                    txHeader.insert(STATUS_KEY, "Unknown");
                }
                else if(isEmission && isStateLock)
                {
                    txHeader.insert(M_VALUE_KEY, dataTransaction[typeHistoryData::EMISSION].value);
                    txHeader.insert(M_DIRECTION_KEY, dataTransaction[typeHistoryData::EMISSION].direction);
                    txHeader.insert(M_TOKEN, dataTransaction[typeHistoryData::EMISSION].token);
                }
                else if (!isBase && isEmission)
                {
                    txHeader.insert(VALUE_KEY, dataTransaction[typeHistoryData::EMISSION].value);
                    txHeader.insert(DIRECTION_KEY, dataTransaction[typeHistoryData::EMISSION].direction);
                    txHeader.insert(ADDRESS_KEY, "emission");
                    txHeader.insert(TOKEN_KEY, dataTransaction[typeHistoryData::EMISSION].token);
                    txHeader.insert(STATUS_KEY, getStatus(dataTransaction[typeHistoryData::EMISSION].status));
                }

                if(isServicePay)
                {
                    txHeader.insert(VALUE_KEY, dataTransaction[typeHistoryData::SOME_SERVICE_PAY].value);
                    txHeader.insert(TOKEN_KEY, dataTransaction[typeHistoryData::SOME_SERVICE_PAY].token);
                    txHeader.insert(ADDRESS_KEY, TYPES_SERVICE_TRANSACTION[dataTransaction[typeHistoryData::SOME_SERVICE_PAY].address]);
                    txHeader.insert(STATUS_KEY, getStatus(dataTransaction[typeHistoryData::SOME_SERVICE_PAY].status));
                    txHeader.insert(DIRECTION_KEY, dataTransaction[typeHistoryData::SOME_SERVICE_PAY].direction);
                }

                if(!isBase && !isEmission && !isStateLock && isNullAddr)
                {
                    txHeader.insert(VALUE_KEY, dataTransaction[typeHistoryData::NULL_ADDR].value);
                    txHeader.insert(DIRECTION_KEY, dataTransaction[typeHistoryData::NULL_ADDR].direction);
                    txHeader.insert(TOKEN_KEY, dataTransaction[typeHistoryData::NULL_ADDR].token);
                    txHeader.insert(STATUS_KEY, getStatus(dataTransaction[typeHistoryData::NULL_ADDR].status));
                }
                if(!isBase && !isEmission && isStateLock && isNullAddr)
                {
                    txHeader.insert(M_VALUE_KEY, dataTransaction[typeHistoryData::NULL_ADDR].value);
                    txHeader.insert(M_DIRECTION_KEY, dataTransaction[typeHistoryData::NULL_ADDR].direction);
                    txHeader.insert(M_TOKEN, dataTransaction[typeHistoryData::NULL_ADDR].token);
                }

                if(isBase)
                {
                    txHeader.insert(STATUS_KEY, getStatus(dataTransaction[typeHistoryData::BASE].status));
                    txHeader.insert(VALUE_KEY, dataTransaction[typeHistoryData::BASE].value);
                    txHeader.insert(ADDRESS_KEY, dataTransaction[typeHistoryData::BASE].address);
                    txHeader.insert(DIRECTION_KEY, dataTransaction[typeHistoryData::BASE].direction);
                    txHeader.insert(TOKEN_KEY, dataTransaction[typeHistoryData::BASE].token);
                }

                dataTransaction.clear();

                if(txHeader.contains(TX_HASH_KEY) && !txHeader[TX_HASH_KEY].toString().isEmpty())
                {
                    txHistory.append(txHeader);
                }
            };

            enum MainTypeHistoryData
            {
                HASH = 0,
                ATOM_HASH,
                TX_CREATED,
                NULL_MAIN_DATA
            };

            QVector<QPair<QRegularExpression, MainTypeHistoryData>> mainResultToData = {{QRegularExpression(R"(^hash: (\S+))"), MainTypeHistoryData::HASH}
                                                                                        ,{QRegularExpression(R"(^atom_hash: (\S+))"), MainTypeHistoryData::ATOM_HASH}
                                                                                        ,{QRegularExpression(R"(^tx_created: (.+))"), MainTypeHistoryData::TX_CREATED}};


            auto getMainData = [&mainResultToData](const QString& str) -> QPair<MainTypeHistoryData, QString>
            {
                for(const auto& regular: mainResultToData)
                {
                    if(str.contains(regular.first))
                    {
                        QRegularExpressionMatch match = regular.first.match(str);
                        return {regular.second, match.captured(1)};
                    }
                }
                return {MainTypeHistoryData::NULL_MAIN_DATA, QString()};
            };

            enum TypeHistoryData
            {
                TX_TYPE = 0,
                COINS,
                TOKEN,
                ADDRESS,
                NULL_DATA
            };

            QVector<QPair<QRegularExpression, TypeHistoryData>> resultToData = {{QRegularExpression(R"(tx_type: (\S+))"), TypeHistoryData::TX_TYPE}
                                                                                ,{QRegularExpression(R"(coins: (\S+))"), TypeHistoryData::COINS}
                                                                                ,{QRegularExpression(R"(token: (\S+))"), TypeHistoryData::TOKEN}
                                                                                ,{QRegularExpression(R"(address: (\S+))"), TypeHistoryData::ADDRESS}};


            auto getData = [&resultToData](const QString& str) -> QPair<TypeHistoryData, QString>
            {
                for(const auto& regular: resultToData)
                {
                    if(str.contains(regular.first))
                    {
                        QRegularExpressionMatch match = regular.first.match(str);
                        return {regular.second, match.captured(1)};
                    }
                }
                return {TypeHistoryData::NULL_DATA, QString()};
            };

            auto getHistoryData = [&](const QStringList& list, int& currentIndex) -> HistoryData
            {
                bool isStart = false;
                int size = list.size();

                HistoryData result;
                while(size > currentIndex)
                {
                    QString currStr = list[currentIndex].trimmed();
                    if(currStr.isEmpty() && isStart)
                    {
                        return result;
                    }
                    auto data = getData(currStr);
                    switch (data.first)
                    {
                    case TypeHistoryData::TX_TYPE:
                    {
                        result.status = data.second;
                        result.direction = data.second == "send" ? "to" : "from";
                        isStart = true;
                    }
                    break;
                    case TypeHistoryData::ADDRESS:
                        result.address = data.second;
                        break;
                    case TypeHistoryData::COINS:
                        result.value = data.second;
                        break;
                    case TypeHistoryData::TOKEN:
                        result.token = data.second;
                        break;
                    default:
                        break;
                    }

                    currentIndex++;
                }

                return result;
            };


            bool isMainDataGetting = true;
            bool isStart = false;
            for(int i = 0; i < size; i++)
            {
                QString currentStr = historyList[i].trimmed();

                if(currentStr.isEmpty())
                {
                    continue;
                }
                else if(currentStr.contains(REGULAR_HISTORY_BEGIN))
                {
                    isMainDataGetting = true;
                    isStart = true;
                    if(!txHeader.isEmpty())
                    {
                        setData();
                        txHeader = QJsonObject();
                    }
                    QRegularExpressionMatch match = REGULAR_HISTORY_BEGIN.match(historyList[i]);

                    txHeader.insert(TX_STATUS_KEY, match.captured(1));
                    txHeader.insert(NETWORK_KEY, net);
                    txHeader.insert(WALLET_NAME_KEY, walletAddr);
                    txHeader.insert(VALUE_KEY, "0.0");
                    txHeader.insert(TOKEN_KEY, netInfo.tokenName);
                    txHeader.insert(FEE_TOKEN_KEY, netInfo.tokenName);
                    txHeader.insert(FEE_KEY, "0.0");
                    txHeader.insert(FEE_NET_KEY, "0.0");
                    txHeader.insert(M_VALUE_KEY, "0.0");

                }
                else if(isMainDataGetting && isStart)
                {
                    if(currentStr.contains("data:") )
                    {
                        isMainDataGetting = false;
                        continue;
                    }
                    auto currentParam = getMainData(currentStr);

                    switch (currentParam.first)
                    {
                    case MainTypeHistoryData::HASH:
                    {
                        txHeader.insert(TX_HASH_KEY, currentParam.second);
                        if(hashSet.contains(currentParam.second))
                        {
                            isHashDouble = true;
                            continue;
                        }
                        else
                        {
                            hashSet.insert(currentParam.second);
                            isHashDouble = false;
                        }
                    }
                    break;
                    case MainTypeHistoryData::ATOM_HASH:
                        txHeader.insert(ATOM_KEY, currentParam.second);
                        break;
                    case MainTypeHistoryData::TX_CREATED:
                    {
                        QDateTime date = QDateTime::fromString(currentParam.second);
                        qint64 dateToSecs = date.toSecsSinceEpoch();
                        txHeader.insert(DATA_KEY, date.toString("yyyy-MM-dd"));
                        txHeader.insert(DATE_TO_SECS_KEY, QString::number(dateToSecs));
                    }
                    break;
                    default:
                        break;
                    }
                }
                else if(!isMainDataGetting && isStart)
                {
                    HistoryData data = getHistoryData(historyList, i);
                    if(data.address == REWARD_HISTORY)
                    {
                        if(!dataTransaction.contains(typeHistoryData::REWARD))
                        {
                            dataTransaction.insert(typeHistoryData::REWARD, data);
                        }
                    }
                    else if(data.address == TYPE_COMMISSION)
                    {
                        if(!dataTransaction.contains(typeHistoryData::VALIDATOR))
                        {
                            dataTransaction.insert(typeHistoryData::VALIDATOR, data);
                        }
                    }
                    else if (data.address == TYPE_M_TRANSACTION)
                    {
                        if(!dataTransaction.contains(typeHistoryData::STATE_LOCK))
                        {

                            dataTransaction.insert(typeHistoryData::STATE_LOCK, data);
                        }
                    }
                    else if (data.address.contains(REGULAR_WALLET_ADDRESS))
                    {
                        // Network commission
                        if(data.address == netInfo.address)
                        {
                            if(!dataTransaction.contains(typeHistoryData::NET))
                            {
                                dataTransaction.insert(typeHistoryData::NET, data);
                            }
                        }
                        else
                        {
                            if(!dataTransaction.contains(typeHistoryData::BASE))
                            {
                                dataTransaction.insert(typeHistoryData::BASE, data);
                            }
                        }
                    }
                    else if (data.address == "null")
                    {
                        if(!dataTransaction.contains(typeHistoryData::NULL_ADDR))
                        {
                            dataTransaction.insert(typeHistoryData::NULL_ADDR, data);
                        }
                    }
                    else if (data.address ==  "emission")
                    {
                        if(!dataTransaction.contains(typeHistoryData::EMISSION))
                        {
                            dataTransaction.insert(typeHistoryData::EMISSION, data);
                        }
                    }
                    else
                    {
                        for(const QString& key: TYPES_SERVICE_TRANSACTION.keys())
                        {
                            if(data.address == key)
                            {
                                if(!dataTransaction.contains(typeHistoryData::SOME_SERVICE_PAY))
                                {
                                    dataTransaction.insert(typeHistoryData::SOME_SERVICE_PAY, data);
                                }
                            }
                        }
                    }
                }
            }
            setData();
        }
        if(!txHistory.isEmpty())
        {
            docResult = processingResult("ok", "", txHistory);
        }
        else
        {
            docResult = processingResult("ok", "History is empty");
        }
    }
    else
    {
        docResult = processingResult("bad", QString("Node is offline"));
    }

    return docResult;
}

QJsonDocument DapCommandController::getLedgetTxHash(QString hash, QString net)
{
    QString command = QString("%1 ledger info -hash %2 -net %3")
            .arg(CLI_PATH).arg(hash).arg(net);

    QString result = send_cmd(command);

    QJsonDocument docResult;
    QJsonObject obj;

    if(!result.isEmpty())
    {
        obj.insert("string", result.simplified());
        docResult = processingResult("ok", "", obj);
    }
    else
    {
        docResult = processingResult("bad", QString("Node is offline"));
    }

    return docResult;
}

QJsonDocument DapCommandController::sendJsonTransaction(QStringList listData)
{
    QRegularExpression regex("{((?>[^{}]+|(?R))*)}");
    QRegularExpressionMatch match = regex.match(listData.at(0));

    if (!match.hasMatch())
        return processingResult("bad", "Incorrect json data");

    QJsonDocument jsonCommand = QJsonDocument::fromJson(match.captured(0).toStdString().data());

    QString path = s_pathJsonCmd + "tx_json.json";
    QFile file(path);

    if(file.open(QIODevice::WriteOnly))
    {
        file.write(jsonCommand.toJson());
        file.close();
    }

    QString txCustomCommand = QString("%1 tx_create_json -json %2").arg(CLI_PATH).arg(path);
    QString result = send_cmd(txCustomCommand);

    QJsonDocument docResult;

    if(result.isEmpty())
        docResult = processingResult("bad", QString("Node is offline"));
    else if(result.contains("No valid items") || result.contains("Can't create") || result.contains("Not found") || result.contains("error") || result.contains("Error"))
        docResult = processingResult("bad", result);
    else
        docResult = processingResult("ok", "", result);

    return docResult;
}

QJsonDocument DapCommandController::getLedgetTxListAll(QString net)
{
    QString command = QString("%1 ledger tx -net %2 -all")
            .arg(CLI_PATH).arg(net);

    QString result = send_cmd(command);

    QJsonDocument docResult;
    QJsonObject obj;

    if(!result.isEmpty())
    {
        obj.insert("string", result);
        docResult = processingResult("ok", "", obj);
    }else{
        docResult = processingResult("bad", QString("Node is offline"));
    }

    return docResult;
}

QJsonDocument DapCommandController::getMempoolList(QString net, QString addr, QString chain)
{
    QString command = QString("%1 mempool_list -net %2")
            .arg(CLI_PATH).arg(net);

    if(!addr.isEmpty())
        command += QString(" -addr %1").arg(addr);
    if(!chain.isEmpty())
        command += QString(" -chain %1").arg(chain);

    QString result = send_cmd(command);

    QJsonDocument docResult;
    QJsonObject obj;

    if(!result.isEmpty())
    {
        obj.insert("string", result);
        docResult = processingResult("ok", "", obj);
    }else{
        docResult = processingResult("bad", QString("Node is offline"));
    }

    return docResult;
}

QJsonDocument DapCommandController::getCertificates(QString categoryCert)
{
    QJsonDocument docResult;
    QJsonArray result;
    QJsonArray items;

    auto parseDir =
        [&result](const QString& dirPath, const DapCertificateTypes::DirType& dirType, const QString& categoryCert) -> bool
        {
            DapCertificateTypes check;
            QDir dir(dirPath);

            if (!dir.exists()) {
                qWarning() << "The directory does not exist:" << dirPath;
                return false;
            }

            dir.setFilter(QDir::Files | QDir::Hidden);      //only files in derictory
            dir.setSorting(QDir::Name);      //set sort by name

            QFileInfoList list = dir.entryInfoList();   // get all QFileInfo for files in dir

            foreach (const QFileInfo& info, list) {
                if (info.suffix() == "dcert"/* && dirType == DapCertificateType::DefaultDir*/) {       //выбираем только файлы сертификатов с расширением dcert

                    if(check.getAccessKeyType(info.filePath()) == DapCertificateTypes::Public && categoryCert == "public")
                        result.append(check.getSimpleCertificateInfo(info, dirType));
                    else if(check.getAccessKeyType(info.filePath()) == DapCertificateTypes::PublicAndPrivate && categoryCert == "private")
                        result.append(check.getSimpleCertificateInfo(info, dirType));
                    else if(categoryCert == "" || categoryCert == "all")
                        result.append(check.getSimpleCertificateInfo(info, dirType));
                }
            }
            return true;
        };
    //предполагаем что в разных папках лежат, разные ключи.
    parseDir(CellframeNodeConfig::instance()->getDefaultCADir(), DapCertificateTypes::DefaultDir, categoryCert);
    parseDir(CellframeNodeConfig::instance()->getShareCADir(), DapCertificateTypes::ShareDir, categoryCert);

    for(int i = 0; i < result.count(); i++)
    {
        for(int j = 0; j < result.count(); j++)
        {
            if(result.at(i).toObject().value("fileName").toString() == result.at(j).toObject().value("fileName").toString())
            {
                if(result.at(i).toObject().value("dirType").toInt() != result.at(j).toObject().value("dirType").toInt())
                {
                    if(result.at(i).toObject().value("dirType").toInt())
                        result.removeAt(i);
                    else
                        result.removeAt(j);
                    i--;
                    j--;
                }

                QString names = result.at(j).toObject().value("fileName").toString();
                QRegExp exp("[А-Яа-я]*");
                exp.indexIn(names);
                auto check = exp.cap(0);

                if(check.isEmpty())
                    continue;
                else
                    result.removeAt(i);
                i--;
                j--;
            }
        }
    }

    for(auto item : result)
        items.append(item.toObject().value("completeBaseName").toString());

    if(result.count())
        return docResult = processingResult("ok", "", items);
    else
        return docResult = processingResult("bad", "Certificates not found" );
}

QJsonDocument DapCommandController::createCertificate(QString type, QString name, QString categoryCert)
{
    QFileInfo info(CellframeNodeConfig::instance()->getDefaultCADir() + QString("/%1.dcert").arg(name) );

    QJsonDocument docResult;

    if (info.exists())
        return docResult = processingResult("bad", "Certificate is exists" );

    QProcess process;
    auto args = QString("%1 cert create %2 %3").arg(TOOLS_PATH).arg(name).arg(type);
    qInfo() << "command:" << args;
    process.start(args);
    process.waitForFinished(-1);
    qInfo() << "result:" << process.readAll().simplified();
    process.close();
    QString newCertName;

    if(categoryCert == "public")
    {
        newCertName = name+"_public";
        //WARNING сертификат с публичным ключом создается в папке обычных сертификатов
        QString filePath = QString("%1/%2.dcert").arg(CellframeNodeConfig::instance()->getDefaultCADir()).arg(newCertName);
        QFileInfo info(filePath);

        if (info.exists()) {
            return docResult = processingResult("bad", "Public certificate is exists");
        }

        QProcess process;
        QString args(QString("%1 cert create_cert_pkey %2 %3").arg(TOOLS_PATH).arg(name).arg(newCertName));
        qInfo() << "command:" << args;
        process.start(args);
        process.waitForFinished(-1);

        QString result(process.readAll());
        qInfo() << "result:" << result.simplified();
        info.refresh();
    }

    //QString processResult = QString::fromLatin1(process.readAll());

    info.refresh();

    if (info.exists()) {       //existsCertificate(certName, s_toolPath)
        if(categoryCert == "public"){
            QJsonObject obj{{"name",name},
                            {"public_name", newCertName},
                            {"type",type}};
            return docResult = processingResult("ok", "", obj);
        }
        else
        {
            QJsonObject obj{{"name",name},
                            {"type",type}};
            return docResult = processingResult("ok", "", obj);
        }
    }else
        return docResult = processingResult("bad", "Certificate not created" );

}

QJsonDocument DapCommandController::stakeLockHold(QString tokenName, QString walletName,  QString time_staking,  QString net, QString coins, QString reinvest, QString noBaseFlag)
{
    QJsonDocument docFee = getFee(net);
    QString fee = "50000000000000000";

    if(docFee.object()["status"].toString() == "ok")
        fee = docFee.object()["data"].toObject()[net].toObject()["validator_fee"].toObject()["median_fee_datoshi"].toString();

    QString command = QString("%1 stake_lock hold -net %2 -w %3 -time_staking %4 "
                              "-coins %5 -token %6 -reinvest %7 -fee %8 %9").arg(CLI_PATH);

    command = command.arg(net);
    command = command.arg(walletName);
    command = command.arg(time_staking);
    command = command.arg(coins);
    command = command.arg(tokenName);
    command = command.arg(reinvest);
    command = command.arg(fee);
    command = command.arg(noBaseFlag);

    QString result = send_cmd(command);
    QJsonDocument docResult;

    if(!result.isEmpty())
    {
        QJsonObject res;

        QRegularExpression rx(R"(Successfully hash = (.+)\n(.+))");
        QRegularExpressionMatch match = rx.match(result);

        if(result.contains("successfully"))
        {
            if(!match.hasMatch())
            {
                qWarning() << "Error in response to the stake_lock hold request";
                res.insert("Message", "error");
            }
            else
            {
                res.insert("Successfully hash", match.captured(1).simplified());
                res.insert("Message", match.captured(2));
                docResult = processingResult("ok", "", res);
            }

        }
        else
            docResult = processingResult("bad", result);

    }else{
        docResult = processingResult("bad", "", QString("Node is offline"));
    }

    return docResult;
}

QJsonDocument DapCommandController::stakeLockTake(QString walletName, QString net, QString hash)
{
    QJsonDocument docFee = getFee(net);
    QString fee = "50000000000000000";

    if(docFee.object()["status"].toString() == "ok")
        fee = docFee.object()["data"].toObject()[net].toObject()["validator_fee"].toObject()["median_fee_datoshi"].toString();

    QString command = QString("%1 stake_lock take -net %2 -tx %3 -w %4 -fee %5").arg(CLI_PATH);

    command = command.arg(net);
    command = command.arg(hash);
    command = command.arg(walletName);
    command = command.arg(fee);

    QString result = send_cmd(command);
    QJsonDocument docResult;

    if(!result.isEmpty())
    {
        QJsonObject res;

        QRegularExpression rx(R"(TAKE_TX_DATUM_HASH = ((0x[a-fA-F0-9]{64})))");
        QRegularExpressionMatch match = rx.match(result);

        if(result.contains("successfully"))
        {
            res.insert("TAKE_TX_DATUM_HASH", match.captured(1).simplified());
            docResult = processingResult("ok", "", res);
        }
        else
            docResult = processingResult("bad", result);

    }else{
        docResult = processingResult("bad", "", QString("Node is offline"));
    }
    return docResult;
}

QJsonDocument DapCommandController::getMempoolTxHash(QString net, QString hash)
{
    QString command = QString("%1 mempool check -datum %2 -net %3")
            .arg(CLI_PATH).arg(hash).arg(net);

    QString result = send_cmd(command);

    QJsonDocument docResult;
    QJsonObject obj;

    if(!result.isEmpty())
    {
//    hash: 0x49CC0598C7B744EB037C54445DFD5901CD4A81CA7EE6AF5C10F6666131577992
//    net: KelVPN
//    chain: main
//    find: true
//    source: mempool

        QMap<QString,bool> testItems = {
            {"hash", false},
            {"find", false}
        };

        auto list = result.split("\n");
        for(auto& str: list)
        {
            str = str.trimmed();
            if(str.isEmpty())
            {
                continue;
            }
            if(str.contains("atom"))
            {
                break;
            }
            auto strList = str.split(':');
            obj.insert(strList[0], strList[1]);
            if(testItems.contains(strList[0]))
            {
                testItems[strList[0]] = true;
            }
        }

        int count = testItems.size();
        for(const auto& item: testItems)
        {
            if(item)
            {
                count--;
            }
        }

        if(count == 0)
            docResult = processingResult("ok", "", obj);
        else
            docResult = processingResult("bad", result);
    }
    else
    {
        docResult = processingResult("bad", QString("Node is offline"));
    }

    return docResult;
}

QJsonDocument DapCommandController::getNodeStatus()
{
    QJsonDocument docResult;
    QJsonObject obj;

    if(s_nodeStatus != "Offline")
    {
        docResult = processingResult("ok", "", s_nodeStatus);
    }else{
        docResult = processingResult("bad", s_nodeStatus);
    }

    return docResult;
}

QJsonDocument DapCommandController::getVersions()
{
    QJsonDocument docResult;
    QJsonObject obj;

    QProcess process;
    QString command = QString("%1 version").arg(CLI_PATH);
    QString result = send_cmd(command);

    if(result.contains("cellframe-node version"))
    {
        result = result.split("version")[1];
        result = result.split('\n', QString::SkipEmptyParts).first().trimmed();
        obj.insert("cellframe-node", result);
    }
    else
        obj.insert("cellframe-node", result);

    obj.insert("cellframe-dashboard", DAP_VERSION);

    docResult = processingResult("ok", "", obj);

    return docResult;
}

QJsonDocument DapCommandController::createCondTx(QString net, QString tokenName, QString walletName, QString cert, QString value, QString unit, QString srv_uid)
{
    QJsonDocument docFee = getFee(net);
    QString fee = "50000000000000000";

    if(docFee.object()["status"].toString() == "ok")
        fee = docFee.object()["data"].toObject()[net].toObject()["validator_fee"].toObject()["median_fee_datoshi"].toString();

    QString command = QString("%1 tx_cond_create -net %2 -token %3 -w %4 -cert %5 -value %6 -unit %7 -srv_uid %8 -fee %9")
            .arg(CLI_PATH).arg(net).arg(tokenName).arg(walletName).arg(cert).arg(value).arg(unit).arg(srv_uid).arg(fee);

    QString result = send_cmd(command);

    QJsonDocument docResult;
    QJsonObject obj;

    if(!result.isEmpty())
    {
        if(result.contains("succefully")){
            QRegularExpression regular(R"(hash = (\w+))");
            QRegularExpressionMatch match = regular.match(result);
            obj.insert("hash", match.captured(1).simplified());
            docResult = processingResult("ok", "", obj);
        }else{
            docResult = processingResult("bad", result);
        }
    }else{
        docResult = processingResult("bad", QString("Node is offline"));
    }

    return docResult;
}

QJsonDocument DapCommandController::getOrdersList(QString net, QString direction, QString srv_uid, QString unit, QString tokenName, QString price_min, QString price_max)
{
    QString command = QString("%1 net_srv -net %2 order find").arg(CLI_PATH).arg(net);

    if(!direction.isEmpty())
        command += QString(" -direction %1").arg(direction);
    if(!srv_uid.isEmpty())
        command += QString(" -srv_uid %1").arg(srv_uid);
    if(!unit.isEmpty())
        command += QString(" -price_unit %1").arg(unit);
    if(!tokenName.isEmpty())
        command += QString(" -price_token %1").arg(tokenName);
    if(!price_min.isEmpty())
        command += QString(" -price_min %1").arg(price_min);
    if(!price_max.isEmpty())
        command += QString(" -price_max %1").arg(price_max);

    QString result = send_cmd(command);

    QJsonDocument docResult;
    QJsonArray arrOrders;

    if(!result.isEmpty())
    {
        if(result.contains("Found 0 orders:"))
            return docResult = processingResult("ok","", QString("Found 0 orders"));
        else{

            QStringList resultSplit = result.split("== Order");

            if(resultSplit.length() < 2)
                return docResult = processingResult("bad", result);

            resultSplit.removeAt(0);

//            for(QString data : resultSplit)
//            {
//                QStringList dataList = data.split("\n");

//                QJsonObject obj;
//                obj.insert("hash",dataList[0].remove(" ==").simplified());
//                dataList.removeAt(0);

//                for(QString str : dataList)
//                {
//                    str.remove("\r");
//                    str.remove(" ");
//                    if(str.isEmpty())
//                        continue;

//                    if(str.contains("node_addr"))
//                    {
//                        str.remove("node_addr:");
//                        obj.insert("node_addr",str);
//                    }
//                    else
//                    {
//                        QStringList data = str.split(":");
//                        obj.insert(data[0],data[1]);
//                    }
//                }
//                arrOrders.append(obj);
//            }
            QFile file("generated_nodes_900.json");
            if (!file.open(QIODevice::ReadOnly)) {
               return processingResult("bad", QString("the file could not be read"));

            }

            // Читаем данные из файла
            QByteArray jsonData = file.readAll();

            file.close();
            QJsonDocument jsonDoc = QJsonDocument::fromJson(jsonData);
            if (jsonDoc.isNull()) {
                return processingResult("bad", QString("Error reading JSON data"));
            }

            arrOrders = jsonDoc.array();

            return docResult = processingResult("ok", "", arrOrders);
        }
    }else{
        return docResult = processingResult("bad", QString("Node is offline"));
    }
}

QJsonDocument DapCommandController::createOrder(const QString& net, const QString& direction, const QString& srv_uid, const QString& price, const QString& unit, const QString& tokenName,
                                          const QString& node_addr, const QString& tx_cond,const QString& expires, const QString& certName,
                                          const QString& ext, const QString& region, const QString& continent, const QString& units)
{
    QString command = QString("%1 net_srv -net %2 order create").arg(CLI_PATH).arg(net);

    command += QString(" -direction %1").arg(direction);
    command += QString(" -srv_uid %1").arg(srv_uid);
    command += QString(" -price %1").arg(price);
    command += QString(" -price_unit %1").arg(unit);
    command += QString(" -price_token %1").arg(tokenName);
    command += QString(" -cert %1").arg(certName);
    command += QString(" -units %1").arg(units);


    if(!node_addr.isEmpty())
        command += QString(" -node_addr %1").arg(node_addr);
    if(!tx_cond.isEmpty())
        command += QString(" -tx_cond %1").arg(tx_cond);
    if(!expires.isEmpty())
        command += QString(" -expires %1").arg(expires);
    if(!ext.isEmpty())
        command += QString(" -ext %1").arg(ext);
    if(!region.isEmpty())
        command += QString(" -region %1").arg(region);
    if(!continent.isEmpty())
        command += QString(" -continent %1").arg(continent);

    QString result = send_cmd(command);

    QJsonDocument docResult;
    QJsonObject obj;

    if(!result.isEmpty())
    {
        if(result.contains("Error"))
            return docResult = processingResult("bad", result);

        if(result.contains("Created order")){
            QRegExp rxHash("Created order (\\w+)");
            rxHash.indexIn(result, 0);
            obj.insert("hash", rxHash.cap(1));
            return docResult = processingResult("ok", "", obj);
        }else{
            return docResult = processingResult("bad", result);
        }
    }else{
        docResult = processingResult("bad", QString("Node is offline"));
    }

    return docResult;
}

QJsonDocument DapCommandController::nodeAdd(const QString& net, const QString& nodeAddr,
                                            const QString& ip, const QString& port)
{
    QString command = QString("%1 node add").arg(CLI_PATH).arg(net);

    command += QString(" -net %1").arg(net);
    command += QString(" -addr %1").arg(nodeAddr);
    command += QString(" -cell %1").arg("0x0000000000000001");
    command += QString(" -ipv4 %1").arg(ip);
    command += QString(" -port %1").arg(port);

    QString result = send_cmd(command);

    QJsonDocument docResult;
    QJsonObject obj;

    if(!result.isEmpty())
    {
//        if(result.contains("Error") || result.contains("can't find") || result.contains("requires parameter"))
//            return docResult = processingResult("bad", result);
        if(result.simplified() == "node added"){
            return docResult = processingResult("ok", "", "node added");
        }else{
            return docResult = processingResult("bad", result);
        }
    }else{
        docResult = processingResult("bad", QString("Node is offline"));
    }

    return docResult;
}

QJsonDocument DapCommandController::getNodeIP(QString net, QString nodeAddr, QString jsonArray)
{
    QJsonDocument docResult;

    if(!nodeAddr.isEmpty())
    {
        QString command = QString("%1 node dump -net %2").arg(CLI_PATH).arg(net);
        QString result = send_cmd(command);

        QRegularExpression regular(
            R"(^(\b(?:[0-9A-Fa-f]{4}::){3}[0-9A-Fa-f]{4})(\s*)(\S*)(\s*)(\S*)(\s*)(\S*)(\s*)(.+)   )", QRegularExpression::MultilineOption);
        QRegularExpressionMatchIterator matchItr = regular.globalMatch(result);

        QJsonObject obj;
        bool flag = false;
        if(matchItr.hasNext())
        {
            while (matchItr.hasNext())
            {
                QRegularExpressionMatch match = matchItr.next();

                if(match.captured(1) == nodeAddr)
                {
                    obj.insert(nodeAddr, match.captured(3));
                    flag = true;
                    break;
                }
            }
            if(!flag)
                obj.insert(nodeAddr, "unknown ip");

            docResult = processingResult("ok", "", obj);
//                docResult = processingResult("bad", "", QString("Could't find node with address: " + nodeAddr));
        }
        else
        {
            docResult = processingResult("bad", result);
        }
    }
    else
    {
        QJsonDocument doc = QJsonDocument::fromJson(jsonArray.toLatin1());
        if(doc.isArray())
        {
            QString command = QString("%1 node dump -net %2").arg(CLI_PATH).arg(net);
            QString result = send_cmd(command);

            QJsonArray arr = doc.array();
            QJsonArray arrResult;

            for(const auto &arrItem : qAsConst(arr))
            {
                QRegularExpression regular(
                    R"(^(\b(?:[0-9A-Fa-f]{4}::){3}[0-9A-Fa-f]{4})(\s*)(\S*)(\s*)(\S*)(\s*)(\S*)(\s*)(.+)   )", QRegularExpression::MultilineOption);
                QRegularExpressionMatchIterator matchItr = regular.globalMatch(result);

                QString addr = arrItem.toString();
                bool flag = false;
                QJsonObject obj;

                if(matchItr.hasNext())
                {
                    while (matchItr.hasNext())
                    {
                        QRegularExpressionMatch match = matchItr.next();

                        if(match.captured(1) == addr)
                        {
                            obj.insert(addr, match.captured(3));
                            flag = true;
                            break;
                        }
                    }
                    if(!flag)
                        obj.insert(addr, "unknown ip");

                    arrResult.append(obj);
                }
                else
                {
                    docResult = processingResult("bad", result);
                }
            }
            if(arrResult.count())
                docResult = processingResult("ok", "", arrResult);
            else
                docResult = processingResult("bad", "Unknown processing GetNodeIP error");
        }
        else
        {
           docResult = processingResult("bad", "Unknown request data: " + jsonArray);
        }
    }

    return docResult;

}

QJsonDocument DapCommandController::nodeDump(QString net)
{
    QString command = QString("%1 node dump -net %2").arg(CLI_PATH).arg(net);
    QString result = send_cmd(command);

    QJsonDocument docResult;
    QJsonArray arr;

    QRegularExpression regular(
        R"(^(\b(?:[0-9A-Fa-f]{4}::){3}[0-9A-Fa-f]{4})(\s*)(\S*)(\s*)(\S*)(\s*)(\S*)(\s*)(.+)   )", QRegularExpression::MultilineOption);
    QRegularExpressionMatchIterator matchItr = regular.globalMatch(result);

    if(matchItr.hasNext())
    {
        while (matchItr.hasNext())
        {
            QRegularExpressionMatch match = matchItr.next();

            QJsonObject obj;

            obj.insert("node address", match.captured(1));
            obj.insert("ipv4", match.captured(3));
            obj.insert("port", match.captured(5));
            obj.insert("pinner", match.captured(7));
            obj.insert("date", match.captured(9));

            arr.append(obj);
        }
        docResult = processingResult("ok", "", arr);
    }
    else
    {
        docResult = processingResult("bad", result);
    }

    return docResult;
}

QJsonDocument DapCommandController::getFee(QString network)
{
    QStringList netList;
    QJsonDocument docResult;

    if(network == "all")
    {
        auto docList = getNetworks();
        auto objNetList = docList.object();
        auto netArray = objNetList["data"].toArray();
        for (const auto& netValue: netArray)
        {
            netList.append(netValue.toString());
        }

        if (netList.isEmpty())
        {
            qWarning() << "Net list ERROR! Result:";
            docResult = processingResult("bad", "Net list ERROR! Result:");
            return docResult;
        }
    }
    else
        netList.append(network);

    QJsonObject feeNetworks;
    for(const QString &net : qAsConst(netList))
    {
        QString command = QString("%1 net -net %2 get fee").arg(CLI_PATH).arg(net);
        QString respond = send_cmd(command);


        auto list = respond.split("\n");

        const QString NET_TEXT = "network:";
        const QString MIN_TEXT = "min:";
        const QString MAX_TEXT = "max:";
        const QString AVEREGE_TEXT = "average:";
        const QString MEDIAN_TEXT = "median:";
        const QString VALIDATOR_TEXT = "validators:";

        auto getValue = [](QString& str) -> QString
        {
            auto tmpList = str.trimmed().split(":");
            if(tmpList.size() != 2)
            {
                qWarning() << "There are problems in the output. string: " << str;
                return QString();
            }
            return tmpList[1].trimmed();
        };

        QJsonObject objRes;
        QJsonObject objNet;
        QJsonObject objValidator;
        bool isValidator = false;

        for(int i = 0; i < list.size(); i++)
        {
            if(!isValidator)
            {
                if(list[i].contains(VALIDATOR_TEXT))
                {
                    isValidator = true;
                }
                else if(list[i].contains("coins:"))
                {
                    objNet.insert("fee_coins", getValue(list[i]));
                }
                else if(list[i].contains("balance:"))
                {
                    objNet.insert("fee_datoshi", getValue(list[i]));
                }
                else if(list[i].contains("ticker:"))
                {
                    objNet.insert("fee_ticker", getValue(list[i]));
                }
                else if(list[i].contains("addr:"))
                {
                    objNet.insert("fee_addr", getValue(list[i]));
                }
            }
            else
            {
                if(list[i].contains("token:"))
                {
                    objValidator.insert("fee_ticker", getValue(list[i]));
                }
                else if(list[i].contains(MIN_TEXT) || list[i].contains(MAX_TEXT)
                         || list[i].contains(AVEREGE_TEXT) || list[i].contains(MEDIAN_TEXT))
                {
                    QString head = list[i];
                    QString datoshi,coins;
                    //NetworkSpace::ValidatorItem item;
                    i++;
                    if(list[i].contains("coin:"))
                    {
                        coins = getValue(list[i]);
                    }
                    else
                    {
                        qWarning() << "There are problems in the output. string: " << list[i];
                        continue;
                    }
                    i++;
                    if(list[i].contains("balance:"))
                    {
                        datoshi = getValue(list[i]);
                    }
                    else
                    {
                        qWarning() << "There are problems in the output. string: " << list[i];
                        continue;
                    }
                    QString datoshiHead, coinsHead;
                    if(head.contains(MIN_TEXT))
                    {
                        coinsHead = "min_fee_coins";
                        datoshiHead = "min_fee_datoshi";
                    }
                    else if(head.contains(MAX_TEXT))
                    {
                        coinsHead = "max_fee_coins";
                        datoshiHead = "max_fee_datoshi";
                    }
                    else if(head.contains(AVEREGE_TEXT))
                    {
                        coinsHead = "average_fee_coins";
                        datoshiHead = "average_fee_datoshi";
                        if(coins == "0.0" || coins.isEmpty())
                        {
                            coins = "0.05";
                            datoshi = "50000000000000000";
                        }
                    }
                    else if(head.contains(MEDIAN_TEXT))
                    {
                        coinsHead = "median_fee_coins";
                        datoshiHead = "median_fee_datoshi";
                        if(coins == "0.0" || coins.isEmpty())
                        {
                            coins = "0.05";
                            datoshi = "50000000000000000";
                        }
                    }
                    else
                    {
                        return docResult = processingResult("bad", respond);
                    }
                    objValidator.insert(coinsHead, coins);
                    objValidator.insert(datoshiHead, datoshi);
                }
            }
        }
        objRes.insert("network", net);
        objRes.insert("network_fee", objNet);
        objRes.insert("validator_fee", objValidator);

        feeNetworks.insert(net, objRes);
    }

    if(!feeNetworks.isEmpty())
        docResult = processingResult("ok", "", feeNetworks);
    else
        docResult = processingResult("bad", "Can't parse reply from node");
    return docResult;
}

QJsonDocument DapCommandController::getNodeNetState(QString net)
{
    QString command = QString("%1 net -net %2 get status").arg(CLI_PATH).arg(net);
    QString respond = send_cmd(command);

    if(respond.isEmpty())
    {
        return processingResult("bad", "", "Problems with the node, there is no answer");
    }

    auto getValue = [](const QString& str) ->QString
    {
        auto value = str.trimmed().split(": ");
        if(value.size() != 2)
        {
            qWarning() << "The data output format has changed";
            return QString();
        }
        return value[1].trimmed();
    };
    auto list = respond.split('\n');

    QString target, current, address, activeLinks, links;

    for(auto& str: list)
    {
        if(str.contains("current_addr:"))
        {
            address = getValue(str);
        }
        else if(str.contains("active:"))
        {
            activeLinks = getValue(str);
        }
        else if(str.contains("total:"))
        {
            links = getValue(str);
        }
        else if(str.contains("current:"))
        {
            current = getValue(str);
        }
        else if(str.contains("target:"))
        {
            target = getValue(str);
        }
    }

    if(address.isEmpty() ||
        activeLinks.isEmpty() ||
        links.isEmpty() ||
        current.isEmpty() ||
        target.isEmpty())
    {
        qWarning() << "There are problems in the output";
        return processingResult("bad", "", respond);
    }

    QJsonObject resultObj({
        {"state"              , current},
        {"target_state"       , target},
        {"node_address"       , address},
        {"active_links_count" , activeLinks},
        {"links_count"        , links}
    });

    return processingResult("ok", "", resultObj);
}

QJsonDocument DapCommandController::getListKeys(QString net)
{
    QString command = QString("%1 srv_stake list keys -net %2").arg(CLI_PATH).arg(net);
    QString result = send_cmd(command);

    QJsonDocument docResult;
    QJsonObject objResult;
    QJsonArray arr;

    QRegularExpression regular(
        R"(^Pkey hash: (.+)\n\tStake value: (.+)\n\tRelated weight: (.+)\n\tTx hash: (.+)\n\tNode addr: (.+))", QRegularExpression::MultilineOption);
    QRegularExpressionMatchIterator matchItr = regular.globalMatch(result);

    if(matchItr.hasNext())
    {
        while (matchItr.hasNext())
        {
            QRegularExpressionMatch match = matchItr.next();

            QJsonObject obj;

            obj.insert("pKey hash", match.captured(1).simplified());
            obj.insert("stake value", match.captured(2).simplified());
            obj.insert("related weight", match.captured(3).simplified());
            obj.insert("tx hash", match.captured(4).simplified());
            obj.insert("node addr", match.captured(5).simplified());

            arr.append(obj);
        }

        objResult.insert("keys", arr);

        QRegularExpression rx(R"***(Total keys count: (.+)\nInactive keys count: (.+)\nMinimum value for key delegating: (.+))***");
        QRegularExpressionMatch match = rx.match(result);
        if (!match.hasMatch()) {
            docResult = processingResult("ok", "", objResult);
        }
        else
        {
            objResult.insert("total keys count", match.captured(1).simplified());
            objResult.insert("inactive keys count", match.captured(2).simplified());
            objResult.insert("minimum value for key delegating", match.captured(3).simplified());

            docResult = processingResult("ok", "", objResult);
        }
    }
    else
    {
        docResult = processingResult("bad", result);
    }

    return docResult;

}

QJsonDocument DapCommandController::getNetId(QString net)
{
    QString command = QString("%1 net -net %2 get id").arg(CLI_PATH).arg(net);
    QString result = send_cmd(command);

    QJsonDocument docResult;
    QJsonObject objRes;

    auto list = result.split('\n');
    auto getValue = [](const QString& str) ->QString
    {
        auto value = str.trimmed().split(": ");
        if(value.size() != 2)
        {
            qWarning() << "The data output format has changed";
            return QString();
        }
        return value[1].trimmed();
    };
    QString network, id;
    for(const auto& str: list)
    {
        if(str.contains("network"))
        {
            network = getValue(str);
        }
        else if(str.contains("id"))
        {
            id = getValue(str);
        }
    }

    if(network.isEmpty() || id.isEmpty())
    {
        docResult = processingResult("bad", result);
    }
    else
    {
        objRes.insert("network", network);
        objRes.insert("id", id);

        docResult = processingResult("ok", "", objRes);
    }
    return docResult;
}

QJsonDocument DapCommandController::getServiceLimits(const QString& net, const QString& pr_hash, const QString& cl_hash, const QString& srv_uid)
{
    QString command = QString("%1 net_srv get_limits -net %2 -srv_uid %3 -provider_pkey_hash %4 -client_pkey_hash %5")
                        .arg(CLI_PATH)
                        .arg(net)
                        .arg(srv_uid)
                        .arg(pr_hash)
                        .arg(cl_hash);
    QString result = send_cmd(command);
    QJsonDocument docResult;
    QJsonObject objRes;

    bool isBadData = false;

    QRegularExpression regularSEC(R"(SEC: (\S+))");
    QRegularExpressionMatch matchSEC = regularSEC.match(result);
    if(matchSEC.hasMatch())
    {
        objRes.insert("SEC", matchSEC.captured(1));
    }
    else
    {
        isBadData = true;
    }

    QRegularExpression regularBYTES(R"(BYTES: (\S+))");
    QRegularExpressionMatch matchBYTES = regularBYTES.match(result);
    if(matchBYTES.hasMatch())
    {
        objRes.insert("BYTES", matchBYTES.captured(1));
    }
    else
    {
        isBadData = true;
    }

    if(isBadData)
    {
        docResult = processingResult("bad", result);
    }
    else
    {
        docResult = processingResult("ok", "", objRes);
    }
    return docResult;
}
