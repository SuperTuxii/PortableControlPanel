#ifndef CONTROLPANELSOFTWARE_CONNECTION_H
#define CONTROLPANELSOFTWARE_CONNECTION_H
#include <QTcpSocket>
#include "main_generated.h"

class QTcpSocket;

using namespace ControlPanelProtocol;

class SoftwareConnection : public QObject {
    Q_OBJECT

    bool connected = false;
    uint8_t next_stream_id = 0;
    QTcpSocket *socket;
public:
    explicit SoftwareConnection(QObject *parent = nullptr);

    uint8_t newStreamId();
    bool handleCommand(const Command* command);

    [[nodiscard]] bool isConnected() const { return connected; }
private:
    void sendNotSupportedError() const;
public slots:
    void tryConnect(const QString& address = "192.168.3.1", quint16 port = 3333) const;
    void disconnect() const;

    void requestDisplaySize();
private slots:
    void onReadyRead();
    void onStateChanged(QAbstractSocket::SocketState state);
    void onErrorOccurred(QAbstractSocket::SocketError error);
signals:
    void connectedChanged();
    void connectionError(QString error);

    void updateDisplaySize(int width, int height);
};

#endif //CONTROLPANELSOFTWARE_CONNECTION_H
