#include "DapCommandController.h"

#ifdef __ANDROID__
#include "qandroidfunctions.h"
#include "qandroidjnienvironment.h"
#include "qandroidjniobject.h"
#endif

DapCommandController::DapCommandController(QString nodeStatus, QObject *parent)
    : QObject{parent}
    , s_nodeStatus(nodeStatus)
{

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
