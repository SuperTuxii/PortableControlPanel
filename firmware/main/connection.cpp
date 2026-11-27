#ifdef ESP_PLATFORM
#include "esp_event.h"
#include "esp_log.h"
#include "tinyusb.h"
#include "tinyusb_default_config.h"
#include "tinyusb_net.h"
#include "esp_mac.h"
#include "esp_netif.h"
#include "lwip/sockets.h"
#include "display_driver.h"
#include "esp_lvgl_port.h"
#endif

#include "connection.h"

#define LVGL_LOCK_TIMEOUT       0

#ifdef ESP_PLATFORM
static bool recvAll(const int sock, uint8_t* buf, const size_t len) {
    size_t total = 0;
    while (total < len) {
        const ssize_t bytes = recv(sock, buf + total, len - total, 0);
        if (bytes <= 0) return false;
        total += bytes;
    }
    return true;
}

static void tcp_server_task(void *pvParameters) {
    auto *connection = static_cast<PanelConnection*>(pvParameters);
    sockaddr_in dest_addr = {
        .sin_len = 0,
        .sin_family = AF_INET,
        .sin_port = htons(3333),
        .sin_addr = { htonl(INADDR_ANY) },
        .sin_zero = {},
    };

    int listen_sock = socket(AF_INET, SOCK_STREAM, IPPROTO_IP);
    if (bind(listen_sock, reinterpret_cast<sockaddr*>(&dest_addr), sizeof(dest_addr)) != 0) {
        ESP_LOGE(TCP_SERVER_TAG, "Binding listening socket failed");
        return;
    }
    if (listen(listen_sock, 1) != 0) {
        ESP_LOGE(TCP_SERVER_TAG, "Listening to socket failed");
        return;
    }
    ESP_LOGI(TCP_SERVER_TAG, "TCP server listening on port 3333");

    int sock = -1;
    sockaddr_storage source_addr{};
    socklen_t addr_len = sizeof(source_addr);
    while (true) {
        if (sock >= 0) {
            ESP_LOGI(TCP_SERVER_TAG, "Closing connection");
            close(sock);
        }
        sock = accept(listen_sock, reinterpret_cast<sockaddr*>(&source_addr), &addr_len);
        if (sock < 0)
            continue;
        ESP_LOGI(TCP_SERVER_TAG, "Accepted new connection");

        while (true) {
            uint32_t payloadSize = 0;
            if (!recvAll(sock, reinterpret_cast<uint8_t*>(&payloadSize), sizeof(payloadSize))) {
                ESP_LOGE(TCP_SERVER_TAG, "Receiving payload size failed. Resetting connection...");
                FlatBufferBuilder builder(32);
                const Offset<ErrorMessage> data = CreateErrorMessageDirect(builder, ErrorCodes_None, "Receiving payload size failed");
                const Offset<Command> errorCommand = CreateCommand(builder, Data_ErrorMessage, data.Union(), connection->newStreamId());
                builder.FinishSizePrefixed(errorCommand);
                send(sock, builder.GetBufferPointer(), builder.GetSize(), 0);
                break;
            }

            std::vector<uint8_t> buffer(payloadSize);
            if (!recvAll(sock, buffer.data(), payloadSize)) {
                ESP_LOGE(TCP_SERVER_TAG, "Receiving payload failed. Resetting connection...");
                FlatBufferBuilder builder(32);
                const Offset<ErrorMessage> data = CreateErrorMessageDirect(builder, ErrorCodes_None, "Receiving payload failed");
                const Offset<Command> errorCommand = CreateCommand(builder, Data_ErrorMessage, data.Union(), connection->newStreamId());
                builder.FinishSizePrefixed(errorCommand);
                send(sock, builder.GetBufferPointer(), builder.GetSize(), 0);
                break;
            }

            Verifier verifier(buffer.data(), buffer.size());
            if (!VerifyCommandBuffer(verifier)) {
                ESP_LOGE(TCP_SERVER_TAG, "Verifying flatbuffers payload failed. Resetting connection...");
                FlatBufferBuilder builder(32);
                const Offset<ErrorMessage> data = CreateErrorMessageDirect(builder, ErrorCodes_None, "Verifying flatbuffers payload failed");
                const Offset<Command> errorCommand = CreateCommand(builder, Data_ErrorMessage, data.Union(), connection->newStreamId());
                builder.FinishSizePrefixed(errorCommand);
                send(sock, builder.GetBufferPointer(), builder.GetSize(), 0);
                break;
            }

            const Command *command = GetCommand(buffer.data());
            const esp_err_t errorCode = connection->handleCommand(sock, command);
            if (errorCode != ESP_OK) {
                FlatBufferBuilder builder(32);
                Offset<ErrorMessage> data = 0;
                if (errorCode == ESP_ERR_NOT_SUPPORTED) {
                    data = CreateErrorMessageDirect(builder, ErrorCodes_NotSupported, "Command Type not supported on Panel");
                } else {
                    data = CreateErrorMessage(builder);
                }
                const Offset<Command> errorCommand = CreateCommand(builder, Data_ErrorMessage, data.Union(), command->stream_id());
                builder.FinishSizePrefixed(errorCommand);
                send(sock, builder.GetBufferPointer(), builder.GetSize(), 0);
            }
        }
    }
}

