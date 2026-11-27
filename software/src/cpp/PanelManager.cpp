#include "SoftwareConnection.h"
#include "PanelManager.h"

PanelManager::PanelManager(QObject* parent) : QObject(parent) {
    connection = new SoftwareConnection();
    connection->moveToThread(&connectionThread);
    connect(&connectionThread, &QThread::finished, connection, &QObject::deleteLater);
    connect(connection, &SoftwareConnection::connectedChanged, this, &PanelManager::connectedChanged);
    connect(connection, &SoftwareConnection::connectionError, this, &PanelManager::connectionError);
    connect(connection, &SoftwareConnection::updateDisplaySize, this, &PanelManager::updateDisplaySize);
    connectionThread.start();
}

PanelManager::~PanelManager() {
    connectionThread.quit();
    connectionThread.wait();
}
