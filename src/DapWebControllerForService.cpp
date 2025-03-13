#include "DapWebControllerForService.h"
#include "handlers/DapAbstractCommand.h"
#include <QMetaEnum>
#include "DapDashboardPathDefines.h"
#include "QtConcurrent/QtConcurrent"

DapWebControllerForService::DapWebControllerForService(QObject *parent)
    : DapWebControll{parent}
{
}

void DapWebControllerForService::respondFromServise(const QVariant& result)
{
    QJsonDocument replyDoc = QJsonDocument::fromJson(result.toByteArray());
    QJsonObject replyObj = replyDoc.object();
    if(!replyObj.contains(WEB3_KEY))
    {
        return;
    }
    QString strId = replyObj[WEB3_KEY].toString();
    int id = strId.toInt();
    QJsonDocument doc;
    if(replyObj.contains(ERROR_KEY))
    {
        auto error = replyObj[ERROR_KEY];
        qDebug() << "[Web3] The response came with an error id: " << strId;
        if(error.isString())
        {
            QString message = error.toString();
            qDebug() << "[Web3] message: " << message;
            doc = _cmdController->processingResult("bad", message);
        }
        else
        {
            auto errorObject = error.toObject();
            qDebug() << "[Web3] message: " << errorObject;
            doc = _cmdController->processingResult("bad", "", errorObject);
        }
    }
    else if(replyObj[RESULT_KEY].isArray())
    {
        qDebug() << "[Web3] Status OK id: " << strId;
        doc = _cmdController->processingResult("ok", "", replyObj[RESULT_KEY].toArray());
    }
    else if(replyObj[RESULT_KEY].isObject())
    {
        qDebug() << "[Web3] Status OK id: " << strId;
        doc = _cmdController->processingResult("ok", "", replyObj[RESULT_KEY].toObject());
    }
    else if(replyObj[RESULT_KEY].isString())
    {
        qDebug() << "[Web3] Status OK id: " << strId;
        doc = _cmdController->processingResult("ok", "", replyObj[RESULT_KEY].toString());
    }

    _tcpServer->sendResponce(doc.toJson(), id);
}

void DapWebControllerForService::sendSignalToService(const QString& commandName, const QVariant& args)
{
    if(!m_servicePool)
    {
        qWarning() << "[Web3] An error occurred while initializing the service";
        return;
    }
    if(!m_serviceSignals.contains(commandName))
    {
        return;
    }

    QtConcurrent::run([this, commandName, args]{

        for(auto& service: *m_servicePool)
        {
            if(m_serviceSignals[commandName] != service->getName())
            {
                continue;
            }

            service->replyToClient(args);
        }
    });
}

void DapWebControllerForService::setCommandList(QMap<QString, DapAbstractCommand*>* commanList)
{
    m_servicePool = commanList;

    if(m_servicePool->isEmpty())
    {
        qWarning() << "[Web3] An error occurred while initializing the service";
    }

    for(auto& service: m_listCommand)
    {
        Q_ASSERT_X(m_servicePool->contains(service),QString("[Web3] Service %1 not found").arg(service).toStdString().c_str(),"");
        DapAbstractCommand* command = (*m_servicePool)[service];
        connect(command, &DapAbstractCommand::dataGetedSignal, this, &DapWebControllerForService::respondFromServise);
    }
}

