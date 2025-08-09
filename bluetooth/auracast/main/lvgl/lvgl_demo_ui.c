#include "lvgl.h"

static lv_obj_t * ui_UiPage;
static lv_obj_t * ui_UiPanel1;
static lv_obj_t * ui_UiLabel1;
static lv_obj_t * ui_UiPanel2;
static lv_obj_t * ui_UiLabel2;
static lv_obj_t * ui_UiPanel3;
static lv_obj_t * ui_UiLabel3;
static lv_obj_t * ui_UiPanel4;
static lv_obj_t * ui_UiLabel4;
static lv_obj_t * ui_UiPanel5;
static lv_obj_t * ui_UiLabel5;
static lv_obj_t * ui_UiPanel6;
static lv_obj_t * ui_UiLabel6;

void lv_demo_ui_init(void)
{
    ui_UiPage = lv_obj_create(lv_screen_active());
    lv_obj_set_style_bg_color(ui_UiPage, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(ui_UiPage, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_size(ui_UiPage, LV_HOR_RES, LV_VER_RES);
    lv_obj_set_style_border_width(ui_UiPage, 0, 0);
    lv_obj_set_style_pad_all(ui_UiPage, 0, 0);
    lv_obj_set_style_radius(ui_UiPage, 0, LV_PART_MAIN | LV_STATE_DEFAULT);

    ui_UiPanel1 = lv_obj_create(ui_UiPage);
    lv_obj_set_width(ui_UiPanel1, 200);
    lv_obj_set_height(ui_UiPanel1, 100);
    lv_obj_set_x(ui_UiPanel1, 20);
    lv_obj_set_y(ui_UiPanel1, 45);
    lv_obj_set_style_bg_color(ui_UiPanel1, lv_color_hex(0x333333), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(ui_UiPanel1, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(ui_UiPanel1, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(ui_UiPanel1, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(ui_UiPanel1, 100, LV_PART_MAIN | LV_STATE_PRESSED);

    ui_UiLabel1 = lv_label_create(ui_UiPanel1);
    lv_obj_set_width(ui_UiLabel1, LV_SIZE_CONTENT);
    lv_obj_set_height(ui_UiLabel1, LV_SIZE_CONTENT);
    lv_obj_set_align(ui_UiLabel1, LV_ALIGN_CENTER);
    lv_label_set_text(ui_UiLabel1, "Power");
    lv_obj_set_style_text_color(ui_UiLabel1, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(ui_UiLabel1, 255, LV_PART_MAIN | LV_STATE_DEFAULT);

    ui_UiPanel2 = lv_obj_create(ui_UiPage);
    lv_obj_set_width(ui_UiPanel2, 200);
    lv_obj_set_height(ui_UiPanel2, 100);
    lv_obj_set_x(ui_UiPanel2, 260);
    lv_obj_set_y(ui_UiPanel2, 45);
    lv_obj_set_style_bg_color(ui_UiPanel2, lv_color_hex(0x333333), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(ui_UiPanel2, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(ui_UiPanel2, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(ui_UiPanel2, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(ui_UiPanel2, 100, LV_PART_MAIN | LV_STATE_PRESSED);

    ui_UiLabel2 = lv_label_create(ui_UiPanel2);
    lv_obj_set_width(ui_UiLabel2, LV_SIZE_CONTENT);
    lv_obj_set_height(ui_UiLabel2, LV_SIZE_CONTENT);
    lv_obj_set_align(ui_UiLabel2, LV_ALIGN_CENTER);
    lv_label_set_text(ui_UiLabel2, "Bluetooth");
    lv_obj_set_style_text_color(ui_UiLabel2, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(ui_UiLabel2, 255, LV_PART_MAIN | LV_STATE_DEFAULT);

    ui_UiPanel3 = lv_obj_create(ui_UiPage);
    lv_obj_set_width(ui_UiPanel3, 200);
    lv_obj_set_height(ui_UiPanel3, 100);
    lv_obj_set_x(ui_UiPanel3, 20);
    lv_obj_set_y(ui_UiPanel3, 190);
    lv_obj_set_style_bg_color(ui_UiPanel3, lv_color_hex(0x333333), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(ui_UiPanel3, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(ui_UiPanel3, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(ui_UiPanel3, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(ui_UiPanel3, 100, LV_PART_MAIN | LV_STATE_PRESSED);

    ui_UiLabel3 = lv_label_create(ui_UiPanel3);
    lv_obj_set_width(ui_UiLabel3, LV_SIZE_CONTENT);
    lv_obj_set_height(ui_UiLabel3, LV_SIZE_CONTENT);
    lv_obj_set_align(ui_UiLabel3, LV_ALIGN_CENTER);
    lv_label_set_text(ui_UiLabel3, "Mode");
    lv_obj_set_style_text_color(ui_UiLabel3, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(ui_UiLabel3, 255, LV_PART_MAIN | LV_STATE_DEFAULT);

    ui_UiPanel4 = lv_obj_create(ui_UiPage);
    lv_obj_set_width(ui_UiPanel4, 200);
    lv_obj_set_height(ui_UiPanel4, 100);
    lv_obj_set_x(ui_UiPanel4, 260);
    lv_obj_set_y(ui_UiPanel4, 190);
    lv_obj_set_style_bg_color(ui_UiPanel4, lv_color_hex(0x333333), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(ui_UiPanel4, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(ui_UiPanel4, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(ui_UiPanel4, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(ui_UiPanel4, 100, LV_PART_MAIN | LV_STATE_PRESSED);

    ui_UiLabel4 = lv_label_create(ui_UiPanel4);
    lv_obj_set_width(ui_UiLabel4, LV_SIZE_CONTENT);
    lv_obj_set_height(ui_UiLabel4, LV_SIZE_CONTENT);
    lv_obj_set_align(ui_UiLabel4, LV_ALIGN_CENTER);
    lv_label_set_text(ui_UiLabel4, "Volume Up");
    lv_obj_set_style_text_color(ui_UiLabel4, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(ui_UiLabel4, 255, LV_PART_MAIN | LV_STATE_DEFAULT);

    ui_UiPanel5 = lv_obj_create(ui_UiPage);
    lv_obj_set_width(ui_UiPanel5, 200);
    lv_obj_set_height(ui_UiPanel5, 100);
    lv_obj_set_x(ui_UiPanel5, 20);
    lv_obj_set_y(ui_UiPanel5, 335);
    lv_obj_set_style_bg_color(ui_UiPanel5, lv_color_hex(0x333333), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(ui_UiPanel5, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(ui_UiPanel5, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(ui_UiPanel5, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(ui_UiPanel5, 100, LV_PART_MAIN | LV_STATE_PRESSED);

    ui_UiLabel5 = lv_label_create(ui_UiPanel5);
    lv_obj_set_width(ui_UiLabel5, LV_SIZE_CONTENT);
    lv_obj_set_height(ui_UiLabel5, LV_SIZE_CONTENT);
    lv_obj_set_align(ui_UiLabel5, LV_ALIGN_CENTER);
    lv_label_set_text(ui_UiLabel5, "Volume Down");
    lv_obj_set_style_text_color(ui_UiLabel5, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(ui_UiLabel5, 255, LV_PART_MAIN | LV_STATE_DEFAULT);

    ui_UiPanel6 = lv_obj_create(ui_UiPage);
    lv_obj_set_width(ui_UiPanel6, 200);
    lv_obj_set_height(ui_UiPanel6, 100);
    lv_obj_set_x(ui_UiPanel6, 260);
    lv_obj_set_y(ui_UiPanel6, 335);
    lv_obj_set_style_bg_color(ui_UiPanel6, lv_color_hex(0x333333), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(ui_UiPanel6, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(ui_UiPanel6, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(ui_UiPanel6, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(ui_UiPanel6, 100, LV_PART_MAIN | LV_STATE_PRESSED);

    ui_UiLabel6 = lv_label_create(ui_UiPanel6);
    lv_obj_set_width(ui_UiLabel6, LV_SIZE_CONTENT);
    lv_obj_set_height(ui_UiLabel6, LV_SIZE_CONTENT);
    lv_obj_set_align(ui_UiLabel6, LV_ALIGN_CENTER);
    lv_label_set_text(ui_UiLabel6, "Play/Pause");
    lv_obj_set_style_text_color(ui_UiLabel6, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(ui_UiLabel6, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
}

