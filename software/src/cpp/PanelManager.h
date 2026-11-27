#ifndef CONTROLPANELSOFTWARE_PANELMANAGER_H
#define CONTROLPANELSOFTWARE_PANELMANAGER_H
#include <QObject>
#include <qqmlintegration.h>
#include <QThread>

#include "SoftwareConnection.h"

#define CONNECTION_METHOD_INVOKER(methodName) \
void methodName() { \
    QMetaObject::invokeMethod(this->connection, &SoftwareConnection::methodName, Qt::QueuedConnection); \
}

class ConnectionWorker;

class PanelManager : public QObject {
    Q_OBJECT
    QML_SINGLETON
    QML_ELEMENT
    Q_PROPERTY(bool connected READ isConnected NOTIFY connectedChanged)

    QThread connectionThread;
    SoftwareConnection *connection;
public:
    explicit PanelManager(QObject *parent = nullptr);
    ~PanelManager() override;

    [[nodiscard]] bool isConnected() const { return connection->isConnected(); }
public slots:
    void tryConnect(const QString& address = "192.168.3.1", quint16 port = 3333) {
        QMetaObject::invokeMethod(this->connection, &SoftwareConnection::tryConnect, Qt::QueuedConnection, address, port);
    }
    CONNECTION_METHOD_INVOKER(disconnect)
    CONNECTION_METHOD_INVOKER(requestDisplaySize)
signals:
    void connectedChanged();
    void connectionError(QString error);

    void updateDisplaySize(int width, int height);
};

#endif //CONTROLPANELSOFTWARE_PANELMANAGER_H
