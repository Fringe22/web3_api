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

    QString result = send_cmd(command);
    QJsonDocument docResult;

    if(!result.isEmpty())
    {

        QJsonArray jsonArr;

        QRegularExpression rx(REGULAR_WALLET_ACTIVE, QRegularExpression::MultilineOption);
        QRegularExpressionMatchIterator itr = rx.globalMatch(result);
        if(itr.hasNext()){
            while (itr.hasNext()){
                QRegularExpressionMatch match = itr.next();
                QString walletName = match.captured(1);
                if(BACKUP == match.captured(3)) continue;
                walletName = walletName.split("\r")[0];

                QJsonObject tmpObject;
                tmpObject.insert("name", walletName);
                tmpObject.insert("status", match.captured(3));
                jsonArr.append(QJsonValue(std::move(tmpObject)));
            }
            docResult = processingResult("ok", "", jsonArr);
        }else{
            qWarning() << "Can't parse result" << result.simplified();
            docResult = processingResult("bad", "Can't parse result. " + result);
        }
    }else{
        docResult = processingResult("bad", "", QString("Node is offline"));
    }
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
        result.contains("Networks:"))
    {
        result.remove(' ');
        result.remove('\r');
        result.remove('\t');
        result.remove("Networks:");
        if(!(result.isEmpty() || result.isNull() || result.contains('\'')))
        {
            list = result.split('\n', QString::SkipEmptyParts);
            for(int i = 0; i < list.length(); i++)
                jsonArr.append(list[i]);
        }
    }
    else
        qWarning() << "Net list ERROR! Result:" << result;

    if (!list.isEmpty())
    {

        docResult = processingResult("ok", "", jsonArr);
    }
    else
    {
        qWarning() << "Can't parse result" << result;
        docResult = processingResult("bad", "Can't parse result. " + result);
    }
    return docResult;
}