static esp_err_t usb_recv_callback(void *buffer, const uint16_t len, void *ctx) {
    esp_netif_t *usb_netif = static_cast<PanelConnection*>(ctx)->getTinyusbNetif();
    if (usb_netif && len > 0) {
        void *buf_copy = malloc(len);
        if (buf_copy == nullptr) {
            ESP_LOGW(NETIF_TAG, "USB NCM failed to allocate for receiving data");
            return ESP_ERR_NO_MEM;
        }
        memcpy(buf_copy, buffer, len);
        esp_netif_receive(usb_netif, buf_copy, len, nullptr);
    }
    return ESP_OK;
}
static esp_err_t netif_transmit(void *h, void *buffer, const size_t len) {
    if (tinyusb_net_send_sync(buffer, len, nullptr, pdMS_TO_TICKS(100)) != ESP_OK) {
        ESP_LOGW(NETIF_TAG, "USB NCM send failed");
    }
    return ESP_OK;
}
static void netif_free_rx_buffer(void *h, void *buffer) {
    free(buffer);
}

esp_err_t PanelConnection::tinyusbInit() {
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());

    constexpr tinyusb_config_t tusb_cfg = TINYUSB_DEFAULT_CONFIG();
    ESP_ERROR_CHECK(tinyusb_driver_install(&tusb_cfg));

    tinyusb_net_config_t tinyusb_net_cfg = {
        .mac_addr = {},
        .on_recv_callback = usb_recv_callback,
        .free_tx_buffer = nullptr,
        .on_init_callback = nullptr,
        .user_context = this,
    };
    esp_read_mac(tinyusb_net_cfg.mac_addr, ESP_MAC_ETH);
    ESP_ERROR_CHECK(tinyusb_net_init(&tinyusb_net_cfg));

    constexpr esp_netif_ip_info_t ip_info = {
        .ip = USB_ADDR,
        .netmask = USB_NETMASK,
        .gw = USB_ADDR,
    };

    esp_netif_inherent_config_t base_cfg = {
        .flags = static_cast<esp_netif_flags_t>(ESP_NETIF_DHCP_SERVER | ESP_NETIF_FLAG_AUTOUP),
        .mac = {},
        .ip_info = &ip_info,
        .get_ip_event = IP_EVENT_CUSTOM_GOT_IP,
        .lost_ip_event = IP_EVENT_CUSTOM_LOST_IP,
        .if_key = "USB_NCM",
        .if_desc = "usb_ncm",
        .route_prio = 50,
        .bridge_info = nullptr,
        .mtu = 0,
    };

    esp_netif_driver_ifconfig_t driver_cfg = {
        .handle = reinterpret_cast<void*>(1),
        .transmit = netif_transmit,
        .transmit_wrap = nullptr,
        .driver_free_rx_buffer = netif_free_rx_buffer,
        .driver_set_mac_filter = nullptr,
    };

    const esp_netif_config_t netif_cfg = {
        .base = &base_cfg,
        .driver = &driver_cfg,
        .stack = ESP_NETIF_NETSTACK_DEFAULT_ETH,
    };

    usb_netif = esp_netif_new(&netif_cfg);
    if (usb_netif == nullptr) {
        ESP_LOGE(NETIF_TAG, "Failed to create netif object for tinyusb interface");
        return ESP_ERR_ESP_NETIF_INIT_FAILED;
    }
    esp_netif_set_mac(usb_netif, tinyusb_net_cfg.mac_addr);
    esp_netif_action_start(usb_netif, nullptr, 0, nullptr);
    esp_netif_action_connected(usb_netif, nullptr, 0, nullptr);

    xTaskCreate(tcp_server_task, TCP_SERVER_TAG, 4096, this, 5, &tcp_server_handle);
    return ESP_OK;
}
#else
static void send(int sock, uint8_t *buffer, size_t len, int flags) {}
static esp_err_t display_brightness_set(int brightness) { return ESP_OK; }
static inline bool lvgl_port_lock(uint32_t timeout) { lv_lock(); return true; }
#define lvgl_port_unlock              lv_unlock
#endif

