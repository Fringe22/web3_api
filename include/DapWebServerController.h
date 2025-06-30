#ifndef DAPWEBSERVERCONTROLLER_H
#define DAPWEBSERVERCONTROLLER_H

#include <QObject>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTextCodec>
#include <QUrl>
#include <QTimer>
#include <QMap>

class DapWebServerController : public QTcpServer
{
    Q_OBJECT
public:
    explicit DapWebServerController(QTcpServer *parent = nullptr);
    void sendResponce(QByteArray resp, int clientIndex);
    void ignoreIt(int clientIndex);
    bool isContainsId(int id){return s_tcpSocketList.contains(id);};
    bool isLoopback(int clientIndex);
    void stopServer();

signals:
    void rcvClientRequest(QString req, int clientIndex);
    void web3ServerStartFailed();
public slots:
    void startServer();

private slots:
    void onNewConnection();
    void onReadyRead();

private:
    QTimer *s_timer_restart;
    QMap <int,QTcpSocket*> s_tcpSocketList;

public:
    bool serverStatus{false};

};

#endif // DAPWEBSERVERCONTROLLER_H
