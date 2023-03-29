#include "DapWebControll.h"
#ifdef Q_OS_WIN
#include "registry.h"
#endif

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
    QStringList list = req.split("\n", QString::SkipEmptyParts);
    QRegularExpression regex(R"(method=([a-zA-Z]+))");
    QRegularExpressionMatch match = regex.match(list.at(0));

    QJsonDocument doc;

    if (!match.hasMatch()){
        qWarning() << "Can't parse request" << list.at(0);
        doc = _cmdController->processingResult("bad", "Can't parse request");
    }else{
        QString cmd = match.captured(1);
        qDebug()<<"request = " << cmd;

        if(cmd == "Connect"){
            if(s_connectFrontendStatus){
                QRegularExpression regex(R"(Origin: ([a-zA-Z\:\/\-\.]+))");
                QRegularExpressionMatch match = regex.match(req);
                emit signalConnectRequest(match.captured(1), idUser);
                return;
            }else{
                doc = _cmdController->processingResult("bad", "The request cannot be processed. User is offline.");
                return;
            }
        }else{

            QRegularExpression regex(R"(&([a-zA-Z_\-]+)=([a-zA-Z0-9_\-]+))");
            QRegularExpressionMatchIterator matchIt = regex.globalMatch(list.at(0));
            QString walletName, net, addr, value, tokenName, id, hashTx, certType,
                    certName, timeStaking, reinvest, stakeNoBaseFlag = "", srv_uid, unit,
                    categoryCert, direction, price_min, price_max, expires, ext, region, continent,
                    chain;

            while(matchIt.hasNext())
            {
                QRegularExpressionMatch match = matchIt.next();
                if(match.captured(1) == "id")
                    id = match.captured(2);
                else if(match.captured(1) == "walletName" || match.captured(1) == "nameWallet" )
                    walletName = match.captured(2);
                else if(match.captured(1) == "toAddr" || match.captured(1) == "addr")
                    addr = match.captured(2);
                else if(match.captured(1) == "tokenName")
                    tokenName = match.captured(2);
                else if(match.captured(1) == "value")
                    value = match.captured(2);
                else if(match.captured(1) == "net")
                    net = match.captured(2);
                else if(match.captured(1) == "hashTx")
                    hashTx = match.captured(2);
                else if(match.captured(1) == "certName")
                    certName = match.captured(2);
                else if(match.captured(1) == "timeStaking")
                    timeStaking = match.captured(2);
                else if(match.captured(1) == "certType")
                    certType = match.captured(2);
                else if(match.captured(1) == "reinvest")
                    reinvest = match.captured(2);
                else if(match.captured(1) == "unit")
                    unit = match.captured(2);
                else if(match.captured(1) == "srv_uid")
                    srv_uid = match.captured(2);
                else if(match.captured(1) == "direction")
                    direction = match.captured(2);
                else if(match.captured(1) == "price_min")
                    price_min = match.captured(2);
                else if(match.captured(1) == "price_max")
                    price_max = match.captured(2);
                else if(match.captured(1) == "-no_base_tx")
                    stakeNoBaseFlag = "-no_base_tx";
                else if(match.captured(1) == "categoryCert")
                    categoryCert = match.captured(2);
                else if(match.captured(1) == "expires")
                    expires = match.captured(2);
                else if(match.captured(1) == "ext")
                    ext = match.captured(2);
                else if(match.captured(1) == "region")
                    region = match.captured(2);
                else if(match.captured(1) == "continent")
                    continent = match.captured(2);
                else if(match.captured(1) == "chain")
                    chain = match.captured(2);
            }
            if(!s_id.isEmpty() && (s_id.indexOf(id) != -1)){

                switch (MetaEnum.keyToValue(cmd.toUtf8())) {
                case GetNetworks:
                    doc = _cmdController->getNetworks();
                    break;
                case GetWallets:
                    doc = _cmdController->getWallets();
                    break;
                case GetDataWallet:
                    doc = _cmdController->getDataWallets(walletName);
                    break;
                case SendTransaction:
                    doc = _cmdController->sendTransaction(walletName, addr, value, tokenName, net);
                    break;
                case GetTransactions:
                    doc = _cmdController->getTransactions(addr, net);
                    break;
                case TxCreateJson:
                    doc = _cmdController->sendJsonTransaction(list);
                    break;
                case GetLedgerTxHash:
                    doc = _cmdController->getLedgetTxHash(hashTx, net);
                    break;
                case GetLedgerTxListAll:
                    doc = _cmdController->getLedgetTxListAll(net);
                    break;
                case GetCertificates:
                    doc = _cmdController->getCertificates(categoryCert);
                    break;
                case CreateCertificate:
                    doc = _cmdController->createCertificate(certType, certName,categoryCert);
                    break;
                case StakeLockTake:
                    doc = _cmdController->stakeLockTake(walletName, net, hashTx);
                    break;
                case StakeLockHold:
                    doc = _cmdController->stakeLockHold(tokenName, walletName, timeStaking, net, value, reinvest, stakeNoBaseFlag);
                    break;
                case GetMempoolList:
                    doc = _cmdController->getMempoolList(net, addr, chain);
                    break;
                case GetMempoolTxHash:
                    doc = _cmdController->getMempoolTxHash(net, hashTx); //need datum hash
                    break;
                case CondTxCreate:
                    doc = _cmdController->createCondTx(net, tokenName, walletName, certName, value, unit, srv_uid);
                    break;
                case GetOrdersList:
                    doc = _cmdController->getOrdersList(net, direction, srv_uid, unit, tokenName, price_min, price_max);
                    break;
                case CreateOrder:
                    doc = _cmdController->createOrder(net, direction, srv_uid, value, unit, tokenName, addr, hashTx, expires, certName, ext, region, continent);
                    break;
                case GetNodeStatus:
                    doc = _cmdController->getNodeStatus();
                    break;
                case GetVersions:
                    doc = _cmdController->getVersions();
                    break;
                default:
                    qWarning()<<"Unknown request";
                    doc = _cmdController->processingResult("bad", "Unknown request: " + cmd);
                    break;
                }
            }else{
                qWarning()<<"Incorrect id";
                doc = _cmdController->processingResult("bad", "Incorrect id");
            }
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
        }else
            doc = _cmdController->processingResult("bad", "The User declined the request");

        _tcpServer->sendResponce(doc.toJson(), index);
    }
}

void DapWebControll::rcvNodeStatus(QVariant nodeStatus)
{
    QJsonDocument doc = QJsonDocument::fromJson(nodeStatus.toString().toUtf8());
    QVariantMap map = doc.object().toVariantMap();
    for(auto it=map.begin(); it!=map.end(); it++)
    {
        if(it.key()=="connect_state")
        {
            if(it.value().toString() == QAbstractSocket::SocketState::ConnectedState)
                s_nodeStatus = "Online";
            else if(it.value().toString() == QAbstractSocket::SocketState::ConnectingState)
                s_nodeStatus = "Connecting";
            else
                s_nodeStatus = "Offline";
        }
    }
    _cmdController->s_nodeStatus = s_nodeStatus;
}
