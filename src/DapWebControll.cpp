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

    QStringList list = req.split("\n", QString::SkipEmptyParts);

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
    QString status;
    QJsonDocument jsonDoc = QJsonDocument::fromJson(nodeStatus.toByteArray());

    if (jsonDoc.isArray()) {
        QJsonArray jsonArray = jsonDoc.array();
        if (!jsonArray.isEmpty()) {
            QJsonValue jsonValue = jsonArray.first();
            if (jsonValue.isString()) {
               status = jsonValue.toString();
            }
        }
    }
    if(status == QAbstractSocket::SocketState::ConnectedState)
        s_nodeStatus = "Online";
    else if(status == QAbstractSocket::SocketState::ConnectingState)
        s_nodeStatus = "Connecting";
    else
        s_nodeStatus = "Offline";

    _cmdController->s_nodeStatus = s_nodeStatus;
}
