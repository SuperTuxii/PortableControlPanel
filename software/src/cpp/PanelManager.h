#ifndef CONTROLPANELSOFTWARE_PANELMANAGER_H
#define CONTROLPANELSOFTWARE_PANELMANAGER_H
#include <QObject>
#include <qqmlintegration.h>
#include <QThread>
#include <QSettings>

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
    Q_PROPERTY(uint16_t backlightBrightness READ getBacklightBrightness WRITE setBacklightBrightness)
    Q_PROPERTY(QString layoutName READ getLayoutName WRITE setLayoutName)
    Q_PROPERTY(uint8_t rows READ getRows WRITE setRows)
    Q_PROPERTY(uint8_t columns READ getColumns WRITE setColumns)
    Q_PROPERTY(int32_t outerPad READ getOuterPad WRITE setOuterPad)
    Q_PROPERTY(int32_t rowPad READ getRowPad WRITE setRowPad)
    Q_PROPERTY(int32_t columnPad READ getColumnPad WRITE setColumnPad)

    QThread connectionThread;
    SoftwareConnection *connection;
    QSettings settings;
    QSettings layoutSettings;
    QString layoutName;
    QVariantMap layoutData;
public:
    explicit PanelManager(QObject *parent = nullptr);
    ~PanelManager() override;

    [[nodiscard]] bool isConnected() const { return connection->isConnected(); }
    [[nodiscard]] uint16_t getBacklightBrightness() const;
    [[nodiscard]] QString getLayoutName() const { return layoutName; }
    [[nodiscard]] uint8_t getRows() const;
    [[nodiscard]] uint8_t getColumns() const;
    [[nodiscard]] int32_t getOuterPad() const;
    [[nodiscard]] int32_t getRowPad() const;
    [[nodiscard]] int32_t getColumnPad() const;

    void setBacklightBrightness(uint16_t brightness);
    void setLayoutName(const QString &name);
    void setRows(const uint8_t rows) { setLayout(rows, getColumns()); }
    void setColumns(const uint8_t columns) { setLayout(getRows(), columns); }
    void setOuterPad(const int32_t pad) { setPadding(pad, getRowPad(), getColumnPad()); }
    void setRowPad(const int32_t pad) { setPadding(getOuterPad(), pad, getColumnPad()); }
    void setColumnPad(const int32_t pad) { setPadding(getOuterPad(), getRowPad(), pad); }
private:
    void loadLayout();
    void inline updateLayoutData();
private slots:
    void onConnectedChanged();
public slots:
    void tryConnect(const QString& address = "192.168.3.1", quint16 port = 3333) {
        QMetaObject::invokeMethod(this->connection, &SoftwareConnection::tryConnect, Qt::QueuedConnection, address, port);
    }
    CONNECTION_METHOD_INVOKER(disconnect)
    CONNECTION_METHOD_INVOKER(requestDisplaySize)

    void setLayout(uint8_t rows, uint8_t columns);
    void setPadding(int32_t outer, int32_t row, int32_t column);

    CONNECTION_METHOD_INVOKER(testFill)
    CONNECTION_METHOD_INVOKER(clear)
signals:
    void connectedChanged();
    void connectionError(QString error);

    void updateDisplaySize(int width, int height);
};

#endif //CONTROLPANELSOFTWARE_PANELMANAGER_H
