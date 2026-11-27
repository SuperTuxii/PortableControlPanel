#include "lv_control_grid.h"

#ifndef ESP_PLATFORM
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
    // lv_obj_add_event_cb(gridContainer, freeControlGridOnDelete, LV_EVENT_DELETE, active);
    lv_obj_set_scrollbar_mode(gridContainer, LV_SCROLLBAR_MODE_OFF);
    setLayout(rows, columns);
    if (doTestFill) testFill();
}

LVControlGrid::~LVControlGrid() {
    if (gridContainer) {
        clear();
        lv_obj_delete(gridContainer);
    }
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
void LVControlGrid::setOuterPad(const int32_t pad) {
    outerPad = pad;
    updateGridSize();
    lv_obj_set_style_pad_all(gridContainer, outerPad, LV_PART_MAIN);
}
void LVControlGrid::setRowPad(const int32_t pad) {
    rowPad = pad;
    updateGridSize();
    lv_obj_set_style_pad_all(gridContainer, rowPad, LV_PART_MAIN);
}
void LVControlGrid::setColumnPad(const int32_t pad) {
    columnPad = pad;
    updateGridSize();
    lv_obj_set_style_pad_all(gridContainer, columnPad, LV_PART_MAIN);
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
    lv_obj_t *object = findCellChildByIndex(index);
    if (object == nullptr) return ESP_ERR_NOT_FOUND;
    if (subIndex != 0)
        object = lv_obj_get_child(object, subIndex - 1);
    if (object == nullptr) return ESP_ERR_NOT_FOUND;
    lv_obj_delete(object);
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
