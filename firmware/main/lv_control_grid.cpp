#include "lv_control_grid.h"

#include <main_generated.h>

#include "protocol_utils.h"
#include "src/core/lv_obj_private.h"

#ifdef ESP_PLATFORM
#include "esp_heap_caps.h"
#else
#include <cstdlib>
#endif
#include <cstring>

LVControlGrid::LVControlGrid(lv_obj_t* parent, const uint8_t rows, const uint8_t columns, const int32_t outerPad,
                             const int32_t rowPad, const int32_t columnPad, const bool doTestFill)
            : rowDsc(nullptr), columnDsc(nullptr), outerPad(outerPad), rowPad(rowPad), columnPad(columnPad) {
    gridContainer = lv_obj_create(parent);
    rowCount = 0;
    columnCount = 0;
    lv_obj_null_on_delete(&gridContainer);
    lv_obj_set_scrollbar_mode(gridContainer, LV_SCROLLBAR_MODE_OFF);
    setLayout(rows, columns);
    if (doTestFill) testFill();
}

LVControlGrid::~LVControlGrid() {
    if (gridContainer) {
        clear();
        lv_obj_delete(gridContainer);
    }
    if (rowDsc != nullptr)
        free(rowDsc);
    if (columnDsc != nullptr)
        free(columnDsc);
}

