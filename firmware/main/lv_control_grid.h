#ifndef CONTROL_PANEL_FIRMWARE_LV_CONTROL_GRID_H
#define CONTROL_PANEL_FIRMWARE_LV_CONTROL_GRID_H
#include <string>

#ifdef ESP_PLATFORM
#include "esp_log.h"
#include "esp_err.h"
#endif
#include <main_generated.h>
#include "lvgl.h"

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
#define heap_caps_malloc(size, caps)        malloc(size)
#define heap_caps_free                      free
#endif

#define CONTROL_GRID_TAG        "lv_control_grid"

using namespace flatbuffers;
using namespace ControlPanelProtocol;

typedef enum {
    LV_USER_DATA_TYPE_GRAD_DSC,
    LV_USER_DATA_TYPE_STYLE_DATA,
} lv_user_data_type_t;

typedef struct grad_dsc_data {
    lv_style_selector_t selector;
    lv_grad_dsc_t grad_dsc;
} lv_user_data_grad_dsc_t;

typedef struct style_data {
    lv_style_selector_t selector;
    lv_style_t style;
} lv_user_data_style_t;

typedef struct node {
    lv_user_data_type_t type;
    void *data;
} lv_user_data_t;

class LVControlGrid {
    lv_obj_t *gridContainer;
    lv_coord_t *rowDsc;
    lv_coord_t *columnDsc;
    uint8_t rowCount;
    uint8_t columnCount;
    int32_t outerPad;
    int32_t rowPad;
    int32_t columnPad;
    lv_image_dsc_t images[256]{};

public:
    explicit LVControlGrid(lv_obj_t *parent, uint8_t rows = 3, uint8_t columns = 5, int32_t outerPad = 5,
                           int32_t rowPad = 5, int32_t columnPad = 5, bool doTestFill = false);
    ~LVControlGrid();

    void setLayout(uint8_t rows, uint8_t columns);
    void setPadding(int32_t outer, int32_t row, int32_t column);
    [[nodiscard]] esp_err_t setScreenStyle(const Vector<uint8_t> *style_keys, const Vector<int32_t> *data4,
        const Vector<int16_t> *data2, const Vector<uint8_t> *data) const;
    [[nodiscard]] esp_err_t removeScreenStyle(lv_style_selector_t styleSelector) const;

    [[nodiscard]] esp_err_t addImage(uint8_t index, lv_color_format_t format, uint16_t width, uint16_t height, const Vector<uint8_t>* data);
    [[nodiscard]] esp_err_t modifyImage(uint8_t index, uint32_t pixelIndex, const Vector<uint8_t>* data) const;
    [[nodiscard]] esp_err_t removeImage(uint8_t index);

    void testFill() const;
    void clear() const;

    [[nodiscard]] esp_err_t addButton(uint8_t index1, uint8_t index2) const;
    [[nodiscard]] esp_err_t subText(uint8_t index, uint8_t *subIndex, const std::string& text) const;
    [[nodiscard]] esp_err_t subImage(uint8_t index, uint8_t *subIndex, uint8_t imageIndex) const;

    [[nodiscard]] esp_err_t changePosSize(uint8_t index, uint8_t newIndex1, uint8_t newIndex2) const;
    [[nodiscard]] esp_err_t remove(uint8_t index, uint8_t subIndex) const;
    [[nodiscard]] esp_err_t setStyle(uint8_t index, uint8_t subIndex, const Vector<uint8_t> *style_keys,
        const Vector<int32_t> *data4, const Vector<int16_t> *data2, const Vector<uint8_t> *data) const;
    [[nodiscard]] esp_err_t removeStyle(uint8_t index, uint8_t subIndex, lv_style_selector_t styleSelector) const;
    [[nodiscard]] esp_err_t addEventAction(uint8_t index, uint8_t eventType);

    [[nodiscard]] lv_obj_t* screen() const { return lv_obj_get_parent(gridContainer); }
private:
    void updateGridSize() const;
    [[nodiscard]] lv_obj_t *findCellChildByIndex(uint8_t index) const;
    [[nodiscard]] lv_obj_t *findCellChildByIndex(uint8_t index, uint8_t subIndex) const;
    static void addUserData(lv_obj_t *object, lv_user_data_type_t type, void *data);
    static void freeUserData(lv_user_data_t data);
    static void freeUserDataVector(void *data);
    static lv_style_t *getStyleData(lv_obj_t *object, lv_style_selector_t styleSelector, bool createIfNotFound);
    static lv_grad_dsc_t *getBgGradDsc(lv_obj_t *object, lv_style_t *style, lv_style_selector_t styleSelector, bool createIfNotFound);
    static esp_err_t removeStyle(lv_obj_t *object, lv_style_selector_t styleSelector);
    static void alignPivotForScale(lv_obj_t *object, lv_style_t *style, lv_style_selector_t styleSelector);
    static void alignPivotForScaleCB(lv_event_t *event);
    static void alignPivotForScaleForced(lv_obj_t *object, lv_style_t *style, lv_style_selector_t styleSelector);
    static void alignPivotForScaleForcedCB(lv_event_t *event);
    esp_err_t setStyle(lv_obj_t *object, const Vector<uint8_t> *styleKeys, const Vector<int32_t> *data4,
        const Vector<int16_t> *data2, const Vector<uint8_t> *data) const;

    static inline lv_style_value_t getObjStyleProp(lv_obj_t *object, lv_style_prop_t prop, lv_style_selector_t selector);
};

#endif //CONTROL_PANEL_FIRMWARE_LV_CONTROL_GRID_H
