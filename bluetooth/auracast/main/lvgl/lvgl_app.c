#include <os/os.h>
#include <components/shell_task.h>
#include "cli.h"
#include "lv_vendor.h"
#include "driver/drv_tp.h"
#include <components/bk_lcd.h>
#include "lvgl_app.h"

#define TAG "lvgl_app"

#define LOGI(...) BK_LOGI(TAG, ##__VA_ARGS__)
#define LOGW(...) BK_LOGW(TAG, ##__VA_ARGS__)
#define LOGE(...) BK_LOGE(TAG, ##__VA_ARGS__)
#define LOGD(...) BK_LOGD(TAG, ##__VA_ARGS__)


#define DRAW_BUFFER_SIZE   (45 * 1024)

#define CMDS_COUNT  (sizeof(s_lvgl_app_commands) / sizeof(struct cli_command))


const bk_lcd_config_t lcd_config =
{
    .id = LCD_PANEL_ST7701S
};

void cli_lvgl_cmd(char *pcWriteBuffer, int xWriteBufferLen, int argc, char **argv)
{
    LOGI("%s\r\n", __func__);
}

static const struct cli_command s_lvgl_app_commands[] =
{
    {"lvgl", "lvgl", cli_lvgl_cmd},
};

int cli_benchmark_init(void)
{
    return cli_register_commands(s_lvgl_app_commands, CMDS_COUNT);
}

void lvgl_app_init(void)
{
    LOGI("LVGL APP INIT START\n");
    lv_vnd_config_t lv_vnd_config = {0};
    const bk_lcd_panel_t *panel = get_lcd_device_by_id(lcd_config.id);

#if LVGL_USE_PSRAM
    lv_vnd_config.draw_pixel_size = panel->width * panel->height * sizeof(lv_color16_t);
    lv_vnd_config.frame_buf_1 = frame_buffer_display_malloc(lv_vnd_config.draw_pixel_size * sizeof(lv_color16_t));
    lv_vnd_config.frame_buf_2 = frame_buffer_display_malloc(lv_vnd_config.draw_pixel_size * sizeof(lv_color16_t));
    lv_vnd_config.draw_buf_2_1 = lv_vnd_config.frame_buf_1->frame;
    lv_vnd_config.draw_buf_2_2 = lv_vnd_config.frame_buf_2->frame;
#else
    lv_vnd_config.draw_pixel_size = DRAW_BUFFER_SIZE;
    lv_vnd_config.draw_buf_2_1 = os_malloc(lv_vnd_config.draw_pixel_size);
    lv_vnd_config.draw_buf_2_2 = os_malloc(lv_vnd_config.draw_pixel_size);
    lv_vnd_config.frame_buf_1 = frame_buffer_display_malloc(panel->width * panel->height * sizeof(lv_color16_t));
    lv_vnd_config.frame_buf_2 = NULL;
#endif
    lv_vnd_config.lcd_hor_res = panel->width;
    lv_vnd_config.lcd_ver_res = panel->height;
    lv_vnd_config.rotation = ROTATE_NONE;

    lv_vendor_init(&lv_vnd_config);

    lcd_display_open(&lcd_config);

#if (CONFIG_TP)
    drv_tp_open(device->width, device->height, TP_MIRROR_NONE);
#endif

    lv_vendor_disp_lock();
    lv_demo_ui_init();
    lv_vendor_disp_unlock();

    lv_vendor_start();
}