void DapWebControllerForService::clientRequest(QString req, int idUser)
{
    QJsonDocument doc;

    QStringList questionList = req.split("/?");
    if(questionList.length() <= 1)
    {
        qWarning() << "[Web3] Can't parse request" << req;
        doc = _cmdController->processingResult("bad", "Invalid reqeust");
        _tcpServer->sendResponce(doc.toJson(), idUser);
        return;
    }
    QString url_string = questionList[1].split(" HTTP")[0];
    if(questionList[0].trimmed() != "GET")
    {
        return;
    }

    /// block fo log
    {
        QStringList listForLog = questionList[1].split("\n");
        QStringList listRequest = url_string.split("&");
        QString queryLog = "Query:";
        for(auto& str: listRequest)
        {
            if(!str.contains("id"))
            {
                queryLog += QString(" " + str);
            }
        }
        qDebug() << queryLog;

        for(auto& str: listForLog)
        {
            if(str.contains("Host") || str.contains("User-Agent"))
            {
                qDebug() << "[Web3] Call Details " << str;
            }
        }
    }

    QUrlQuery query(url_string.replace("%", " "));

    QString method = query.queryItemValue("method");

    QStringList list = req.split("\n", QString::SkipEmptyParts);

    if(query.isEmpty())
    {
        qWarning() << "[Web3] Empty request" << list.at(0);
        doc = _cmdController->processingResult("ok", "","Empty request. That is all right. I am here.");
        _tcpServer->sendResponce(doc.toJson(), idUser);
    }
    else if (method.isEmpty())
    {
        qWarning() << "[Web3] Method not specified" << list.at(0);
        doc = _cmdController->processingResult("bad", "","You must specify the method");
        _tcpServer->sendResponce(doc.toJson(), idUser);
    }
    else
    {
        // get site name
        QRegularExpression regex(R"(Origin: ([a-zA-Z\:\/\-\.]+))");
        QRegularExpressionMatch match = regex.match(req);
        QString site = match.captured(1);

        if(site.isEmpty()) {
            if(_tcpServer->isLoopback(idUser) == true)
                site = "localhost";
            else {
                site = "undefined";
                qDebug() << "[Web3] Request with unknown site name: " << req;
            }
        }

        // check site in the blocklist
        bool blocked = isBlocked(site);
        if(blocked == true) {
            qDebug() << "request from " << site << " was blocked";
            _tcpServer->ignoreIt(idUser);
            return;
        }

        if(method == "Connect"){
            if(s_connectFrontendStatus)
            {
                qDebug() << "[Web3] Sending a signal to gui.";
                emit signalConnectRequest(site, idUser);
                return;
            }
            else
            {
                doc = _cmdController->processingResult("bad", "The request cannot be processed. User is offline.");
                return;
            }
        }
        else
        {

            QString walletName, net, addr, value, tokenName, id, hashTx, certType,
                certName, timeStaking, reinvest, stakeNoBaseFlag = "", srv_uid, unit,
                categoryCert, direction, price_min, price_max, expires, ext, region, continent,
                chain, ip, jsonArray, port, units, pr_hash, cl_hash, question, voteOptions, expire, maxVotesCount,
                delegatedKeyRequired, voteChangingAllowed, optionIdx,
                idQueue, addParam, type, tokenFrom, tokenTo, valueMin, valueMax, tax;

            id                      = query.queryItemValue("id");

            walletName              = query.queryItemValue("walletName").isEmpty() ? query.queryItemValue("nameWallet")
                                                                      : query.queryItemValue("walletName");
            addr                    = query.queryItemValue("toAddr").isEmpty() ? query.queryItemValue("addr")
                                                            : query.queryItemValue("toAddr");
            net                     = query.queryItemValue("net");
            value                   = query.queryItemValue("value");
            tokenName               = query.queryItemValue("tokenName");
            hashTx                  = query.queryItemValue("hashTx");
            certType                = query.queryItemValue("certType");
            certName                = query.queryItemValue("certName");
            timeStaking             = query.queryItemValue("timeStaking");
            reinvest                = query.queryItemValue("reinvest");
            stakeNoBaseFlag         = query.queryItemValue("-no_base_tx");
            srv_uid                 = query.queryItemValue("srv_uid");
            unit                    = query.queryItemValue("unit");
            categoryCert            = query.queryItemValue("categoryCert");
            direction               = query.queryItemValue("direction");
            price_min               = query.queryItemValue("price_min");
            price_max               = query.queryItemValue("price_max");
            expires                 = query.queryItemValue("expires");
            ext                     = query.queryItemValue("ext");
            region                  = query.queryItemValue("region");
            continent               = query.queryItemValue("continent");
            chain                   = query.queryItemValue("chain");
            ip                      = query.queryItemValue("ip");
            jsonArray               = query.queryItemValue("jsonArray");
            port                    = query.queryItemValue("port");
            units                   = query.queryItemValue("units");
            pr_hash                 = query.queryItemValue("pr_hash");
            cl_hash                 = query.queryItemValue("cl_hash");

            question                = query.queryItemValue("question");
            voteOptions             = query.queryItemValue("voteOptions");
            expire                  = query.queryItemValue("expire");
            maxVotesCount           = query.queryItemValue("maxVotesCount");
            delegatedKeyRequired    = query.queryItemValue("delegatedKeyRequired");
            voteChangingAllowed     = query.queryItemValue("voteChangingAllowed");

            optionIdx               = query.queryItemValue("optionIdx");

            idQueue                 = query.queryItemValue("idQueue");
            addParam                = query.queryItemValue("addParam");
            type                    = query.queryItemValue("type");

            tokenFrom               = query.queryItemValue("tokenFrom");
            tokenTo                 = query.queryItemValue("tokenTo");

            valueMin                = query.queryItemValue("valueMin");
            valueMax                = query.queryItemValue("valueMax");
            tax                     = query.queryItemValue("tax");

            auto isEmptyParam = [&](const QString& value, const QString& nameValue) -> bool
            {
                if(value.isEmpty())
                {
                    QString message = QString("The required <%1> parameter is missing.").arg(nameValue);
                    doc = _cmdController->processingResult("bad", "", message);
                    _tcpServer->sendResponce(doc.toJson(), idUser);
                    return false;
                }
                return true;
            };

            if((!s_id.isEmpty() && (s_id.indexOf(id) != -1)) || m_commandListWithoutId.contains(method))
            {
                int mode = DapNodeMode::getNodeMode();
                QString nodeMode = (DapNodeMode::NodeMode)DapNodeMode::getNodeMode() == DapNodeMode::LOCAL ? Dap::NodeMode::LOCAL_MODE : Dap::NodeMode::REMOTE_MODE;
                QStringList args;
                int methodInt = MetaEnum.keyToValue(method.toUtf8());
                switch (methodInt)
                {
                case GetWallets:
                {
                    args << Dap::DashboardDefines::DashboardStorage::WALLET_PATH << Dap::DashboardDefines::DashboardStorage::WALLET_NODE_PATH;
                }
                break;
                case GetNetworks:
                case GetVersions:
                    break;
                case GetMempoolList:
                    args << net << addr << chain;
                    break;
                case GetTransactions:
                    args << net << addr;
                    break;
                case GetDataWallet:
                    args << walletName 
                    << Dap::DashboardDefines::DashboardStorage::WALLET_PATH << Dap::DashboardDefines::DashboardStorage::WALLET_NODE_PATH;
                    break;
                case GetFee:
                case GetNetId:
                case GetListKeys:
                case NodeDump:
                case NodeList:
                case GetNodeNetState:
                    args << net;
                    break;
                case CondTxCreate:
                {
                    if(mode)
                    {
                        isNotSupported(method, QString::number(idUser));
                        return;
                    }
                    if(!isValidValue(value, idUser))
                    {
                        return;
                    }
                    args << net << tokenName << walletName << certName << value << unit << srv_uid;
                }
                    break;
                case SendTransaction:
                {
                    if(mode)
                    {
                        isNotSupported(method, QString::number(idUser));
                        return;
                    }
                    if(!isValidValue(value, idUser))
                    {
                        return;
                    }
                    args << net << walletName << addr << tokenName << value;
                }

                    break;
                case GetLedgerTxHash:
                    args << net << hashTx;
                    break;
                case CreateCertificate:
                    if(mode)
                    {
                        isNotSupported(method, QString::number(idUser));
                        return;
                    }
                    args << "2" << certName << certType << categoryCert;
                    break;
                case CreateOrder:
                {
                    if(mode)
                    {
                        isNotSupported(method, QString::number(idUser));
                        return;
                    }
                    QStringList resultParams = {
                        "network", net,
                        "direction", direction,
                        "srv_uid", srv_uid,
                        "price", value,
                        "price_unit", unit,
                        "price_token", tokenName,
                        "units", units,
                        "node_addr", addr,
                        "cert", certName,
                        "region", region,
                        "continent", continent,
                        "ext", ext,
                        "expires", expires,
                        "tx_cond", hashTx
                    };
                    args << resultParams;
                }
                    break;
                case GetMempoolTxHash:
                    args << net << hashTx;
                    break;
                case GetOrdersList:
                {
                    QStringList resultParams = {
                        "net", net,
                        "direction", direction,
                        "srv_uid", srv_uid,
                        "unit", unit,
                        "tokenName", tokenName,
                        "price_min", price_min,
                        "price_max", price_max
                    };
                    args << resultParams;              
                }
                    break;
                case GetCertificates:
                {
                    if(mode)
                    {
                        isNotSupported(method, QString::number(idUser));
                        return;
                    }

                    args << "9" << categoryCert;
                    break;
                }
                case StakeLockHold:
                {
                    if(mode)
                    {
                        isNotSupported(method, QString::number(idUser));
                        return;
                    }
                    if(!isValidValue(value, idUser))
                    {
                        return;
                    }
                    args << net << walletName << timeStaking << tokenName << value << reinvest;
                }
                    break;
                case GetNodeIP:
                    args << net << addr << jsonArray;
                    break;
                case GetNodeStatus:
                    args << s_nodeStatus;
                    break;
                case StakeLockTake:
                {
                    if(mode)
                    {
                        isNotSupported(method, QString::number(idUser));
                        return;
                    }

                    args << net << walletName << hashTx;
                    break;
                }
                case TxCreateJson:
                {
                    if(mode)
                    {
                        isNotSupported(method, QString::number(idUser));
                        return;
                    }
                    args << list;
                    break;
                }
                case NodeAdd:
                {
                    if(mode)
                    {
                        isNotSupported(method, QString::number(idUser));
                        return;
                    }
                    args << net << addr << ip << port;
                    break;
                }
                case GetServiceLimits:
                {
                    if(mode)
                    {
                        isNotSupported(method, QString::number(idUser));
                        return;
                    }
                    args << net << srv_uid << pr_hash << cl_hash;
                    break;
                }
                case VotingCreate:
                {
                    if(mode)
                    {
                        isNotSupported(method, QString::number(idUser));
                        return;
                    }
                    QStringList resultParams;
                    if(!isEmptyParam(net, "net") || !isEmptyParam(walletName, "walletName")
                        || !isEmptyParam(question, "question") || !isEmptyParam(voteOptions, "voteOptions"))
                    {
                        return;
                    }
                    resultParams.append("net");
                    resultParams.append(net);

                    resultParams.append("walletName");
                    resultParams.append(walletName);

                    resultParams.append("question");
                    resultParams.append(question);

                    resultParams.append("voteOptions");
                    resultParams.append(voteOptions);

                    if(!expire.isEmpty())
                    {
                        resultParams.append("expire");
                        resultParams.append(expire);
                    }

                    if(!maxVotesCount.isEmpty())
                    {
                        resultParams.append("maxVotesCount");
                        resultParams.append(maxVotesCount);
                    }

                    if(!delegatedKeyRequired.isEmpty())
                    {
                        resultParams.append("delegatedKeyRequired");
                        resultParams.append(delegatedKeyRequired);
                    }

                    if(!voteChangingAllowed.isEmpty())
                    {
                        resultParams.append("voteChangingAllowed");
                        resultParams.append(voteChangingAllowed);
                    }

                    args << resultParams;
                }
                    break;
                case VotingVote:
                {
                    if(mode)
                    {
                        isNotSupported(method, QString::number(idUser));
                        return;
                    }
                    if(!isEmptyParam(net, "net") || !isEmptyParam(walletName, "walletName")
                        || !isEmptyParam(hashTx, "hashTx") || !isEmptyParam(optionIdx, "optionIdx"))
                    {
                        return;
                    }
                    QStringList resultParams;
                    resultParams.append("net");
                    resultParams.append(net);

                    resultParams.append("walletName");
                    resultParams.append(walletName);

                    resultParams.append("hash");
                    resultParams.append(hashTx);

                    resultParams.append("optionIdx");
                    resultParams.append(optionIdx);

                    if(!certName.isEmpty())
                    {
                        resultParams.append("cert");
                        resultParams.append(certName);
                    }

                    args << resultParams;
                }
                    break;
                case VotingList:
                {
                    if(!isEmptyParam(net, "net"))
                    {
                        return;
                    }
                    args << net;
                }

                    break;
                case VotingDump:
                {
                    if(!isEmptyParam(net, "net") || !isEmptyParam(hashTx, "hashTx"))
                    {
                        return;
                    }
                    args << net << hashTx;
                }
                    break;
                case RemoveItemQueue:
                {
                    if(mode)
                    {
                        isNotSupported(method, QString::number(idUser));
                        return;
                    }
                    QStringList resultParams;
                    resultParams.append("network");
                    resultParams.append(net);

                    resultParams.append("wallet");
                    resultParams.append(walletName);

                    resultParams.append("idQueue");
                    resultParams.append(idQueue);

                    resultParams.append("addParam");
                    resultParams.append(addParam);


                    // single | all
                    resultParams.append("typeRemove");
                    resultParams.append(type);
                    args << resultParams;
                }
                    break;
                case GetQueueHash:
                {
                    QStringList resultParams;
                    resultParams.append("network");
                    resultParams.append(net);

                    resultParams.append("wallet");
                    resultParams.append(walletName);

                    resultParams.append("idQueue");
                    resultParams.append(idQueue);

                    args << resultParams;
                }
                    break;
                case DexOrderPurchase:
                {
                    if(mode)
                    {
                        isNotSupported(method, QString::number(idUser));
                        return;
                    }
                    args << hashTx << net << walletName << value;
                }
                    break;
                case GetDexOrderList:
                {
                    isNotSupported(method, QString::number(idUser));
                    return;
                }
                    break;
                case GetDexPairs:
                {
                    isNotSupported(method, QString::number(idUser));
                    return;
                }
                    break;
                case GetDexPairRate:
                {
                    isNotSupported(method, QString::number(idUser));
                    return;

                    args << net << tokenFrom << tokenTo;
                }
                break;
                case CreateOrderValidator:
                {
                    if(mode)
                    {
                        isNotSupported(method, QString::number(idUser));
                        return;
                    }
                    args << net << valueMin << valueMax << tax << certName;
                }
                break;
                case CreateOrderStaker:
                {
                    if(mode)
                    {
                        isNotSupported(method, QString::number(idUser));
                        return;
                    }
                    args << net << walletName << value << tax;
                    if(!addr.isEmpty())
                    {
                        args << addr;
                    }
                }
                break;
                default:
                    qWarning()<<"Unknown request";
                    doc = _cmdController->processingResult("bad", "Unknown request: " + method);
                    break;
                }
                args << Dap::CommandParamKeys::NODE_MODE_KEY << nodeMode;
                args << WEB3_KEY << QString::number(idUser);

                qDebug() << "[Web3] Responce method: " + method + " id: " + QString::number(idUser);

                sendSignalToService(method, args);
                return;
            }
            else
            {
                qWarning()<<"[Web3] Incorrect id";
                doc = _cmdController->processingResult("bad", "Incorrect id");
                _tcpServer->sendResponce(doc.toJson(), idUser);
            }
        }
    }
    qDebug() << "[Web3] There's been some kind of mistake.";
    {
        QJsonObject object = doc.object();
        if(object.contains("status"))
        {
            qDebug() << "[Web3] Responce method: " + method + " status: " + object["status"].toString();
        }

        if(object.contains("errorMsg"))
        {
            qDebug() << "[Web3] Responce method: " + method + " errorMsg: " + object["errorMsg"].toString();
        }
    }
}

bool DapWebControllerForService::isValidValue(const QString& value, const int idUser)
{
    QString tmpVal = value.trimmed();
    QRegularExpression regularValue = QRegularExpression(R"(^(.\d+)$)");
    auto matchVal = regularValue.match(tmpVal);
    if(matchVal.hasMatch())
    {
        return true;
    }
    QRegularExpression regularExpValue = QRegularExpression(R"([0-9\.]{2,74}e\+[0-9]{1,5})");
    auto matchExp = regularExpValue.match(tmpVal);
    if(matchExp.hasMatch())
    {
        return true;
    }
    QJsonDocument doc;
    doc = _cmdController->processingResult("bad", "","Invalid value was entered.");
    _tcpServer->sendResponce(doc.toJson(), idUser);
    return false;
}

void DapWebControllerForService::isNotSupported(QString method, QString id)
{
    QJsonObject obj;
    obj.insert(WEB3_KEY, id);
    obj.insert(ERROR_KEY, QString("Command: '" + method + "' is not supported. "));

    QJsonDocument doc(obj);
    respondFromServise(doc.toJson());
}