uint8_t PanelConnection::newStreamId() {
    return next_stream_id++;
}

esp_err_t PanelConnection::subWidgetReply(const int sock, const esp_err_t error_code, const uint8_t index, const uint8_t subIndex) {
    if (error_code != ESP_OK)
        return error_code;
    FlatBufferBuilder builder(32);
    const Offset<CGSubWidgetReply> data = CreateCGSubWidgetReply(builder, index, subIndex);
    const Offset<Command> replyCommand = CreateCommand(builder, Data_CGSubWidgetReply, data.Union(), newStreamId());
    builder.FinishSizePrefixed(replyCommand);
    send(sock, builder.GetBufferPointer(), builder.GetSize(), 0);
    return ESP_OK;
}

esp_err_t PanelConnection::handleCommand(const int sock, const Command* command) {
    if (command->stream_id() >= next_stream_id)
        next_stream_id = command->stream_id() + 1;
    switch (command->data_type()) {
    case Data_ErrorMessage: {
        const ErrorMessage *errorMessage = command->data_as_ErrorMessage();
        ESP_LOGW(CONNECTION_TAG, "Received an error message: %s", errorMessage->message()->c_str());
        break;
    }
    case Data_PanelInfoRequest: {
        const lv_obj_t *screen = control_grid->screen();
        FlatBufferBuilder builder(32);
        const Offset<PanelInfoReply> data = CreatePanelInfoReply(builder, lv_obj_get_width(screen), lv_obj_get_height(screen));
        const Offset<Command> replyCommand = CreateCommand(builder, Data_PanelInfoReply, data.Union(), command->stream_id());
        builder.FinishSizePrefixed(replyCommand);
        send(sock, builder.GetBufferPointer(), builder.GetSize(), 0);
        break;
    }
    case Data_SetBacklightBrightness: {
        const SetBacklightBrightness *message = command->data_as_SetBacklightBrightness();
        display_brightness_set(message->brightness());
        break;
    }
    case Data_CGSetLayout: {
        const CGSetLayout *message = command->data_as_CGSetLayout();
        if (lvgl_port_lock(LVGL_LOCK_TIMEOUT)) {
            control_grid->setLayout(message->rows(), message->columns());
            lvgl_port_unlock();
            break;
        }
        return ESP_ERR_TIMEOUT;
    }
    case Data_CGSetPadding: {
        const CGSetPadding *message = command->data_as_CGSetPadding();
        if (lvgl_port_lock(LVGL_LOCK_TIMEOUT)) {
            control_grid->setPadding(message->outer(), message->row(), message->column());
            lvgl_port_unlock();
            break;
        }
        return ESP_ERR_TIMEOUT;
    }
    case Data_CGSetScreenStyle: {
        const CGSetScreenStyle *message = command->data_as_CGSetScreenStyle();
        if (lvgl_port_lock(LVGL_LOCK_TIMEOUT)) {
            const esp_err_t code = control_grid->setScreenStyle(
                message->style_keys(),
                message->data_4bytes(),
                message->data_2bytes(),
                message->data_byte());
            lvgl_port_unlock();
            return code;
        }
        return ESP_ERR_TIMEOUT;
    }
    case Data_CGResetScreenStyle: {
        const CGResetScreenStyle *message = command->data_as_CGResetScreenStyle();
        if (lvgl_port_lock(LVGL_LOCK_TIMEOUT)) {
            const esp_err_t code = control_grid->removeScreenStyle(message->style_selector());
            lvgl_port_unlock();
            return code;
        }
        return ESP_ERR_TIMEOUT;
    }
    case Data_CGTestFill: {
        if (lvgl_port_lock(LVGL_LOCK_TIMEOUT)) {
            control_grid->testFill();
            lvgl_port_unlock();
            break;
        }
        return ESP_ERR_TIMEOUT;
    }
    case Data_CGClear: {
        if (lvgl_port_lock(LVGL_LOCK_TIMEOUT)) {
            control_grid->clear();
            lvgl_port_unlock();
            break;
        }
        return ESP_ERR_TIMEOUT;
    }
    case Data_CGAddImage: {
        const CGAddImage *message = command->data_as_CGAddImage();
        if (lvgl_port_lock(LVGL_LOCK_TIMEOUT)) {
            const esp_err_t code = control_grid->addImage(
                message->index(),
                static_cast<lv_color_format_t>(message->format()),
                message->width(),
                message->height(),
                message->data());
            lvgl_port_unlock();
            return code;
        }
        return ESP_ERR_TIMEOUT;
    }
    case Data_CGModifyImage: {
        const CGModifyImage *message = command->data_as_CGModifyImage();
        if (lvgl_port_lock(LVGL_LOCK_TIMEOUT)) {
            const esp_err_t code = control_grid->modifyImage(
                message->index(),
                message->start_pixel(),
                message->data());
            lvgl_port_unlock();
            return code;
        }
        return ESP_ERR_TIMEOUT;
    }
    case Data_CGRemoveImage: {
        const CGRemoveImage *message = command->data_as_CGRemoveImage();
        if (lvgl_port_lock(LVGL_LOCK_TIMEOUT)) {
            const esp_err_t code = control_grid->removeImage(message->index());
            lvgl_port_unlock();
            return code;
        }
        return ESP_ERR_TIMEOUT;
    }
    case Data_CGChangeWidgetPosSize: {
        const CGChangeWidgetPosSize *message = command->data_as_CGChangeWidgetPosSize();
        if (lvgl_port_lock(LVGL_LOCK_TIMEOUT)) {
            const esp_err_t code = control_grid->changePosSize(
                message->index(),
                message->new_index1(),
                message->new_index2());
            lvgl_port_unlock();
            return code;
        }
        return ESP_ERR_TIMEOUT;
    }
    case Data_CGRemoveWidget: {
        const CGRemoveWidget *message = command->data_as_CGRemoveWidget();
        if (lvgl_port_lock(LVGL_LOCK_TIMEOUT)) {
            const esp_err_t code = control_grid->remove(message->index(), message->sub_index());
            lvgl_port_unlock();
            return code;
        }
        return ESP_ERR_TIMEOUT;
    }
    case Data_CGSetWidgetStyle: {
        const CGSetWidgetStyle *message = command->data_as_CGSetWidgetStyle();
        if (lvgl_port_lock(LVGL_LOCK_TIMEOUT)) {
            const esp_err_t code = control_grid->setStyle(
                message->index(),
                message->sub_index(),
                message->style_keys(),
                message->data_4bytes(),
                message->data_2bytes(),
                message->data_byte());
            lvgl_port_unlock();
            return code;
        }
        return ESP_ERR_TIMEOUT;
    }
    case Data_CGResetWidgetStyle: {
        const CGResetWidgetStyle *message = command->data_as_CGResetWidgetStyle();
        if (lvgl_port_lock(LVGL_LOCK_TIMEOUT)) {
            const esp_err_t code = control_grid->removeStyle(
                message->index(),
                message->sub_index(),
                message->style_selector());
            lvgl_port_unlock();
            return code;
        }
        return ESP_ERR_TIMEOUT;
    }
    case Data_CGEventSubscribe: {
        const CGEventSubscribe *message = command->data_as_CGEventSubscribe();
        if (lvgl_port_lock(LVGL_LOCK_TIMEOUT)) {
            const esp_err_t code = control_grid->addEventAction(message->index(), message->event_type());
            lvgl_port_unlock();
            return code;
        }
        return ESP_ERR_TIMEOUT;
    }
    case Data_CGAddButton: {
        const CGAddButton *message = command->data_as_CGAddButton();
        if (lvgl_port_lock(LVGL_LOCK_TIMEOUT)) {
            const esp_err_t code = control_grid->addButton(message->start_index(), message->end_index());
            lvgl_port_unlock();
            return code;
        }
        return ESP_ERR_TIMEOUT;
    }
    case Data_CGSubText: {
        const CGSubText *message = command->data_as_CGSubText();
        uint8_t index = message->index();
        uint8_t subIndex = message->sub_index();
        if (lvgl_port_lock(LVGL_LOCK_TIMEOUT)) {
            const esp_err_t code = subWidgetReply(sock,
                control_grid->subText(index, &subIndex, message->text()->str()),
                index,
                subIndex);
            lvgl_port_unlock();
            return code;
        }
        return ESP_ERR_TIMEOUT;
    }
    case Data_CGSubImage: {
        const CGSubImage *message = command->data_as_CGSubImage();
        uint8_t index = message->index();
        uint8_t subIndex = message->sub_index();
        if (lvgl_port_lock(LVGL_LOCK_TIMEOUT)) {
            const esp_err_t code = subWidgetReply(sock,
                control_grid->subImage(message->index(), &subIndex, message->image_index()),
                index,
                subIndex);
            lvgl_port_unlock();
            return code;
        }
        return ESP_ERR_TIMEOUT;
    }
    default:
        return ESP_ERR_NOT_SUPPORTED;
    }
    return ESP_OK;
}
