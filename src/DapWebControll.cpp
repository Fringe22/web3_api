#include "DapWebControll.h"

DapWebControll::DapWebControll(QObject *parent)
    : QObject{parent},
      MetaObject(this->staticMetaObject),
      MetaEnum(MetaObject.enumerator(MetaObject.indexOfEnumerator("Commands")))
{
    s_connectFrontendStatus = false;
    s_nodeStatus = "Service Initialization";

    _cmdController = new DapCommandController(s_nodeStatus);

    _tcpServer = new DapWebServerController();
    connect(_tcpServer, &DapWebServerController::rcvClientRequest, this, &DapWebControll::clientRequest);

//    QJsonArray arr;
//    arr.append("C236::9C05::3396::36EA");
//    arr.append("698F::52EC::2CF9::1512");
//    arr.append("9C5D::DAE1::1E79::71A9");
//    arr.append("38D9::05EE::4B6F::5C79");
//    arr.append("626B::DBB6::19DF::C372");

//    QJsonDocument doc;
//    doc.setArray(arr);

//    qDebug()<<doc.toJson();
//    _cmdController->getNodeIP("Backbone", "", doc.toJson());
//    QJsonDocument doc = _cmdController->getNetId("raiden");
//    QString fee = doc.object()["data"].toObject()["validator fee"].toObject()["average fee datoshi"].toString();
//    qDebug()<<"";
}

QString DapWebControll::getRandomString()
{
   QString possibleCharacters("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789");
   int randomStringLength = 8;
   QString randomString;
   for(int i=0; i<randomStringLength; ++i)
   {
       int index = QRandomGenerator::global()->bounded(0, possibleCharacters.length());
       QChar nextChar = possibleCharacters.at(index);
       randomString.append(nextChar);
   }
   return randomString;
}

QString DapWebControll::getNewId()
{
    dap_chain_hash_fast_t l_hash_cert_pkey;
    QString id = getRandomString();
    dap_hash_fast(id.constData(), id.size(), &l_hash_cert_pkey);
    char *l_cert_pkey_hash_str = dap_chain_hash_fast_to_str_new(&l_hash_cert_pkey);
    QString result = QString::fromLatin1(l_cert_pkey_hash_str);
    DAP_DEL_Z(l_cert_pkey_hash_str)
    return result;
}

