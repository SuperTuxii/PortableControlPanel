#include <QtEndian>
#include "SoftwareConnection.h"

SoftwareConnection::SoftwareConnection(QObject* parent) : QObject(parent) {
    socket = new QTcpSocket(this);
    connect(socket, &QTcpSocket::readyRead, this, &SoftwareConnection::onReadyRead);
    connect(socket, &QTcpSocket::stateChanged, this, &SoftwareConnection::onStateChanged);
    connect(socket, &QTcpSocket::errorOccurred, this, &SoftwareConnection::onErrorOccurred);
}

void SoftwareConnection::sendNotSupportedError() const {
    if (!connected) return;
    FlatBufferBuilder builder(8);
    const Offset<ErrorMessage> data = CreateErrorMessageDirect(builder, ErrorCodes_NotSupported, "Command Type not supported on Software");
    const Offset<Command> command = CreateCommand(builder, Data_ErrorMessage, data.Union());
    builder.FinishSizePrefixed(command);
    socket->write(reinterpret_cast<const char*>(builder.GetBufferPointer()), builder.GetSize());
    socket->flush();
}

void SoftwareConnection::sendCommand(FlatBufferBuilder &builder, const Data type, const Offset<void> &data) {
    builder.FinishSizePrefixed(CreateCommand(builder, type, data, newStreamId()));
    socket->write(reinterpret_cast<const char*>(builder.GetBufferPointer()), builder.GetSize());
}

uint8_t SoftwareConnection::newStreamId() {
    return next_stream_id++;
}

bool SoftwareConnection::handleCommand(const Command* command) {
    switch (command->data_type()) {
    case Data_ErrorMessage: {
        const ErrorMessage* errorMessage = command->data_as_ErrorMessage();
        qWarning() << "Received an error message from Panel:" << errorMessage->message()->c_str();
        break;
    }
    case Data_PanelInfoReply: {
        const PanelInfoReply* panelInfo = command->data_as_PanelInfoReply();
        emit updateDisplaySize(panelInfo->width(), panelInfo->height());
        qInfo() << "Got Display Size" << panelInfo->width() << "x" << panelInfo->height();
        break;
    }
    case Data_CGSubWidgetReply: {
        const CGSubWidgetReply* message = command->data_as_CGSubWidgetReply();
        qInfo() << "Sub Widget successfully placed at" << message->index() << message->sub_index();
        break;
    }
    default:
        sendNotSupportedError();
        return false;
    }
    return true;
}

void SoftwareConnection::tryConnect(const QString& address, const quint16 port) const {
    if (socket->state() == QAbstractSocket::UnconnectedState)
        socket->connectToHost(address, port);
}
void SoftwareConnection::disconnect() const {
    socket->disconnectFromHost();
}

void SoftwareConnection::onReadyRead() {
    while (socket->bytesAvailable() >= 4) {
        const QByteArray header = socket->peek(4);
        const auto messageLength = qFromLittleEndian<quint32>(header.constData());
        if (socket->bytesAvailable() < messageLength + 4)
            return;
        socket->skip(4);
        QByteArray buffer = socket->read(messageLength);

        Verifier verifier(reinterpret_cast<const uint8_t*>(buffer.data()), buffer.size());
        if (!VerifyCommandBuffer(verifier)) {
            qCritical() << "Verifying flatbuffers payload failed. Resetting connection...";
            disconnect();
            tryConnect();
            return;
        }

        handleCommand(GetCommand(buffer.data()));
    }
}
void SoftwareConnection::onStateChanged(const QAbstractSocket::SocketState state) {
    if (connected != (state == QAbstractSocket::ConnectedState)) {
        connected = (state == QAbstractSocket::ConnectedState);
        emit connectedChanged();
        if (connected) {
            qInfo() << "Connected to Panel. Requesting Display Size...";
            requestDisplaySize();
        }
    }
}
void SoftwareConnection::onErrorOccurred(const QAbstractSocket::SocketError error) {
    qWarning() << "An error occurred for the connection socket:" << socket->errorString();
    emit connectionError("Connection to PortableControlPanel failed: " + socket->errorString());
}

void SoftwareConnection::requestDisplaySize() {
    if (!connected) return;
    FlatBufferBuilder builder(8);
    const Offset<PanelInfoRequest> data = CreatePanelInfoRequest(builder);
    sendCommand(builder, Data_PanelInfoRequest, data.Union());
}
void SoftwareConnection::setBacklightBrightness(const uint16_t brightness) {
    if (!connected) return;
    qInfo() << "Setting Backlight Brightness to" << brightness;
    FlatBufferBuilder builder(8);
    const Offset<SetBacklightBrightness> data = CreateSetBacklightBrightness(builder, brightness);
    sendCommand(builder, Data_SetBacklightBrightness, data.Union());
}

void SoftwareConnection::setLayout(const uint8_t rows, const uint8_t columns) {
    if (!connected) return;
    qInfo() << "Setting Layout to" << rows << "x" << columns;
    FlatBufferBuilder builder(8);
    const Offset<CGSetLayout> data = CreateCGSetLayout(builder, rows, columns);
    sendCommand(builder, Data_CGSetLayout, data.Union());
}
void SoftwareConnection::setPadding(const int32_t outer, const int32_t row, const int32_t column) {
    if (!connected) return;
    qInfo() << "Setting Padding to" << outer << row << column;
    FlatBufferBuilder builder(16);
    const Offset<CGSetPadding> data = CreateCGSetPadding(builder, outer, row, column);
    sendCommand(builder, Data_CGSetPadding, data.Union());
}

void SoftwareConnection::testFill() {
    if (!connected) return;
    qInfo() << "Test filling";
    FlatBufferBuilder builder(8);
    const Offset<CGTestFill> data = CreateCGTestFill(builder);
    sendCommand(builder, Data_CGTestFill, data.Union());
}
void SoftwareConnection::clear() {
    if (!connected) return;
    qInfo() << "Clearing";
    FlatBufferBuilder builder(8);
    const Offset<CGClear> data = CreateCGClear(builder);
    sendCommand(builder, Data_CGClear, data.Union());
}