void LVControlGrid::setLayout(const uint8_t rows, const uint8_t columns) {
    clear();
    if (rowDsc != nullptr)
        free(rowDsc);
    if (columnDsc != nullptr)
        free(columnDsc);
    rowDsc = static_cast<lv_coord_t*>(malloc((rows + 1) * sizeof(lv_coord_t)));
    columnDsc = static_cast<lv_coord_t*>(malloc((columns + 1) * sizeof(lv_coord_t)));
    rowCount = rows;
    columnCount = columns;

    for (int i = 0; i < rows; ++i) {
        rowDsc[i] = LV_GRID_FR(1);
    }
    rowDsc[rows] = LV_GRID_TEMPLATE_LAST;
    for (int i = 0; i < columns; ++i) {
        columnDsc[i] = LV_GRID_FR(1);
    }
    columnDsc[columns] = LV_GRID_TEMPLATE_LAST;
    lv_obj_set_grid_dsc_array(gridContainer, columnDsc, rowDsc);

    updateGridSize();
    lv_obj_center(gridContainer);
    lv_obj_set_style_bg_opa(gridContainer, 0, LV_PART_MAIN);
    lv_obj_set_style_radius(gridContainer, 0, LV_PART_MAIN);
    lv_obj_set_style_border_width(gridContainer, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_all(gridContainer, outerPad, LV_PART_MAIN);
    lv_obj_set_style_pad_row(gridContainer, rowPad, LV_PART_MAIN);
    lv_obj_set_style_pad_column(gridContainer, columnPad, LV_PART_MAIN);
}
void LVControlGrid::setPadding(const int32_t outer, const int32_t row, const int32_t column) {
    outerPad = outer;
    rowPad = row;
    columnPad = column;
    updateGridSize();
    lv_obj_set_style_pad_all(gridContainer, outer, LV_PART_MAIN);
    lv_obj_set_style_pad_row(gridContainer, row, LV_PART_MAIN);
    lv_obj_set_style_pad_column(gridContainer, column, LV_PART_MAIN);
}

esp_err_t LVControlGrid::setScreenStyle(const Vector<uint8_t>* style_keys, const Vector<int32_t>* data4,
    const Vector<int16_t>* data2, const Vector<uint8_t>* data) const {
    lv_obj_t *object = screen();
    if (object == nullptr) return ESP_ERR_NOT_FOUND;
    return setStyle(object, style_keys, data4, data2, data);
}

esp_err_t LVControlGrid::removeScreenStyle(const lv_style_selector_t styleSelector) const {
    lv_obj_t *object = screen();
    if (object == nullptr) return ESP_ERR_NOT_FOUND;
    return removeStyle(object, styleSelector);
}

esp_err_t LVControlGrid::addImage(uint8_t index, lv_color_format_t format, const uint16_t width, const uint16_t height, const Vector<uint8_t>* data) {
    if (images[index].data != nullptr) {
        esp_err_t error = removeImage(index);
        if (error != ESP_OK) return error;
    }
    const uint8_t bytesPerPixel = LV_COLOR_FORMAT_GET_SIZE(format);
    void* imageData = heap_caps_malloc(bytesPerPixel * width * height, MALLOC_CAP_SPIRAM);
    if (imageData == nullptr) {
        ESP_LOGE(CONTROL_GRID_TAG, "Couldn't allocate memory for image with index %d (format: 0x%02X; width: %d; height: %d)", index, format, width, height);
        return ESP_ERR_NO_MEM;
    }
    const lv_image_dsc_t imageDsc = {
        .header = {
            .magic = LV_IMAGE_HEADER_MAGIC,
            .cf = format,
            .flags = 0,
            .w = width,
            .h = height,
            .stride = static_cast<uint32_t>(width * bytesPerPixel),
            .reserved_2 = 0
        },
        .data_size = static_cast<uint32_t>(width * height * bytesPerPixel),
        .data = static_cast<const uint8_t*>(imageData),
        .reserved = nullptr,
        .reserved_2 = nullptr,
    };
    images[index] = imageDsc;
    memcpy(imageData, data->Data(), data->size());
    return ESP_OK;
}
esp_err_t LVControlGrid::modifyImage(uint8_t index, const uint32_t pixelIndex, const Vector<uint8_t>* data) const {
    if (images[index].data == nullptr) {
        ESP_LOGE(CONTROL_GRID_TAG, "Image with index %d can't be modified, because it is not valid", index);
        return ESP_ERR_NOT_FOUND;
    }
    const uint8_t bytesPerPixel = LV_COLOR_FORMAT_GET_SIZE(images[index].header.cf);
    if (images[index].data_size < (data->size() + (pixelIndex * bytesPerPixel))) {
        ESP_LOGE(CONTROL_GRID_TAG, "Image with index %d can't be modified, because the data is out of bounds", index);
        return ESP_ERR_INVALID_ARG;
    }
    memcpy(const_cast<uint8_t*>(images[index].data + (pixelIndex * bytesPerPixel)), data->Data(), data->size());
    return ESP_OK;
}
esp_err_t LVControlGrid::removeImage(const uint8_t index) {
    if (images[index].data == nullptr) {
        ESP_LOGW(CONTROL_GRID_TAG, "The image with index %d has already been removed", index);
        return ESP_ERR_NOT_FOUND;
    }
    heap_caps_free(const_cast<uint8_t*>(images[index].data));
    images[index].data_size = 0;
    images[index].data = nullptr;
    return ESP_OK;
}

void LVControlGrid::testFill() const {
    for (int row = 0; row < rowCount; ++row) {
        for (int column = 0; column < columnCount; ++column) {
            lv_obj_t* obj = lv_button_create(gridContainer);
            lv_obj_set_grid_cell(obj, LV_GRID_ALIGN_STRETCH, column, 1,
                                 LV_GRID_ALIGN_STRETCH, row, 1);
            lv_obj_set_style_opa(obj, 150, LV_PART_MAIN);
            lv_obj_t* label = lv_label_create(obj);
            lv_label_set_text_fmt(label, "c%d, r%d", column, row);
            lv_obj_set_align(label, LV_ALIGN_BOTTOM_RIGHT);
            lv_obj_set_style_text_font(label, &lv_font_montserrat_14, LV_PART_MAIN);
        }
    }
}
void LVControlGrid::clear() const {
    while (lv_obj_get_child_count(gridContainer) > 0) {
        lv_obj_delete(lv_obj_get_child(gridContainer, 0));
    }
}

esp_err_t LVControlGrid::addButton(uint8_t index1, uint8_t index2) const {
    int32_t row = index1 / columnCount;
    int32_t column = index1 % columnCount;
    int32_t rowSpan = (index2 / columnCount) - row;
    int32_t columnSpan = (index2 % columnCount) - column;
    if (rowSpan < 0) {
        row += rowSpan;
        rowSpan = -rowSpan;
    }
    if (columnSpan < 0) {
        column += columnSpan;
        columnSpan = -columnSpan;
    }
    rowSpan++;
    columnSpan++;

    const uint32_t childCount = lv_obj_get_child_count(gridContainer);
    for (int i = 0; i < childCount; ++i) {
        const lv_obj_t *child = lv_obj_get_child(gridContainer, i);
        const int32_t childRow = lv_obj_get_style_grid_cell_row_pos(child, LV_PART_MAIN);
        const int32_t childColumn = lv_obj_get_style_grid_cell_column_pos(child, LV_PART_MAIN);
        const int32_t childRow2 = childRow + lv_obj_get_style_grid_cell_row_span(child, LV_PART_MAIN);
        const int32_t childColumn2 = childColumn + lv_obj_get_style_grid_cell_column_span(child, LV_PART_MAIN);
        if (childColumn < (column + columnSpan) && childColumn2 > column &&
            childRow < (row + rowSpan) && childRow2 > row) {
            ESP_LOGE(CONTROL_GRID_TAG, "Tried to create button from cell %d to cell %d, but is overlapping with %d", index1, index2, (childRow * columnCount) + childColumn);
            return ESP_ERR_NOT_ALLOWED;
        }
    }

    lv_obj_t* obj = lv_button_create(gridContainer);
    lv_obj_set_grid_cell(obj, LV_GRID_ALIGN_STRETCH, column, columnSpan,
                         LV_GRID_ALIGN_STRETCH, row, rowSpan);
    lv_obj_update_layout(obj);
    return ESP_OK;
}
esp_err_t LVControlGrid::subText(const uint8_t index, uint8_t* subIndex, const std::string& text) const {
    lv_obj_t *object = findCellChildByIndex(index);
    if (object == nullptr) return ESP_ERR_NOT_FOUND;

    if (*subIndex == 0) {
        lv_obj_t *label = lv_label_create(object);
        lv_obj_center(label);
        lv_label_set_text(label, text.c_str());
        *subIndex = lv_obj_get_child_count(object);
        return ESP_OK;
    }
    lv_obj_t *label = lv_obj_get_child(object, *subIndex - 1);
    if (label == nullptr) return ESP_ERR_NOT_FOUND;
    lv_label_set_text(label, text.c_str());
    return ESP_OK;
}
esp_err_t LVControlGrid::subImage(const uint8_t index, uint8_t* subIndex, const uint8_t imageIndex) const {
    lv_obj_t *object = findCellChildByIndex(index);
    if (object == nullptr) return ESP_ERR_NOT_FOUND;

    if (*subIndex == 0) {
        lv_obj_t *image = lv_image_create(object);
        lv_image_set_src(image, images + imageIndex);
        lv_image_set_inner_align(image, LV_IMAGE_ALIGN_STRETCH);
        *subIndex = lv_obj_get_child_count(object);
        return ESP_OK;
    }
    lv_obj_t *image = lv_obj_get_child(object, *subIndex - 1);
    if (image == nullptr) return ESP_ERR_NOT_FOUND;
    lv_image_set_src(image, images + imageIndex);
    return ESP_OK;
}

esp_err_t LVControlGrid::changePosSize(const uint8_t index, const uint8_t newIndex1, const uint8_t newIndex2) const {
    lv_obj_t *object = findCellChildByIndex(index);
    if (object == nullptr) return ESP_ERR_NOT_FOUND;
    int32_t row = newIndex1 / columnCount;
    int32_t column = newIndex1 % columnCount;
    int32_t rowSpan = (newIndex2 / columnCount) - row;
    int32_t columnSpan = (newIndex2 % columnCount) - column;
    if (rowSpan < 0) {
        row += rowSpan;
        rowSpan = -rowSpan;
    }
    if (columnSpan < 0) {
        column += columnSpan;
        columnSpan = -columnSpan;
    }
    rowSpan++;
    columnSpan++;
    lv_obj_set_style_grid_cell_row_pos(object, row, LV_PART_MAIN);
    lv_obj_set_style_grid_cell_column_pos(object, column, LV_PART_MAIN);
    lv_obj_set_style_grid_cell_row_span(object, rowSpan, LV_PART_MAIN);
    lv_obj_set_style_grid_cell_column_span(object, columnSpan, LV_PART_MAIN);
    return ESP_OK;
}
esp_err_t LVControlGrid::remove(const uint8_t index, const uint8_t subIndex) const {
    lv_obj_t *object = findCellChildByIndex(index, subIndex);
    if (object == nullptr) return ESP_ERR_NOT_FOUND;
    lv_obj_delete(object);
    return ESP_OK;
}
esp_err_t LVControlGrid::setStyle(const uint8_t index, const uint8_t subIndex, const Vector<uint8_t>* style_keys,
    const Vector<int32_t>* data4, const Vector<int16_t>* data2, const Vector<uint8_t>* data) const {
    lv_obj_t *object = findCellChildByIndex(index, subIndex);
    if (object == nullptr) return ESP_ERR_NOT_FOUND;
    return setStyle(object, style_keys, data4, data2, data);
}
esp_err_t LVControlGrid::removeStyle(const uint8_t index, const uint8_t subIndex, const lv_style_selector_t styleSelector) const {
    lv_obj_t *object = findCellChildByIndex(index, subIndex);
    if (object == nullptr) return ESP_ERR_NOT_FOUND;
    return removeStyle(object, styleSelector);
}
esp_err_t LVControlGrid::addEventAction(uint8_t index, uint8_t eventType) {
    // lv_obj_t *object = findCellChildByIndex(cg, index);
    // if (object == nullptr) return;
    // if (eventType <= PressedEvent) {
    //     lv_obj_add_event_cb(object, cellEventActionCB, eventType, (void*) cg);
    //     lv_obj_remove_flag(object, LV_OBJ_FLAG_GESTURE_BUBBLE);
    // } else if (eventType <= ReleasedEvent) {
    //     lv_obj_add_event_cb(object, cellEventActionCB, eventType+1, (void*) cg);
    // } else if (eventType == GestureEvent) {
    //     lv_obj_add_event_cb(object, cellEventActionCB, LV_EVENT_GESTURE, (void*) cg);
    //     lv_obj_remove_flag(object, LV_OBJ_FLAG_GESTURE_BUBBLE);
    // }
    return ESP_OK;
}


void LVControlGrid::updateGridSize() const {
    const lv_obj_t *screen = lv_obj_get_parent(gridContainer);
    const int cell_width = ((lv_obj_get_width(screen) - (2 * outerPad) + columnPad) / columnCount) - columnPad;
    const int cell_height = ((lv_obj_get_height(screen) - (2 * outerPad) + rowPad) / rowCount) - rowPad;
    const int cell_size = cell_height < cell_width ? cell_height : cell_width;
    lv_obj_set_size(gridContainer, ((cell_size + columnPad) * columnCount) - columnPad + (2 * outerPad), ((cell_size + rowPad) * rowCount) - rowPad + (2 * outerPad));
}
lv_obj_t *LVControlGrid::findCellChildByIndex(const uint8_t index) const {
    const uint8_t row = index / columnCount;
    const uint8_t column = index % columnCount;
    const uint32_t childCount = lv_obj_get_child_count(gridContainer);
    for (int i = 0; i < childCount; ++i) {
        lv_obj_t *child = lv_obj_get_child(gridContainer, i);
        const int32_t rowSpan = row - lv_obj_get_style_grid_cell_row_pos(child, LV_PART_MAIN);
        const int32_t columnSpan = column - lv_obj_get_style_grid_cell_column_pos(child, LV_PART_MAIN);
        if (rowSpan >= 0 && rowSpan < lv_obj_get_style_grid_cell_row_span(child, LV_PART_MAIN) &&
            columnSpan >= 0 && columnSpan < lv_obj_get_style_grid_cell_column_span(child, LV_PART_MAIN)) {
            return child;
            }
    }
    return nullptr;
}
lv_obj_t* LVControlGrid::findCellChildByIndex(const uint8_t index, const uint8_t subIndex) const {
    lv_obj_t *object = findCellChildByIndex(index);
    if (object != nullptr && subIndex != 0)
        object = lv_obj_get_child(object, subIndex - 1);
    return object;
}
void LVControlGrid::addUserData(lv_obj_t *object, const lv_user_data_type_t type, void *data) {
    auto userData = static_cast<std::vector<lv_user_data_t>*>(lv_obj_get_user_data(object));
    if (userData == nullptr) {
        userData = new std::vector<lv_user_data_t>();
        lv_obj_set_external_data(object, userData, freeUserDataVector);
    }
    userData->push_back({
        .type = type,
        .data = data,
    });
}
void LVControlGrid::freeUserData(const lv_user_data_t data) {
    if (data.type == LV_USER_DATA_TYPE_STYLE_DATA) {
        auto *styleData = static_cast<lv_user_data_style_t*>(data.data);
        lv_style_reset(&styleData->style);
    }
    free(data.data);
}
void LVControlGrid::freeUserDataVector(void* data) {
    const auto userData = static_cast<std::vector<lv_user_data_t>*>(data);
    for (const auto dataNode : *userData)
        freeUserData(dataNode);
    delete userData;
}
lv_style_t* LVControlGrid::getStyleData(lv_obj_t* object, const lv_style_selector_t styleSelector, const bool createIfNotFound) {
    auto userData = static_cast<std::vector<lv_user_data_t>*>(lv_obj_get_user_data(object));
    if (userData != nullptr) {
        for (auto [type, data] : *userData) {
            if (type != LV_USER_DATA_TYPE_STYLE_DATA) continue;
            auto *styleData = static_cast<lv_user_data_style_t*>(data);
            if (styleData->selector == styleSelector) return &styleData->style;
        }
    }
    if (!createIfNotFound) return nullptr;
    auto *styleData = static_cast<lv_user_data_style_t*>(malloc(sizeof(lv_user_data_style_t)));
    styleData->selector = styleSelector;
    lv_style_t* style = &styleData->style;
    lv_style_init(style);
    addUserData(object, LV_USER_DATA_TYPE_STYLE_DATA, &styleData);
    lv_obj_add_style(object, style, styleSelector);
    return style;
}
lv_grad_dsc_t* LVControlGrid::getBgGradDsc(lv_obj_t *object, lv_style_t *style, const lv_style_selector_t styleSelector, const bool createIfNotFound) {
    lv_grad_dsc_t *gradDsc = nullptr;
    auto userData = static_cast<std::vector<lv_user_data_t>*>(lv_obj_get_user_data(object));
    if (userData != nullptr) {
        for (auto [type, data] : *userData) {
            if (type != LV_USER_DATA_TYPE_GRAD_DSC) continue;
            auto *gradDscData = static_cast<lv_user_data_grad_dsc_t*>(data);
            if (gradDscData->selector == styleSelector) return &gradDscData->grad_dsc;
            if (createIfNotFound && gradDsc == nullptr && ((styleSelector & gradDscData->selector) != 0 ||
                ((gradDscData->selector & 0xFFFF) == 0 && (styleSelector & 0xFF0000) == (gradDscData->selector & 0xFF0000))))
                gradDsc = &gradDscData->grad_dsc;
        }
    }
    if (!createIfNotFound) return nullptr;
    auto *gradDscData = static_cast<lv_user_data_grad_dsc_t*>(malloc(sizeof(lv_user_data_grad_dsc_t)));
    gradDscData->selector = styleSelector;
    if (gradDsc != nullptr) {
        memcpy(&gradDscData->grad_dsc, gradDsc, sizeof(lv_grad_dsc_t));
        gradDsc = &gradDscData->grad_dsc;
    } else {
        gradDsc = &gradDscData->grad_dsc;
        memset(gradDsc, 0, sizeof(lv_grad_dsc_t));
        const uint16_t originalState = object->state;
        object->state = lv_obj_style_get_selector_state(styleSelector);
        gradDsc->stops[0].color = lv_obj_get_style_bg_color(object, lv_obj_style_get_selector_part(styleSelector));
        gradDsc->stops[0].opa = lv_obj_get_style_bg_main_opa(object, lv_obj_style_get_selector_part(styleSelector));
        gradDsc->stops[0].frac = lv_obj_get_style_bg_main_stop(object, lv_obj_style_get_selector_part(styleSelector));
        gradDsc->stops[1].color = lv_obj_get_style_bg_grad_color(object, lv_obj_style_get_selector_part(styleSelector));
        gradDsc->stops[1].opa = lv_obj_get_style_bg_grad_opa(object, lv_obj_style_get_selector_part(styleSelector));
        gradDsc->stops[1].frac = lv_obj_get_style_bg_grad_stop(object, lv_obj_style_get_selector_part(styleSelector));
        gradDsc->stops_count = LV_GRADIENT_MAX_STOPS;
        gradDsc->dir = lv_obj_get_style_bg_grad_dir(object, lv_obj_style_get_selector_part(styleSelector));
        gradDsc->params.radial.end_extent.x = INT32_MIN;
        object->state = originalState;
    }
    addUserData(object, LV_USER_DATA_TYPE_GRAD_DSC, gradDscData);
    lv_style_set_bg_grad(style, gradDsc);
    return gradDsc;
}
esp_err_t LVControlGrid::removeStyle(lv_obj_t* object, lv_style_selector_t styleSelector) {
    const auto userData = static_cast<std::vector<lv_user_data_t>*>(lv_obj_get_user_data(object));
    lv_state_t state = lv_obj_style_get_selector_state(styleSelector);
    lv_part_t part = lv_obj_style_get_selector_part(styleSelector);
    std::erase_if(*userData, [object, state, part](const lv_user_data_t data) {
        if (data.type == LV_USER_DATA_TYPE_STYLE_DATA) {
            const auto *styleData = static_cast<lv_user_data_style_t*>(data.data);
            if ((state != lv_obj_style_get_selector_state(styleData->selector) && state != LV_STATE_ANY) ||
                (part != lv_obj_style_get_selector_part(styleData->selector) && part != LV_PART_ANY))
                return false;
            lv_obj_remove_style(object, &styleData->style, static_cast<lv_style_selector_t>(LV_PART_ANY) | static_cast<lv_style_selector_t>(LV_STATE_ANY));
            freeUserData(data);
            return true;
        }
        if (data.type == LV_USER_DATA_TYPE_GRAD_DSC) {
            const auto *gradDscData = static_cast<lv_user_data_grad_dsc_t*>(data.data);
            if ((state != lv_obj_style_get_selector_state(gradDscData->selector) && state != LV_STATE_ANY) ||
                (part != lv_obj_style_get_selector_part(gradDscData->selector) && part != LV_PART_ANY))
                return false;
            freeUserData(data);
            return true;
        }
        return false;
    });
    return ESP_OK;
}
void LVControlGrid::alignPivotForScale(lv_obj_t *object, lv_style_t *style, const lv_style_selector_t styleSelector) {
    const auto align = static_cast<lv_align_t>(getObjStyleProp(object, LV_STYLE_ALIGN, styleSelector).num);
    lv_style_value_t xTransformValue;
    lv_style_res_t result = lv_style_get_prop(style, LV_STYLE_TRANSFORM_SCALE_X, &xTransformValue);
    if (result == LV_STYLE_RES_FOUND && xTransformValue.num != LV_SCALE_NONE) {
        if (align == LV_ALIGN_TOP_LEFT || align == LV_ALIGN_LEFT_MID || align == LV_ALIGN_BOTTOM_LEFT)
            lv_style_set_transform_pivot_x(style, 0);
        if (align == LV_ALIGN_TOP_MID || align == LV_ALIGN_CENTER || align == LV_ALIGN_BOTTOM_MID)
            lv_style_set_transform_pivot_x(style, lv_obj_get_width(object) / 2);
        if (align == LV_ALIGN_TOP_RIGHT || align == LV_ALIGN_RIGHT_MID || align == LV_ALIGN_BOTTOM_RIGHT)
            lv_style_set_transform_pivot_x(style, lv_obj_get_width(object));
    }
    lv_style_value_t yTransformValue;
    result = lv_style_get_prop(style, LV_STYLE_TRANSFORM_SCALE_Y, &yTransformValue);
    if (result == LV_STYLE_RES_FOUND && yTransformValue.num != LV_SCALE_NONE) {
        if (align == LV_ALIGN_TOP_LEFT || align == LV_ALIGN_TOP_MID || align == LV_ALIGN_TOP_RIGHT)
            lv_style_set_transform_pivot_y(style, 0);
        if (align == LV_ALIGN_LEFT_MID || align == LV_ALIGN_CENTER || align == LV_ALIGN_RIGHT_MID)
            lv_style_set_transform_pivot_y(style, lv_obj_get_height(object) / 2);
        if (align == LV_ALIGN_BOTTOM_LEFT || align == LV_ALIGN_BOTTOM_MID || align == LV_ALIGN_BOTTOM_RIGHT)
            lv_style_set_transform_pivot_y(style, lv_obj_get_height(object));
    }
}

void LVControlGrid::alignPivotForScaleCB(lv_event_t *event) {
    if (lv_event_get_code(event) != LV_EVENT_SIZE_CHANGED) return;
    auto *object = static_cast<lv_obj_t*>(lv_event_get_target(event));
    const auto userData = static_cast<std::vector<lv_user_data_t>*>(lv_obj_get_user_data(object));
    if (userData == nullptr) return;
    for (auto [type, data] : *userData) {
        if (type != LV_USER_DATA_TYPE_STYLE_DATA) continue;
        auto *styleData = static_cast<lv_user_data_style_t*>(data);
        alignPivotForScale(object, &styleData->style, styleData->selector);
    }
}
void LVControlGrid::alignPivotForScaleForced(lv_obj_t *object, lv_style_t *style, const lv_style_selector_t styleSelector) {
    const auto align = static_cast<lv_align_t>(getObjStyleProp(object, LV_STYLE_ALIGN, styleSelector).num);
    lv_style_value_t xPivotValue;
    lv_style_res_t result = lv_style_get_prop(style, LV_STYLE_TRANSFORM_PIVOT_X, &xPivotValue);
    int32_t xPivotExpected = 0;
    if (align == LV_ALIGN_TOP_MID || align == LV_ALIGN_CENTER || align == LV_ALIGN_BOTTOM_MID)
        xPivotExpected = lv_obj_get_width(object) / 2;
    if (align == LV_ALIGN_TOP_RIGHT || align == LV_ALIGN_RIGHT_MID || align == LV_ALIGN_BOTTOM_RIGHT)
        xPivotExpected = lv_obj_get_width(object);
    if (result == LV_STYLE_RES_NOT_FOUND || xPivotExpected != xPivotValue.num)
        lv_style_set_transform_pivot_x(style, xPivotExpected);
    lv_style_value_t yPivotValue;
    result = lv_style_get_prop(style, LV_STYLE_TRANSFORM_PIVOT_Y, &yPivotValue);
    int32_t yPivotExpected = 0;
    if (align == LV_ALIGN_LEFT_MID || align == LV_ALIGN_CENTER || align == LV_ALIGN_RIGHT_MID)
        yPivotExpected = lv_obj_get_height(object) / 2;
    if (align == LV_ALIGN_BOTTOM_LEFT || align == LV_ALIGN_BOTTOM_MID || align == LV_ALIGN_BOTTOM_RIGHT)
        yPivotExpected =  lv_obj_get_height(object);
    if (result == LV_STYLE_RES_NOT_FOUND || yPivotExpected != yPivotValue.num)
        lv_style_set_transform_pivot_y(style, yPivotExpected);
}
void LVControlGrid::alignPivotForScaleForcedCB(lv_event_t *event) {
    if (lv_event_get_code(event) != LV_EVENT_SIZE_CHANGED) return;
    auto *object = static_cast<lv_obj_t*>(lv_event_get_target(event));
    const auto userData = static_cast<std::vector<lv_user_data_t>*>(lv_obj_get_user_data(object));
    if (userData == nullptr) return;
    for (auto [type, data] : *userData) {
        if (type != LV_USER_DATA_TYPE_STYLE_DATA) continue;
        auto *styleData = static_cast<lv_user_data_style_t*>(data);
        alignPivotForScaleForced(object, &styleData->style, styleData->selector);
    }
}
esp_err_t LVControlGrid::setStyle(lv_obj_t* object, const Vector<uint8_t>* styleKeys,
                                  const Vector<int32_t>* data4, const Vector<int16_t>* data2, const Vector<uint8_t>* data) const {
    if (styleKeys->empty()) return ESP_OK;
    uoffset_t data4Index = 0;
    uoffset_t data2Index = 0;
    uoffset_t dataIndex = 0;
    lv_style_selector_t styleSelector = 0;
    if (styleKeys->Get(0) == StyleKeys_SetStyleSelector) {
        if (data4->empty()) return ESP_ERR_INVALID_SIZE;
        styleSelector = data4->Get(0);
        data4Index++;
    }
    lv_style_t *style = getStyleData(object, styleSelector, true);
    for (uoffset_t i = data4Index; i < styleKeys->size(); ++i) {
        const auto styleKey = static_cast<StyleKeys>(styleKeys->Get(i));
        const bool considerScale = styleKey == StyleKeys_ConsiderScale;
        if (considerScale) {
            i++;
            if (i >= styleKeys->size()) break;
        }
        if (styleKey <= StyleKeys_NumberStyleKeyMax) {
            if (data4Index >= data4->size()) return ESP_ERR_INVALID_SIZE;
            int32_t styleData = data4->Get(data4Index);
            data4Index++;
            if (considerScale) {
                if (styleKey == StyleKeys_PadTop || styleKey == StyleKeys_PadBottom || styleKey == StyleKeys_MarginTop ||
                    styleKey == StyleKeys_MarginBottom || styleKey == StyleKeys_ShadowOffsetY ||
                    styleKey == StyleKeys_TextLineSpace || styleKey == StyleKeys_DropShadowOffsetY ||
                    (styleKey >= StyleKeys_Height && styleKey <= StyleKeys_MaxHeight)) {
                    styleData = (styleData << 8) / getObjStyleProp(object, LV_STYLE_TRANSFORM_SCALE_Y, styleSelector).num;
                } else {
                    styleData = (styleData << 8) / getObjStyleProp(object, LV_STYLE_TRANSFORM_SCALE_X, styleSelector).num;
                }
            }
            switch (styleKey) {
            case StyleKeys_SetStyleSelector: {
                lv_obj_refresh_style(object, lv_obj_style_get_selector_part(styleSelector), LV_STYLE_PROP_ANY);
                styleSelector = styleData;
                style = getStyleData(object, styleSelector, true);
                break;
            }
            case StyleKeys_PadAll:
                lv_style_set_pad_all(style, styleData);
                break;
            case StyleKeys_PadTop:
                lv_style_set_pad_top(style, styleData);
                break;
            case StyleKeys_PadBottom:
                lv_style_set_pad_bottom(style, styleData);
                break;
            case StyleKeys_PadLeft:
                lv_style_set_pad_left(style, styleData);
                break;
            case StyleKeys_PadRight:
                lv_style_set_pad_right(style, styleData);
                break;
            case StyleKeys_MarginAll:
                lv_style_set_margin_all(style, styleData);
                break;
            case StyleKeys_MarginTop:
                lv_style_set_margin_top(style, styleData);
                break;
            case StyleKeys_MarginBottom:
                lv_style_set_margin_bottom(style, styleData);
                break;
            case StyleKeys_MarginLeft:
                lv_style_set_margin_left(style, styleData);
                break;
            case StyleKeys_MarginRight:
                lv_style_set_margin_right(style, styleData);
                break;
            case StyleKeys_BorderWidth:
                lv_style_set_border_width(style, styleData);
                break;
            case StyleKeys_OutlineWidth:
                lv_style_set_outline_width(style, styleData);
                break;
            case StyleKeys_OutlinePad:
                lv_style_set_outline_pad(style, styleData);
                break;
            case StyleKeys_ShadowWidth:
                lv_style_set_shadow_width(style, styleData);
                break;
            case StyleKeys_ShadowOffsetX:
                lv_style_set_shadow_offset_x(style, styleData);
                break;
            case StyleKeys_ShadowOffsetY:
                lv_style_set_shadow_offset_y(style, styleData);
                break;
            case StyleKeys_ShadowSpread:
                lv_style_set_shadow_spread(style, styleData);
                break;
            case StyleKeys_TextLetterSpace:
                lv_style_set_text_letter_space(style, styleData);
                break;
            case StyleKeys_TextLineSpace:
                lv_style_set_text_line_space(style, styleData);
                break;
            case StyleKeys_TextOutlineStrokeWidth:
                lv_style_set_text_outline_stroke_width(style, styleData);
                break;
            case StyleKeys_BlurRadius:
                lv_style_set_blur_radius(style, styleData);
                break;
            case StyleKeys_DropShadowRadius:
                lv_style_set_drop_shadow_radius(style, styleData);
                break;
            case StyleKeys_DropShadowOffsetX:
                lv_style_set_drop_shadow_offset_x(style, styleData);
                break;
            case StyleKeys_DropShadowOffsetY:
                lv_style_set_drop_shadow_offset_y(style, styleData);
                break;
            case StyleKeys_Width:
                lv_style_set_width(style, styleData);
                break;
            case StyleKeys_MinWidth:
                lv_style_set_min_width(style, styleData);
                break;
            case StyleKeys_MaxWidth:
                lv_style_set_max_width(style, styleData);
                break;
            case StyleKeys_Height:
                lv_style_set_height(style, styleData);
                break;
            case StyleKeys_MinHeight:
                lv_style_set_min_height(style, styleData);
                break;
            case StyleKeys_MaxHeight:
                lv_style_set_max_height(style, styleData);
                break;
            case StyleKeys_Length:
                lv_style_set_length(style, styleData);
                break;
            case StyleKeys_X:
                lv_style_set_x(style, styleData);
                break;
            case StyleKeys_Y:
                lv_style_set_y(style, styleData);
                break;
            case StyleKeys_TransformWidth:
                lv_style_set_transform_width(style, styleData);
                break;
            case StyleKeys_TransformHeight:
                lv_style_set_transform_height(style, styleData);
                break;
            case StyleKeys_TranslateX:
                lv_style_set_translate_x(style, styleData);
                break;
            case StyleKeys_TranslateY:
                lv_style_set_translate_y(style, styleData);
                break;
            case StyleKeys_TranslateRadial:
                lv_style_set_translate_radial(style, styleData);
                break;
            case StyleKeys_TranslateScale:
                lv_style_set_transform_scale(style, styleData);
                lv_obj_remove_event_cb(object, alignPivotForScaleCB);
                lv_obj_add_event_cb(object, alignPivotForScaleCB, LV_EVENT_SIZE_CHANGED, nullptr);
                alignPivotForScale(object, style, styleSelector);
                break;
            case StyleKeys_TransformScaleX:
                lv_style_set_transform_scale_x(style, styleData);
                lv_obj_remove_event_cb(object, alignPivotForScaleCB);
                lv_obj_add_event_cb(object, alignPivotForScaleCB, LV_EVENT_SIZE_CHANGED, nullptr);
                alignPivotForScale(object, style, styleSelector);
                break;
            case StyleKeys_TransformScaleY:
                lv_style_set_transform_scale_y(style, styleData);
                lv_obj_remove_event_cb(object, alignPivotForScaleCB);
                lv_obj_add_event_cb(object, alignPivotForScaleCB, LV_EVENT_SIZE_CHANGED, nullptr);
                alignPivotForScale(object, style, styleSelector);
                break;
            case StyleKeys_TransformRotation:
                lv_style_set_transform_rotation(style, styleData);
                break;
            case StyleKeys_TransformPivotX:
                lv_style_set_transform_pivot_x(style, styleData);
                break;
            case StyleKeys_TransformPivotY:
                lv_style_set_transform_pivot_y(style, styleData);
                break;
            case StyleKeys_TransformSkewX:
                lv_style_set_transform_skew_x(style, styleData);
                break;
            case StyleKeys_TransformSkewY:
                lv_style_set_transform_skew_y(style, styleData);
                break;
            case StyleKeys_Radius:
                lv_style_set_radius(style, styleData);
                break;
            case StyleKeys_RadiusOffset:
                lv_style_set_radial_offset(style, styleData);
                break;
            case StyleKeys_RotarySensitivity:
                lv_style_set_rotary_sensitivity(style, styleData);
                break;
            case StyleKeys_BackgroundGradParams1: {
                lv_grad_dsc_t *gradDsc = getBgGradDsc(object, style, styleSelector, true);
                if (gradDsc->params.radial.focal_extent.x >= gradDsc->params.radial.focal.x)
                    gradDsc->params.radial.focal_extent.x = styleData + (gradDsc->params.radial.focal_extent.x - gradDsc->params.radial.focal.x);
                gradDsc->params.linear.start.x = styleData;
                break;
            }
            case StyleKeys_BackgroundGradParams2: {
                lv_grad_dsc_t *gradDsc = getBgGradDsc(object, style, styleSelector, true);
                if (gradDsc->params.radial.focal_extent.x >= gradDsc->params.radial.focal.x)
                    gradDsc->params.radial.focal_extent.y = styleData;
                gradDsc->params.linear.start.y = styleData;
                break;
            }
            case StyleKeys_BackgroundGradLinearEndX:
                getBgGradDsc(object, style, styleSelector, true)->params.linear.end.x = styleData;
                break;
            case StyleKeys_BackgroundGradLinearEndY:
                getBgGradDsc(object, style, styleSelector, true)->params.linear.end.y = styleData;
                break;
            case StyleKeys_BackgroundGradRadialEndX: {
                lv_grad_dsc_t *gradDsc = getBgGradDsc(object, style, styleSelector, true);
                if (gradDsc->params.radial.end_extent.x > gradDsc->params.radial.end.x)
                    gradDsc->params.radial.end_extent.x = styleData + (gradDsc->params.radial.end_extent.x - gradDsc->params.radial.end.x);
                gradDsc->params.radial.end.x = styleData;
                break;
            }
            case StyleKeys_BackgroundGradRadialEndY: {
                lv_grad_dsc_t *gradDsc = getBgGradDsc(object, style, styleSelector, true);
                if (gradDsc->params.radial.end_extent.x > gradDsc->params.radial.end.x)
                    gradDsc->params.radial.end_extent.y = styleData;
                gradDsc->params.radial.end.y = styleData;
                break;
            }
            case StyleKeys_BackgroundGradRadialFocalRadius: {
                lv_grad_dsc_t *gradDsc = getBgGradDsc(object, style, styleSelector, true);
                styleData = abs(styleData);
                if (styleData == abs(gradDsc->params.radial.end_extent.x - gradDsc->params.radial.end.x)
                    && gradDsc->params.radial.focal.x == gradDsc->params.radial.end.x
                    && gradDsc->params.radial.focal.y == gradDsc->params.radial.end.y)
                    styleData++;
                gradDsc->params.radial.focal_extent.x = gradDsc->params.radial.focal.x + styleData;
                gradDsc->params.radial.focal_extent.y = gradDsc->params.radial.focal.y;
                break;
            }
            case StyleKeys_BackgroundGradRadialEndRadius: {
                lv_grad_dsc_t *gradDsc = getBgGradDsc(object, style, styleSelector, true);
                styleData = abs(styleData);
                if (styleData == 0 || (styleData == abs(gradDsc->params.radial.focal_extent.x - gradDsc->params.radial.focal.x)
                    && gradDsc->params.radial.focal.x == gradDsc->params.radial.end.x
                    && gradDsc->params.radial.focal.y == gradDsc->params.radial.end.y))
                    styleData++;
                gradDsc->params.radial.end_extent.x = gradDsc->params.radial.end.x + styleData;
                gradDsc->params.radial.end_extent.y = gradDsc->params.radial.end.y;
                break;
            }
            default: return ESP_ERR_NOT_SUPPORTED;
            }
        } else if (styleKey <= StyleKeys_ColorOpacityStyleKeyMax) {
            if (data4Index >= data4->size()) return ESP_ERR_INVALID_SIZE;
            const uint32_t rawData = data4->Get(data4Index);
            data4Index++;
            const lv_color_t color = lv_color_hex(rawData >> 8);
            const lv_opa_t opa = rawData & 0xFF;
            switch (styleKey) {
            case StyleKeys_BackgroundColor: {
                lv_style_set_bg_color(style, color);
                lv_style_set_bg_opa(style, opa);
                lv_grad_dsc_t *gradDsc = getBgGradDsc(object, style, styleSelector, false);
                if (gradDsc != nullptr)
                    gradDsc->stops[0].color = color;
                break;
            }
            case StyleKeys_BackgroundGradColor: {
                lv_style_set_bg_grad_color(style, color);
                lv_style_set_bg_grad_opa(style, opa);
                lv_grad_dsc_t *gradDsc = getBgGradDsc(object, style, styleSelector, false);
                if (gradDsc != nullptr) {
                    gradDsc->stops[1].color = color;
                    gradDsc->stops[1].opa = opa;
                }
                break;
            }
            case StyleKeys_BackgroundImageRecolor:
                lv_style_set_bg_image_recolor(style, color);
                lv_style_set_bg_image_recolor_opa(style, opa);
                break;
            case StyleKeys_BorderColor:
                lv_style_set_border_color(style, color);
                lv_style_set_border_opa(style, opa);
                break;
            case StyleKeys_OutlineColor:
                lv_style_set_outline_color(style, color);
                lv_style_set_outline_opa(style, opa);
                break;
            case StyleKeys_ShadowColor:
                lv_style_set_shadow_color(style, color);
                lv_style_set_shadow_opa(style, opa);
                break;
            case StyleKeys_TextColor:
                lv_style_set_text_color(style, color);
                lv_style_set_text_opa(style, opa);
                break;
            case StyleKeys_TextOutlineStrokeColor:
                lv_style_set_text_outline_stroke_color(style, color);
                lv_style_set_text_outline_stroke_opa(style, opa);
                break;
            case StyleKeys_DropShadowColor:
                lv_style_set_drop_shadow_color(style, color);
                lv_style_set_drop_shadow_opa(style, opa);
                break;
            case StyleKeys_Recolor:
                lv_style_set_recolor(style, color);
                lv_style_set_recolor_opa(style, opa);
                break;
            case StyleKeys_ImageRecolor:
                lv_style_set_image_recolor(style, color);
                lv_style_set_image_recolor_opa(style, opa);
                break;
            default: return ESP_ERR_NOT_SUPPORTED;
            }
        } else if (styleKey <= StyleKeys_Number16StyleKeyMax) {
            if (data2Index >= data2->size()) return ESP_ERR_INVALID_SIZE;
            const int16_t value = data2->Get(data2Index);
            data2Index++;
            switch (styleKey) {
            case StyleKeys_BackgroundGradConicalStartAngle:
                getBgGradDsc(object, style, styleSelector, true)->params.conical.start_angle = value;
                break;
            case StyleKeys_BackgroundGradConicalEndAngle:
                getBgGradDsc(object, style, styleSelector, true)->params.conical.end_angle = value;
                break;
            default: return ESP_ERR_NOT_SUPPORTED;
            }
        } else if (styleKey <= StyleKeys_ByteStyleKeyMax) {
            if (dataIndex >= data->size()) return ESP_ERR_INVALID_SIZE;
            const int16_t value = data->Get(dataIndex);
            dataIndex++;
            switch (styleKey) {
            case StyleKeys_BackgroundImageIndex:
                lv_style_set_bg_image_src(style, images + value);
                break;
            case StyleKeys_BackgroundMainOpacity: {
                lv_style_set_bg_main_opa(style, value);
                lv_grad_dsc_t *gradDsc = getBgGradDsc(object, style, styleSelector, false);
                if (gradDsc != nullptr)
                    gradDsc->stops[0].opa = value;
                break;
            }
            case StyleKeys_BackgroundMainStop: {
                lv_style_set_bg_main_stop(style, value);
                lv_grad_dsc_t *gradDsc = getBgGradDsc(object, style, styleSelector, false);
                if (gradDsc != nullptr)
                    gradDsc->stops[0].frac = value;
                break;
            }
            case StyleKeys_BackgroundGradStop: {
                lv_style_set_bg_grad_stop(style, value);
                lv_grad_dsc_t *gradDsc = getBgGradDsc(object, style, styleSelector, false);
                if (gradDsc != nullptr)
                    gradDsc->stops[1].frac = value;
                break;
            }
            case StyleKeys_BackgroundImageOpacity:
                lv_style_set_bg_image_opa(style, value);
                break;
            case StyleKeys_FontSizeScaled:
                lv_style_set_text_font(style, &lv_font_montserrat_48);
                lv_style_set_transform_scale(style, (value << 8) / 48);
                lv_obj_remove_event_cb(object, alignPivotForScaleCB);
                lv_obj_add_event_cb(object, alignPivotForScaleCB, LV_EVENT_SIZE_CHANGED, nullptr);
                alignPivotForScale(object, style, styleSelector);
                break;
            case StyleKeys_Opacity:
                lv_style_set_opa(style, value);
                break;
            case StyleKeys_OpacityLayered:
                lv_style_set_opa_layered(style, value);
                break;
            case StyleKeys_ColorFilterOpacity:
                lv_style_set_color_filter_opa(style, value);
                break;
            case StyleKeys_ImageOpacity:
                lv_style_set_image_opa(style, value);
                break;
            default: return ESP_ERR_NOT_SUPPORTED;
            }
        } else if (styleKey <= StyleKeys_NonTypeStyleKeyMax) {
            if (styleKey >= StyleKeys_BackgroundGradDirNone && styleKey <= StyleKeys_BackgroundGradDirConical) {
                lv_style_set_bg_grad_dir(style, static_cast<lv_grad_dir_t>(styleKey - StyleKeys_BackgroundGradDirNone));
                if (styleKey >= StyleKeys_BackgroundGradDirLinear) {
                    lv_grad_dsc_t *gradDsc = getBgGradDsc(object, style, styleSelector, true);
                    gradDsc->dir = static_cast<lv_grad_dir_t>(styleKey - StyleKeys_BackgroundGradDirNone);
                }
            }
            if (styleKey >= StyleKeys_BackgroundGradExtendPad && styleKey <= StyleKeys_BackgroundGradExtendReflect) {
                getBgGradDsc(object, style, styleSelector, true
                    )->extend = static_cast<lv_grad_extend_t>(styleKey - StyleKeys_BackgroundGradExtendPad);
            }
            if (styleKey >= StyleKeys_TextAlignAuto && styleKey <= StyleKeys_TextAlignRight) {
                lv_style_set_text_align(style, static_cast<lv_text_align_t>(static_cast<uint8_t>(styleKey) - LV_TEXT_ALIGN_AUTO));
            }
            if (styleKey == StyleKeys_BlurBackdropOff || styleKey == StyleKeys_BlurBackdropOn) {
                lv_style_set_blur_backdrop(style, styleKey - StyleKeys_BlurBackdropOff);
            }
            if (styleKey >= StyleKeys_BlurQualityAuto && styleKey <= StyleKeys_BlurQualityPrecision) {
                lv_style_set_blur_quality(style, static_cast<lv_blur_quality_t>(styleKey - StyleKeys_BlurQualityAuto));
            }
            if (styleKey >= StyleKeys_DropShadowQualityAuto && styleKey <= StyleKeys_DropShadowQualityPrecision) {
                lv_style_set_drop_shadow_quality(style, static_cast<lv_blur_quality_t>(styleKey - StyleKeys_DropShadowQualityAuto));
            }
            if (styleKey >= StyleKeys_AlignTopLeft && styleKey <= StyleKeys_AlignCenter) {
                lv_style_set_align(style, static_cast<lv_align_t>(styleKey - StyleKeys_AlignTopLeft + 1));
                alignPivotForScale(object, style, styleSelector);
            }
            if (styleKey == StyleKeys_BackgroundImageTiledOff || styleKey == StyleKeys_BackgroundImageTiledOn) {
                lv_style_set_bg_image_tiled(style, styleKey - StyleKeys_BackgroundImageTiledOff);
            }
            if (styleKey == StyleKeys_ClipCornerOff || styleKey == StyleKeys_ClipCornerOn) {
                lv_style_set_clip_corner(style, styleKey - StyleKeys_ClipCornerOff);
            }
            if (styleKey >= StyleKeys_BlendModeNormal && styleKey <= StyleKeys_BlendModeDifference) {
                lv_style_set_blend_mode(style, static_cast<lv_blend_mode_t>(styleKey - StyleKeys_BlendModeNormal));
            }
            if (styleKey >= StyleKeys_BaseDirLTR && styleKey <= StyleKeys_BaseDirAuto) {
                lv_style_set_base_dir(style, static_cast<lv_base_dir_t>(styleKey - StyleKeys_BaseDirLTR));
            }
            switch (styleKey) {
            case StyleKeys_BorderSideNone:
                lv_style_set_border_side(style, LV_BORDER_SIDE_NONE);
                break;
            case StyleKeys_BorderSideBottom:
                lv_style_set_border_side(
                    style,
                    static_cast<lv_border_side_t>(
                        getObjStyleProp(object, LV_STYLE_BORDER_SIDE, styleSelector).num | LV_BORDER_SIDE_BOTTOM));
                break;
            case StyleKeys_BorderSideTop:
                lv_style_set_border_side(
                    style,
                    static_cast<lv_border_side_t>(
                        getObjStyleProp(object, LV_STYLE_BORDER_SIDE, styleSelector).num | LV_BORDER_SIDE_TOP));
                break;
            case StyleKeys_BorderSideLeft:
                lv_style_set_border_side(
                    style,
                    static_cast<lv_border_side_t>(
                        getObjStyleProp(object, LV_STYLE_BORDER_SIDE, styleSelector).num | LV_BORDER_SIDE_LEFT));
                break;
            case StyleKeys_BorderSideRight:
                lv_style_set_border_side(
                    style,
                    static_cast<lv_border_side_t>(
                        getObjStyleProp(object, LV_STYLE_BORDER_SIDE, styleSelector).num | LV_BORDER_SIDE_RIGHT));
                break;
            case StyleKeys_BorderSideFull:
                lv_style_set_border_side(style, LV_BORDER_SIDE_FULL);
                break;
            case StyleKeys_TextDecorNone:
                lv_style_set_text_decor(style, LV_TEXT_DECOR_NONE);
                break;
            case StyleKeys_TextDecorUnderline:
                lv_style_set_text_decor(
                    style,
                    static_cast<lv_text_decor_t>(
                        getObjStyleProp(object, LV_STYLE_TEXT_DECOR, styleSelector).num | LV_TEXT_DECOR_UNDERLINE));
                break;
            case StyleKeys_TextDecorStrikethrough:
                lv_style_set_text_decor(
                    style,
                    static_cast<lv_text_decor_t>(
                        getObjStyleProp(object, LV_STYLE_TEXT_DECOR, styleSelector).num | LV_TEXT_DECOR_STRIKETHROUGH));
                break;
            case StyleKeys_AlignTransformPivot:
                lv_obj_update_layout(object);
                alignPivotForScaleForced(object, style, styleSelector);
                break;
            case StyleKeys_AlignTransformPivotEvent:
                lv_obj_remove_event_cb(object, alignPivotForScaleForcedCB);
                lv_obj_update_layout(object);
                alignPivotForScaleForced(object, style, styleSelector);
                lv_obj_add_event_cb(object, alignPivotForScaleForcedCB, LV_EVENT_SIZE_CHANGED, nullptr);
                break;
            case StyleKeys_AlignTransformPivotEventRemove:
                lv_obj_remove_event_cb(object, alignPivotForScaleForcedCB);
                break;
            case StyleKeys_FontMontserrat14:
                lv_style_set_text_font(style, &lv_font_montserrat_14);
                lv_style_set_transform_scale(style, 256);
                lv_obj_remove_event_cb(object, alignPivotForScaleCB);
                break;
            case StyleKeys_FontMontserrat48:
                lv_style_set_text_font(style, &lv_font_montserrat_48);
                lv_style_set_transform_scale(style, 256);
                lv_obj_remove_event_cb(object, alignPivotForScaleCB);
                break;
            case StyleKeys_ColorFilterUnset:
                lv_style_set_color_filter_dsc(style, nullptr);
                break;
            case StyleKeys_ColorFilterShade:
                lv_style_set_color_filter_dsc(style, &lv_color_filter_shade);
                break;
            default: return ESP_ERR_NOT_SUPPORTED;
            }
        } else {
            return ESP_ERR_NOT_SUPPORTED;
        }
    }
    return ESP_OK;
}


lv_style_value_t LVControlGrid::getObjStyleProp(lv_obj_t* object, const lv_style_prop_t prop, const lv_style_selector_t selector) {
    const uint16_t originalState = object->state;
    object->state = lv_obj_style_get_selector_state(selector);
    const lv_style_value_t value = lv_obj_get_style_prop(object, lv_obj_style_get_selector_part(selector), prop);
    object->state = originalState;
    return value;
}