QJsonDocument DapCommandController::getDataWallets(QString walletName)
{
    QString command = QString("%1 net list")
            .arg(CLI_PATH);
    QString result = send_cmd(command);

    QStringList netlist;
    QJsonDocument docResult;
    QJsonArray arrObj;

    if (!result.contains("Socket connection err") &&
        result.contains("Networks:"))
    {
        result.remove(' ');
        result.remove('\r');
        result.remove('\t');
        result.remove("Networks:");
        if(!(result.isEmpty() || result.isNull() || result.contains('\'')))
            netlist = result.split('\n', QString::SkipEmptyParts);
    }
    else
        qWarning() << "Net list ERROR! Result:" << result;

    if (netlist.isEmpty())
    {
        qWarning() << "Can't parse result" << result;
        docResult = processingResult("bad", "Can't parse result. " + result);
        return docResult;
    }

    for (QString net: netlist)
    {
        QString command = QString("%1 wallet info -w %2 -net %3")
                .arg(CLI_PATH)
                .arg(walletName)
                .arg(net);

        QString result = send_cmd(command);

#ifdef Q_OS_WIN
        QRegularExpression regex(R"(wallet: (\S+)\r\naddr: (\S+)\r\nnetwork: (\S+)\r\nbalance:)");
        QRegularExpression regex2(R"(wallet: (\S+)\r\naddr: (\S+)\r\nnetwork: (\S+)\r\nbalance: (\S+))");
#else
        QRegularExpression regex(R"(wallet: (\S+)\naddr: (\S+)\nnetwork: (\S+)\nbalance: (\S+))");
        QRegularExpression regex2(R"(wallet: (\S+)\naddr: (\S+)\nnetwork: (\S+)\nbalance:)");
#endif
        QRegularExpressionMatch match = regex.match(result).hasMatch()?regex.match(result): regex2.match(result);

        if (!match.hasMatch()){
            qWarning() << "Can't parse result" << result;
            QString str = QString("Can't parse result. Wallet name: %1 . %2").arg("' " + walletName + " '").arg(result);
            return docResult = processingResult("bad", str);
        }else{
            QString addr, balance;
            addr = match.captured(2);
            balance = match.captured(4);
            QJsonArray arrJson;

            if(balance != "0"){
                QRegularExpression balanceRegex1(R"((\d+.\d+) \((\d+)\) (\w+))");
                QRegularExpression balanceRegex2(R"((\d+.) \((\d+)\) (\w+))");
                QRegularExpressionMatchIterator matchIt1 = balanceRegex1.globalMatch(result);
                QRegularExpressionMatchIterator matchIt2 = balanceRegex2.globalMatch(result);
                QRegularExpressionMatchIterator matchIt = matchIt1.hasNext() ? matchIt1 : matchIt2;
                while (matchIt.hasNext()){
                    QRegularExpressionMatch match = matchIt.next();
                    auto data = QJsonObject({
                        qMakePair(QString("balance"),    QJsonValue(match.captured(1))),
                        qMakePair(QString("datoshi"),    QJsonValue(match.captured(2))),
                        qMakePair(QString("tokenName"),  QJsonValue(match.captured(3))),
                    });
                    arrJson.push_back(data);
                }
            }else{
                auto data = QJsonObject({
                    qMakePair(QString("balance"),   QJsonValue(balance)),
                    qMakePair(QString("datoshi"),   QJsonValue("0")),
                    qMakePair(QString("tokenName"), QJsonValue("0")),
                });
                arrJson.push_back(data);
            }
            QJsonObject obj;
            obj.insert("network", net);
            obj.insert("address", addr);
            obj.insert("tokens", arrJson);
            arrObj.push_back(obj);
        }
    }
    return docResult = processingResult("ok", "", arrObj);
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

//    if(!result.isEmpty())
//    {
////        QSet<QString> feeFlags = {"DAP_CHAIN_TX_OUT_COND_SUBTYPE_FEE",
////                                  "DAP_CHAIN_TX_OUT_COND_SUBTYPE_FEE_STAKE"};

////        QRegularExpression regular(
////            R"(^(\S+) TX hash (\S+) (.+)\n\t(.+)\n\t)", QRegularExpression::MultilineOption);
////        QRegularExpressionMatchIterator matchItr = regular.globalMatch(result);

////        if(matchItr.hasNext())
////        {
//////            while (matchItr.hasNext())
////            {
////                /*
////                 * * ---- header block ----
////                 * 1 - tx_status (ACCEPTED | DECLINED)
////                 * 2 - tx_hash
////                 * 3 - atom
////                 * 4 - network
////                 * 5 - wallet_name
////                 * 6 - date
////                 * 7 - date_to_secs
////                 * 8 - address
////                 * 9 - status
////                 * 10 - value
////                 * 11 - token
////                 * 12 - direction
////                 * 13 - fee
////                 */
////                QRegularExpressionMatch match = matchItr.next();

////                QString tx_hash = match.captured(2);

////                if (hashSet.contains(tx_hash))
////                    continue;
////                else
////                    hashSet.insert(tx_hash);

////                QJsonObject txHeader;

////                QDateTime date = QDateTime::fromString(match.captured(4));
////                qint64 date_to_secs = date.toSecsSinceEpoch();

////                txHeader.insert("tx_status", match.captured(1));
////                txHeader.insert("tx_hash", tx_hash);
////                txHeader.insert("atom", match.captured(3).split("(")[1].split(")")[0].remove("atom "));
////                txHeader.insert("network", net);
////                txHeader.insert("wallet_addr", addr);
////                txHeader.insert("date", date.toString("yyyy-MM-dd"));
////                txHeader.insert("date_to_secs", QString::number(date_to_secs));

////                int posDataBegin = match.capturedEnd();
////                int posDataEnd = result.indexOf("TX hash", posDataBegin);

////                if (posDataEnd < 0)
////                    posDataEnd = result.length();

////                QString data = result.mid(posDataBegin-2,
////                                          posDataEnd - posDataBegin + 2);

////                QRegularExpression regularData(
////                    R"(\n\t(recv|send) (\S+) (\S+) (\S+) (\S+) (\S+))", QRegularExpression::MultilineOption);
////                QRegularExpressionMatchIterator matchItrData = regularData.globalMatch(data);

////    //                    qlonglong fee = 0;

////    //                    qlonglong value = 0;

////                uint256_t fee = dap_uint256_scan_uninteger("0");
////                uint256_t value = dap_uint256_scan_uninteger("0");
////                QString value_str = "";
////                QString feeToken = "";

////                while (matchItrData.hasNext())
////                {
////                    QRegularExpressionMatch match = matchItrData.next();

////                    if (feeFlags.contains(match.captured(6)))
////                    {
////                        QString buff = match.captured(3).split("(")[1].split(")")[0];
////                        SUM_256_256(fee,
////                            dap_uint256_scan_uninteger(buff.toStdString().data()),
////                            &fee);
////                        feeToken = match.captured(4);
////    //                            fee += match.captured(2).toLongLong();
////                    }
////                    else
////                    {
////                        txHeader.insert("address", match.captured(6));
////                        txHeader.insert("status", match.captured(1) == "send" ? "Sent" : "Received");
////    //                            txHeader.insert("value", match.captured(2));
////                        txHeader.insert("token", match.captured(4));
////                        txHeader.insert("direction", match.captured(5));
////    //                            value = match.captured(2).toLongLong();
////                        value_str = match.captured(2);
////                        QString buff = match.captured(3).split("(")[1].split(")")[0];
////                        value = dap_uint256_scan_uninteger(buff.toStdString().data());
////                    }

////    //                        qDebug() << match.captured(5) << feeFlags.contains(match.captured(5));

////                }

////                SUM_256_256(value, fee, &value);

////                txHeader.insert("value", dap_chain_balance_to_coins(value));
////                txHeader.insert("fee", dap_chain_balance_to_coins(fee));
////                txHeader.insert("fee_token", feeToken);
////    //                    txHeader.insert("value", QString::number(value+fee));
////    //                    txHeader.insert("fee", QString::number(fee));

////    //                    qDebug() << "txHeader" << txHeader;

////    //                    historyObj.append(txHeader);

////                txHistory.append(txHeader);
////            }
////            docResult = processingResult("ok", "", txHistory);
////        }
////        else
////        {
////            docResult = processingResult("bad", QString(result));
////        }
//    }
//
    const QRegularExpression REGULAR_HISTORY_BEGIN = QRegularExpression(R"(^(\S+) TX hash (\S+) with atom (.+))");
    const QRegularExpression REGULAR_HISTORY_INFO_TR = QRegularExpression(R"((recv|send) (\S+) \((\S+)\) (\S+) (\S+) (.+))");
    const QRegularExpression REGULAR_HISTORY_PAY = QRegularExpression(R"(pay (\S+) \((\S+)\) fee)");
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
        auto match = REGULAR_NETWORK.match(str);

        if(!match.hasMatch())
        {
            qWarning() << "[DapGetAllWalletHistoryCommand] There may have been changes in the signature for the net commision";
            return NetCommissionInfo();
        }
        NetCommissionInfo result;
        result.value = match.captured(1);
        result.tokenName = match.captured(3);
        result.address = match.captured(4);
        return result;
    };

    auto netInfo = parseNetCommissionInfo(send_cmd(QString("%1 net -net %2 get fee").arg(CLI_PATH).arg(net)));

    if(!result.isEmpty())
    {
        QString walletAddr = "";
        QRegularExpression regularAddr(R"(History for addr (\S+):)");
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
            };

            for(int i = 0; i < size; i++)
            {
                historyList[i] = historyList[i].trimmed();
                if(historyList[i].contains(REGULAR_HISTORY_BEGIN))
                {
                    if(!txHeader.isEmpty())
                    {
                        setData();
                        txHistory.append(txHeader);
                        txHeader = QJsonObject();
                    }
                    QRegularExpressionMatch match = REGULAR_HISTORY_BEGIN.match(historyList[i]);

                    if(hashSet.contains(match.captured(2)))
                    {
                        isHashDouble = true;
                        continue;
                    }
                    else
                    {
                        hashSet.insert(match.captured(2));
                        isHashDouble = false;
                    }

                    txHeader.insert(TX_STATUS_KEY, match.captured(1));
                    txHeader.insert(TX_HASH_KEY, match.captured(2));
                    txHeader.insert(ATOM_KEY, match.captured(3));
                    txHeader.insert(NETWORK_KEY, net);
                    txHeader.insert(WALLET_NAME_KEY, walletAddr);
                    txHeader.insert(VALUE_KEY, "0.0");
                    txHeader.insert(TOKEN_KEY, netInfo.tokenName);
                    txHeader.insert(FEE_TOKEN_KEY, netInfo.tokenName);
                    txHeader.insert(FEE_KEY, "0.0");
                    txHeader.insert(FEE_NET_KEY, "0.0");
                    txHeader.insert(M_VALUE_KEY, "0.0");

                    // The next line contains the date, so we immediately go there
                    QDateTime date = QDateTime::fromString(historyList[++i]);
                    qint64 dateToSecs = date.toSecsSinceEpoch();
                    txHeader.insert(DATA_KEY, date.toString("yyyy-MM-dd"));
                    txHeader.insert(DATE_TO_SECS_KEY, QString::number(dateToSecs));
                    continue;
                }
                if(historyList[i].contains(REGULAR_HISTORY_INFO_TR) && !isHashDouble)
                {
                    QRegularExpressionMatch match = REGULAR_HISTORY_INFO_TR.match(historyList[i]);
                    if(!match.hasMatch())
                    {
                        continue;
                    }
                    HistoryData data(match.captured(1), match.captured(2), match.captured(4), match.captured(5), match.captured(6));
                        // Validator commission
                    if(match.captured(6).contains(REWARD_HISTORY))
                    {
                        if(!dataTransaction.contains(typeHistoryData::REWARD))
                        {
                            dataTransaction.insert(typeHistoryData::REWARD, data);
                        }
                    }
                    else if(match.captured(6).contains(TYPE_COMMISSION))
                    {
                        if(!dataTransaction.contains(typeHistoryData::VALIDATOR))
                        {
                            dataTransaction.insert(typeHistoryData::VALIDATOR, data);
                        }
                    }
                    else if (match.captured(6).contains(TYPE_M_TRANSACTION))
                    {
                        if(!dataTransaction.contains(typeHistoryData::STATE_LOCK))
                        {

                            dataTransaction.insert(typeHistoryData::STATE_LOCK, data);
                        }
                    }
                    else if (match.captured(6).contains(REGULAR_WALLET_ADDRESS))
                    {
                        // Network commission
                        if(match.captured(6) == netInfo.address)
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
                    else if (match.captured(6) == "null")
                    {
                        if(!dataTransaction.contains(typeHistoryData::NULL_ADDR))
                        {
                            dataTransaction.insert(typeHistoryData::NULL_ADDR, data);
                        }
                    }
                    else if (match.captured(6) == "emission")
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
                            if(match.captured(6) == key)
                            {
                                if(!dataTransaction.contains(typeHistoryData::SOME_SERVICE_PAY))
                                {
                                    dataTransaction.insert(typeHistoryData::SOME_SERVICE_PAY, data);
                                }
                            }
                        }
                    }
                }
                else if(historyList[i].contains(REGULAR_HISTORY_PAY) && !isHashDouble)
                {
                    QRegularExpressionMatch match = REGULAR_HISTORY_PAY.match(historyList[i]);
                    if(!match.hasMatch())
                    {
                        continue;
                    }
                    HistoryData data("", match.captured(2), "", "", "");
                    dataTransaction.insert(typeHistoryData::FEE_REWARD, data);
                }

                if(i == size - 1)
                {
                    setData();
                    txHistory.append(txHeader);
                }
            }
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
        if(result.contains("transaction: hash:") || result.contains("transaction: (emit) hash:") || result.contains("transaction: hash")){
            obj.insert("string", result.simplified());
            docResult = processingResult("ok", "", obj);
        }else{
            docResult = processingResult("bad", result);
        }
    }else{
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

            for(QString data : resultSplit)
            {
                QStringList dataList = data.split("\n");

                QJsonObject obj;
                obj.insert("hash",dataList[0].remove(" ==").simplified());
                dataList.removeAt(0);

                for(QString str : dataList)
                {
                    str.remove("\r");
                    str.remove(" ");
                    if(str.isEmpty())
                        continue;

                    if(str.contains("node_addr"))
                    {
                        str.remove("node_addr:");
                        obj.insert("node_addr",str);
                    }
                    else
                    {
                        QStringList data = str.split(":");
                        obj.insert(data[0],data[1]);
                    }
                }
                arrOrders.append(obj);
            }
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
        QString command = QString("%1 net list").arg(CLI_PATH);

        QString result = send_cmd(command);

        if (!result.contains("Socket connection err") &&
            result.contains("Networks:"))
        {
            result.remove(' ');
            result.remove('\r');
            result.remove('\t');
            result.remove("Networks:");
            if(!(result.isEmpty() || result.isNull() || result.contains('\'')))
                netList = result.split('\n', QString::SkipEmptyParts);
        }
        else
        {
            qWarning() << "Net list ERROR! Result:" << result;
            docResult = processingResult("bad", result);
            return docResult;
        }
    }
    else
        netList.append(network);

    QJsonObject feeNetworks;

    for(const QString &net : qAsConst(netList))
    {
        QString command = QString("%1 net -net %2 get fee").arg(CLI_PATH).arg(net);
        QString result = send_cmd(command);


        QJsonObject objRes;

        //TODO: need add serrvice fee, but it not completed

        QRegularExpression regular(
            R"(Fees on (.+) network:\r?\n\t Network: (.+) \((.+)\) (.+) Addr: (.+)\r?\nValidator fee: \r?\n\t MIN: (.+) \((.+)\) (.+)\r?\n\t MAX: (.+) \((.+)\) (.+)\r?\n\t Average: (.+) \((.+)\) (.+) \r?\n\t Median: (.+) \((.+)\) (.+) )");
        QRegularExpressionMatch match = regular.match(result);

        objRes.insert("network", net);
    //    qDebug()<< match.lastCapturedIndex();

        if(match.hasMatch() && match.lastCapturedIndex() == 17)
        {
            QJsonObject objNet;

            objNet.insert("fee_coins", match.captured(2).simplified());
            objNet.insert("fee_datoshi", match.captured(3).simplified());
            objNet.insert("fee_ticker", match.captured(4).simplified());
            objNet.insert("fee_addr", match.captured(5).simplified());

            objRes.insert("network_fee", objNet);

            QJsonObject objValidator;

            objValidator.insert("min_fee_coins", match.captured(6).simplified());
            objValidator.insert("min_fee_datoshi", match.captured(7).simplified());
            objValidator.insert("max_fee_coins", match.captured(9).simplified());
            objValidator.insert("max_fee_datoshi", match.captured(10).simplified());

            QString average_fee_coins = match.captured(12);
            objValidator.insert("average_fee_coins", average_fee_coins == "0.0" ? "0.05" : match.captured(12));
            objValidator.insert("average_fee_datoshi", average_fee_coins == "0.0" ? "50000000000000000" : match.captured(13));

            QString median_fee_coins = match.captured(15);
            objValidator.insert("median_fee_coins", median_fee_coins == "0.0" ? "0.05" : match.captured(15));
            objValidator.insert("median_fee_datoshi", median_fee_coins == "0.0" ? "50000000000000000" : match.captured(16));

            objValidator.insert("fee_ticker", match.captured(17).simplified());
            objRes.insert("validator_fee", objValidator);

            feeNetworks.insert(net, objRes);
        }
        else
            return docResult = processingResult("bad", result);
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
    QString result = send_cmd(command);

    QJsonDocument docResult;

    QRegularExpression rx(R"***(^Network "(\S+)" has state (\S+) \(target state (\S*)\), .*cur node address ([A-F0-9]{4}::[A-F0-9]{4}::[A-F0-9]{4}::[A-F0-9]{4}))***");
    QRegularExpressionMatch match = rx.match(result);
    if (!match.hasMatch()) {
        return docResult = processingResult("bad", "", result);
    }

    QJsonObject resultObj({
                                {"state"              , match.captured(2)},
                                {"target_state"       , match.captured(3)},
                                {"node_address"       , match.captured(4)}
                            });

    // ---------- Links count ----------------
    QRegularExpression rxLinks(R"(\), active links (\d+) from (\d+),)");
    match = rxLinks.match(result);
    if (!match.hasMatch()) {
        return docResult = processingResult("ok", "", resultObj);
    }

    resultObj.insert("active_links_count", match.captured(1));
    resultObj.insert("links_count"       , match.captured(2));

    return docResult = processingResult("ok", "", resultObj);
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

    QRegularExpression regular(R"(has id (\S+))");
    QRegularExpressionMatch match = regular.match(result);

    if(match.hasMatch())
    {
        objRes.insert("network", net);
        objRes.insert("id", match.captured(1).simplified());

        docResult = processingResult("ok", "", objRes);
    }
    else
    {
        docResult = processingResult("bad", result);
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
