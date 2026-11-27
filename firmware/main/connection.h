#ifndef CONTROLPANELFIRMWARE_CONNECTION_H
#define CONTROLPANELFIRMWARE_CONNECTION_H
#ifdef ESP_PLATFORM
#include "esp_err.h"
#include "esp_netif_types.h"
#include "freertos/FreeRTOS.h"
#endif
#include "lv_control_grid.h"
#include "main_generated.h"

#ifndef ESP_PLATFORM
#define ESP_LOGE(tag, format, ...)          fprintf(stderr, format, __VA_ARGS__);fprintf(stderr, "\n")
#define ESP_LOGW                            ESP_LOGE
#define esp_err_t               int
#define ESP_OK                  0
#define ESP_ERR_NOT_SUPPORTED   1
#define ESP_ERR_NOT_FOUND       2
#define ESP_ERR_NOT_ALLOWED     3
#define ESP_ERR_NO_MEM          4
#define ESP_ERR_INVALID_ARG     5
#define ESP_ERR_INVALID_SIZE    6
#define ESP_ERR_TIMEOUT         7
#endif

#define USB_ADDR        { ESP_IP4TOADDR(192, 168, 3, 1) }
#define USB_NETMASK     { ESP_IP4TOADDR(255, 255, 255, 0) }

#define TCP_SERVER_TAG  "tcp_server"
#define NETIF_TAG       "netif"
#define CONNECTION_TAG  "connection"

using namespace flatbuffers;
using namespace ControlPanelProtocol;

class PanelConnection {
#ifdef ESP_PLATFORM
    esp_netif_t *usb_netif = nullptr;
    TaskHandle_t tcp_server_handle = nullptr;
#endif
    uint8_t next_stream_id = 0;
    LVControlGrid *control_grid;

public:
    explicit PanelConnection(LVControlGrid *control_grid)
        : control_grid(control_grid) {}
#ifdef ESP_PLATFORM
    esp_err_t tinyusbInit();
    [[nodiscard]] esp_netif_t* getTinyusbNetif() const { return usb_netif; }
#endif

    uint8_t newStreamId();
    inline esp_err_t subWidgetReply(int sock, esp_err_t error_code, uint8_t index, uint8_t subIndex);
    esp_err_t handleCommand(int sock, const Command* command);
};

#endif //CONTROLPANELFIRMWARE_CONNECTION_H
