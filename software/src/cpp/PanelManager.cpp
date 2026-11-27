#include "SoftwareConnection.h"
#include "PanelManager.h"

#define SETTINGS_BRIGHTNESS_KEY         "backlightBrightness"
#define SETTINGS_LAYOUT_GROUP           "Layout"
#define SETTINGS_DEFAULT_LAYOUT_KEY     SETTINGS_LAYOUT_GROUP "/defaultLayout"
#define SETTINGS_LAYOUT_DATA_KEY        SETTINGS_LAYOUT_GROUP "/data"

#define LAYOUT_DATA_ROWS_KEY            "rows"
#define LAYOUT_DATA_COLUMNS_KEY         "columns"
#define LAYOUT_DATA_OUTER_PAD_KEY       "outerPad"
#define LAYOUT_DATA_ROW_PAD_KEY         "rowPad"
#define LAYOUT_DATA_COLUMN_PAD_KEY      "columnPad"

PanelManager::PanelManager(QObject* parent) : QObject(parent), settings(this) {
    layoutName = settings.value(SETTINGS_DEFAULT_LAYOUT_KEY, "default").toString();
    layoutData = settings.value(SETTINGS_LAYOUT_DATA_KEY).toMap().value(layoutName).toMap();
    connection = new SoftwareConnection();
    connection->moveToThread(&connectionThread);
    connect(&connectionThread, &QThread::finished, connection, &QObject::deleteLater);
    connect(connection, &SoftwareConnection::connectedChanged, this, &PanelManager::onConnectedChanged);
    connect(connection, &SoftwareConnection::connectionError, this, &PanelManager::connectionError);
    connect(connection, &SoftwareConnection::updateDisplaySize, this, &PanelManager::updateDisplaySize);
    connectionThread.start();
}

PanelManager::~PanelManager() {
    connectionThread.quit();
    connectionThread.wait();
}

uint16_t PanelManager::getBacklightBrightness() const {
    return settings.value(SETTINGS_BRIGHTNESS_KEY, 1023).toUInt();
}
uint8_t PanelManager::getRows() const {
    return layoutData.value(LAYOUT_DATA_ROWS_KEY, 3).toUInt();
}
uint8_t PanelManager::getColumns() const {
    return layoutData.value(LAYOUT_DATA_COLUMNS_KEY, 5).toUInt();
}
int32_t PanelManager::getOuterPad() const {
    return layoutData.value(LAYOUT_DATA_OUTER_PAD_KEY, 5).toInt();
}
int32_t PanelManager::getRowPad() const {
    return layoutData.value(LAYOUT_DATA_ROW_PAD_KEY, 5).toInt();
}
int32_t PanelManager::getColumnPad() const {
    return layoutData.value(LAYOUT_DATA_COLUMN_PAD_KEY, 5).toInt();
}

void PanelManager::setBacklightBrightness(const uint16_t brightness) {
    settings.setValue(SETTINGS_BRIGHTNESS_KEY, brightness);
    QMetaObject::invokeMethod(this->connection, &SoftwareConnection::setBacklightBrightness, Qt::QueuedConnection, brightness);
}

void PanelManager::setLayoutName(const QString& name) {
    layoutName = name;
    layoutData = settings.value(SETTINGS_LAYOUT_DATA_KEY).toMap().value(layoutName).toMap();
    loadLayout();
}
void PanelManager::setLayout(uint8_t rows, uint8_t columns) {
    layoutData[LAYOUT_DATA_ROWS_KEY] = rows;
    layoutData[LAYOUT_DATA_COLUMNS_KEY] = columns;
    updateLayoutData();
    QMetaObject::invokeMethod(this->connection, &SoftwareConnection::setLayout, Qt::QueuedConnection, rows, columns);
}
void PanelManager::setPadding(const int32_t outer, const int32_t row, const int32_t column) {
    layoutData[LAYOUT_DATA_OUTER_PAD_KEY] = outer;
    layoutData[LAYOUT_DATA_ROW_PAD_KEY] = row;
    layoutData[LAYOUT_DATA_COLUMN_PAD_KEY] = column;
    updateLayoutData();
    QMetaObject::invokeMethod(this->connection, &SoftwareConnection::setPadding, Qt::QueuedConnection, outer, row, column);
}

void PanelManager::loadLayout() {
    QMetaObject::invokeMethod(this->connection, &SoftwareConnection::setLayout, Qt::QueuedConnection, getRows(), getColumns());
    QMetaObject::invokeMethod(this->connection, &SoftwareConnection::setPadding, Qt::QueuedConnection, getOuterPad(), getRowPad(), getColumnPad());
    QMetaObject::invokeMethod(this->connection, &SoftwareConnection::testFill, Qt::QueuedConnection);
}
void PanelManager::updateLayoutData() {
    QVariantMap data = settings.value(SETTINGS_LAYOUT_DATA_KEY).toMap();
    data[layoutName] = layoutData;
    settings.setValue(SETTINGS_LAYOUT_DATA_KEY, data);
}

void PanelManager::onConnectedChanged() {
    if (!isConnected()) return;
    QMetaObject::invokeMethod(this->connection, &SoftwareConnection::setBacklightBrightness, Qt::QueuedConnection, getBacklightBrightness());
    loadLayout();
}
