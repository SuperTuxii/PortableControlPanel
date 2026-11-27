#include <QtEndian>
#include "SoftwareConnection.h"

SoftwareConnection::SoftwareConnection(QObject* parent) : QObject(parent) {
    socket = new QTcpSocket(this);
    connect(socket, &QTcpSocket::readyRead, this, &SoftwareConnection::onReadyRead);
    connect(socket, &QTcpSocket::stateChanged, this, &SoftwareConnection::onStateChanged);
    connect(socket, &QTcpSocket::errorOccurred, this, &SoftwareConnection::onErrorOccurred);
}

void SoftwareConnection::sendNotSupportedError() const {
    if (connected) {
        flatbuffers::FlatBufferBuilder builder(8);
        const flatbuffers::Offset<ErrorMessage> data = CreateErrorMessageDirect(builder, ErrorCodes_NotSupported, "Command Type not supported on Software");
        const flatbuffers::Offset<Command> command = CreateCommand(builder, Data_ErrorMessage, data.Union());
        builder.FinishSizePrefixed(command);
        socket->write(reinterpret_cast<const char*>(builder.GetBufferPointer()), builder.GetSize());
        socket->flush();
    }
}

uint8_t SoftwareConnection::newStreamId() {
    return next_stream_id++;
}

bool SoftwareConnection::handleCommand(const Command* command) {
    switch (command->data_type()) {
    case Data_NONE:
        sendNotSupportedError();
        return false;
    case Data_ErrorMessage: {
        const ErrorMessage* errorMessage = command->data_as_ErrorMessage();
        qWarning() << "Received an error message from Panel:" << errorMessage->message()->c_str();
        break;
    }
    case Data_PanelInfoRequest:
        sendNotSupportedError();
        return false;
    case Data_PanelInfoReply: {
        const PanelInfoReply* panelInfo = command->data_as_PanelInfoReply();
        emit updateDisplaySize(panelInfo->width(), panelInfo->height());
        qInfo() << "Got Display Size" << panelInfo->width() << "x" << panelInfo->height();
        break;
    }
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

void SoftwareConnection::requestDisplaySize() {
    if (connected) {
        flatbuffers::FlatBufferBuilder builder(8);
        const flatbuffers::Offset<PanelInfoRequest> data = CreatePanelInfoRequest(builder);
        const flatbuffers::Offset<Command> command = CreateCommand(builder, Data_PanelInfoRequest, data.Union(), newStreamId());
        builder.FinishSizePrefixed(command);
        socket->write(reinterpret_cast<const char*>(builder.GetBufferPointer()), builder.GetSize());
    }
}

void SoftwareConnection::onReadyRead() {
    while (socket->bytesAvailable() >= 4) {
        const QByteArray header = socket->peek(4);
        const auto messageLength = qFromLittleEndian<quint32>(header.constData());
        if (socket->bytesAvailable() < messageLength + 4)
            return;
        socket->skip(4);
        QByteArray buffer = socket->read(messageLength);

        flatbuffers::Verifier verifier(reinterpret_cast<const uint8_t*>(buffer.data()), buffer.size());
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