void DapWebControll::clientRequest(QString req, int idUser)
{
    QJsonDocument doc;

    QStringList questionList = req.split("/?");
    if(questionList.length() <= 1)
    {
       qWarning() << "Can't parse request" << req;
       doc = _cmdController->processingResult("bad", "Invalid reqeust");
       _tcpServer->sendResponce(doc.toJson(), idUser);
       return;
    }
    QString url_string = questionList[1].split(" HTTP")[0];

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
               qDebug() << "Call Details " << str;
           }
       }
    }

    QUrlQuery query(url_string);

    QString method = query.queryItemValue("method");

    QStringList list = req.split("\n", Qt::SkipEmptyParts);

    if(query.isEmpty())
    {
       qWarning() << "Empty request" << list.at(0);
       doc = _cmdController->processingResult("ok", "","Empty request. That is all right. I am here.");
    }
    else if (method.isEmpty())
    {
       qWarning() << "Method not specified" << list.at(0);
       doc = _cmdController->processingResult("bad", "","You must specify the method");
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
                qDebug() << "Request with unknown site name: " << req;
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
            if(s_connectFrontendStatus){
                emit signalConnectRequest(site, idUser);
                return;
            }else{
                doc = _cmdController->processingResult("bad", "The request cannot be processed. User is offline.");
                return;
            }
        }else{

            QString walletName, net, addr, value, tokenName, id, hashTx, certType,
                    certName, timeStaking, reinvest, stakeNoBaseFlag = "", srv_uid, unit,
                    categoryCert, direction, price_min, price_max, expires, ext, region, continent,
                    chain, ip, jsonArray, port, units, pr_hash, cl_hash;

            id              = query.queryItemValue("id");

            walletName      = query.queryItemValue("walletName").isEmpty() ? query.queryItemValue("nameWallet")
                                                                      : query.queryItemValue("walletName");
            addr            = query.queryItemValue("toAddr").isEmpty() ? query.queryItemValue("addr")
                                                            : query.queryItemValue("toAddr");
            net             = query.queryItemValue("net");
            value           = query.queryItemValue("value");
            tokenName       = query.queryItemValue("tokenName");
            hashTx          = query.queryItemValue("hashTx");
            certType        = query.queryItemValue("certType");
            certName        = query.queryItemValue("certName");
            timeStaking     = query.queryItemValue("timeStaking");
            reinvest        = query.queryItemValue("reinvest");
            stakeNoBaseFlag = query.queryItemValue("-no_base_tx");
            srv_uid         = query.queryItemValue("srv_uid");
            unit            = query.queryItemValue("unit");
            categoryCert    = query.queryItemValue("categoryCert");
            direction       = query.queryItemValue("direction");
            price_min       = query.queryItemValue("price_min");
            price_max       = query.queryItemValue("price_max");
            expires         = query.queryItemValue("expires");
            ext             = query.queryItemValue("ext");
            region          = query.queryItemValue("region");
            continent       = query.queryItemValue("continent");
            chain           = query.queryItemValue("chain");
            ip              = query.queryItemValue("ip");
            jsonArray       = query.queryItemValue("jsonArray");
            port            = query.queryItemValue("port");
            units            = query.queryItemValue("units");
            pr_hash         = query.queryItemValue("pr_hash");
            cl_hash         = query.queryItemValue("cl_hash");

            if(!s_id.isEmpty() && (s_id.indexOf(id) != -1)){

                switch (MetaEnum.keyToValue(method.toUtf8())) {
                case GetNetworks:        doc = _cmdController->getNetworks(); break;
                case GetWallets:         doc = _cmdController->getWallets(); break;
                case GetDataWallet:      doc = _cmdController->getDataWallets(walletName); break;
                case SendTransaction:    doc = _cmdController->sendTransaction(walletName, addr, value, tokenName, net); break;
                case GetTransactions:    doc = _cmdController->getTransactions(addr, net); break;
                case TxCreateJson:       doc = _cmdController->sendJsonTransaction(list); break;
                case GetLedgerTxHash:    doc = _cmdController->getLedgetTxHash(hashTx, net); break;
                case GetLedgerTxListAll: doc = _cmdController->getLedgetTxListAll(net); break;
                case GetCertificates:    doc = _cmdController->getCertificates(categoryCert); break;
                case CreateCertificate:  doc = _cmdController->createCertificate(certType, certName,categoryCert); break;
                case StakeLockTake:      doc = _cmdController->stakeLockTake(walletName, net, hashTx); break;
                case StakeLockHold:      doc = _cmdController->stakeLockHold(tokenName, walletName, timeStaking, net, value, reinvest, stakeNoBaseFlag); break;
                case GetMempoolList:     doc = _cmdController->getMempoolList(net, addr, chain); break;
                case GetMempoolTxHash:   doc = _cmdController->getMempoolTxHash(net, hashTx); break; //need datum hash
                case CondTxCreate:       doc = _cmdController->createCondTx(net, tokenName, walletName, certName, value, unit, srv_uid); break;
                case GetOrdersList:      doc = _cmdController->getOrdersList(net, direction, srv_uid, unit, tokenName, price_min, price_max); break;
                case CreateOrder:        doc = _cmdController->createOrder(net, direction, srv_uid, value, unit, tokenName, addr, hashTx, expires, certName, ext, region, continent, units); break;
                case GetNodeStatus:      doc = _cmdController->getNodeStatus(); break;
                case GetVersions:        doc = _cmdController->getVersions(); break;
                case NodeAdd:            doc = _cmdController->nodeAdd(net, addr, ip, port); break;
                case GetNodeIP:          doc = _cmdController->getNodeIP(net, addr, jsonArray); break;
                case NodeDump:           doc = _cmdController->nodeDump(net); break;
                case GetNodeNetState:    doc = _cmdController->getNodeNetState(net); break;
                case GetFee:             doc = _cmdController->getFee(net); break;
                case GetListKeys:        doc = _cmdController->getListKeys(net); break;
                case GetNetId:           doc = _cmdController->getNetId(net); break;
                case GetServiceLimits:   doc = _cmdController->getServiceLimits(net, pr_hash, cl_hash, srv_uid); break;
                default:
                    qWarning()<<"Unknown request";
                    doc = _cmdController->processingResult("bad", "Unknown request: " + method);
                    break;
                }
            }else{
                qWarning()<<"Incorrect id";
                doc = _cmdController->processingResult("bad", "Incorrect id");
            }
        }
    }
    {
        QJsonObject object = doc.object();
        if(object.contains("status"))
        {
            qDebug() << "Responce method: " + method + " status: " + object["status"].toString();
        }

        if(object.contains("errorMsg"))
        {
            qDebug() << "Responce method: " + method + " errorMsg: " + object["errorMsg"].toString();
        }
    }
    _tcpServer->sendResponce(doc.toJson(), idUser);
}

void DapWebControll::rcvAccept(bool accept, int index)
{
    if(_tcpServer->isContainsId(index))
    {
        QJsonDocument doc;
        if(accept){
            QString newId = getNewId();
            s_id.append(newId);
            QJsonObject obj;
            obj.insert("id", newId);
            doc = _cmdController->processingResult("ok", "", obj);
            _tcpServer->sendResponce(doc.toJson(), index);
        }else {
            auto docResult = _cmdController->processingResult("bad", "Connection denied.");
            _tcpServer->sendResponce(docResult.toJson(), index);
        }
    }
}

void DapWebControll::parseBlockList(QString str)
{
    blockListMutex.lock();
    blockWebList = str.split(";");
    blockListMutex.unlock();
}

bool DapWebControll::isBlocked(QString site)
{
    int index;

    blockListMutex.lock();
    index = blockWebList.indexOf(site);
    blockListMutex.unlock();

    return index < 0 ? false : true;
}


void DapWebControll::rcvFrontendConnectStatus(bool status)
{
    s_connectFrontendStatus = status;
    if(!status) s_id.clear();
}

void DapWebControll::rcvNodeStatus(QVariant nodeStatus)
{
    QVariantMap map = nodeStatus.toMap();
    for(auto it=map.begin(); it!=map.end(); it++)
    {
        if(it.key()=="connect_state")
        {
            if(it.value().toString() == QString::number(QAbstractSocket::SocketState::ConnectedState))
                s_nodeStatus = "Online";
            else if(it.value().toString() == QString::number(QAbstractSocket::SocketState::ConnectingState))
                s_nodeStatus = "Connecting";
            else
                s_nodeStatus = "Offline";
        }
    }
    _cmdController->s_nodeStatus = s_nodeStatus;
}
