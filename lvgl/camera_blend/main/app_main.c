#include "bk_private/bk_init.h"
#include <components/system.h>
#include <os/os.h>
#include <components/shell_task.h>
#include "cli.h"
#if CONFIG_LVGL
#include "lvgl.h"
#include "lv_vendor.h"
#endif
#include <avdk_system.h>
#include <components/bk_tp.h>
#include <components/bk_display_service.h>
#include <components/bk_camera_service.h>

#if (CONFIG_SYS_CPU1)
#include "yuv_encode.h"
#include "lv_camera_blend.h"

lv_obj_t * app_img;
#endif
#include <components/avdk_ipc.h>

AVDK_IPC_CHANNEL_DEF(lvgl_ipc);

extern void user_app_main(void);
extern void rtos_set_user_app_entry(beken_thread_function_t entry);


const bk_lcd_config_t lcd_config =
{
    .id = LCD_PANEL_HX8282
};

uvc_config_t camera_device = MEDIA_UVC_DEFAULT_CONFIG();

#define CMDS_COUNT  (sizeof(s_camera_blend_commands) / sizeof(struct cli_command))

void cli_camera_blend_cmd(char *pcWriteBuffer, int xWriteBufferLen, int argc, char **argv)
{
    os_printf("%s\r\n", __func__);
}

static const struct cli_command s_camera_blend_commands[] =
{
    {"camera_blend", "camera_blend", cli_camera_blend_cmd},
};

int cli_camera_blend_init(void)
{
    return cli_register_commands(s_camera_blend_commands, CMDS_COUNT);
}

#if (CONFIG_SYS_CPU0)
void camera_blend_init(void)
{
    bk_err_t ret;

    cli_camera_blend_init();

    os_printf("!!!BK7258 LVGL CAMERA BLEND!!!\r\n");

    ret = bk_display_open((bk_lcd_config_t *)&lcd_config);
    if (ret != BK_OK) {
        os_printf("bk_display_open failed\r\n");
        return;
    }

    ret = avdk_ipc_send(&lvgl_ipc, (void*)&lcd_config, sizeof(lcd_config), MIPC_CHAN_SEND_FLAG_SYNC, 0);
    if (ret != BK_OK)
    {
        os_printf("avdk_ipc_send failed\n");
        return;
    }

    if (bk_camera_uvc_power_on(NULL) != BK_OK)
    {
        os_printf("bk_camera_uvc_power_on failed\r\n");
        return;
    }

    ret = bk_camera_uvc_open(&camera_device);
    if (ret != BK_OK) {
        os_printf("bk_camera_uvc_open failed\r\n");
        return;
    }
}
#endif

static uint32_t media_ipc_lvgl_callback(uint8_t *data, uint32_t size, void *param, ipc_obj_t ipc_obj)
{
#if (CONFIG_SYS_CPU1)
    os_printf("%s EVENT_LVGL_OPEN_IND \n", __func__);

    lv_vnd_config_t lv_vnd_config = {0};
    bk_lcd_config_t *lcd_config = (bk_lcd_config_t *)data;
    const bk_lcd_panel_t *panel = get_lcd_device_by_id(lcd_config->id);
    if (panel == NULL)
    {
        os_printf("Please open lcd peripheral config macro \n");
        return 1;
    }

    os_printf("%s %s, size: %d \n", __func__, panel->name, size);

#ifdef CONFIG_LVGL_USE_PSRAM
    lv_vnd_config.draw_pixel_size = panel->width * panel->height;
    lv_vnd_config.frame_buf_1 = frame_buffer_display_malloc(lv_vnd_config.draw_pixel_size * sizeof(lv_color_t));
    lv_vnd_config.frame_buf_2 = frame_buffer_display_malloc(lv_vnd_config.draw_pixel_size * sizeof(lv_color_t));
    lv_vnd_config.draw_buf_2_1 = lv_vnd_config.frame_buf_1->frame;
    lv_vnd_config.draw_buf_2_2 = lv_vnd_config.frame_buf_2->frame;
#else
    lv_vnd_config.draw_pixel_size = (120 * 1024) / sizeof(lv_color_t);
    lv_vnd_config.draw_buf_2_1 = LV_MEM_CUSTOM_ALLOC(lv_vnd_config.draw_pixel_size * sizeof(lv_color_t));
    if (lv_vnd_config.draw_buf_2_1 == NULL) {
        os_printf("lvgl draw buffer1 malloc failed!\r\n");
        return BK_FAIL;
    }
    lv_vnd_config.draw_buf_2_2 = NULL;
    lv_vnd_config.frame_buf_1 = frame_buffer_display_malloc(panel->width * panel->height * sizeof(lv_color_t));
    lv_vnd_config.frame_buf_2 = NULL;
#endif
    lv_vnd_config.lcd_hor_res = panel->width;
    lv_vnd_config.lcd_ver_res = panel->height;
    lv_vnd_config.rotation = ROTATE_NONE;

    lv_vendor_init(&lv_vnd_config);

    lv_camera_blend_init();

#if (CONFIG_TP)
    drv_tp_open(panel->width, panel->height, TP_MIRROR_NONE);
#endif

    lv_vendor_disp_lock();
    app_img = lv_camera_blend_img_create(lv_scr_act());
    lv_obj_align(app_img, LV_ALIGN_CENTER, 0, 0);

    lv_obj_t * label = lv_label_create(lv_scr_act());
    lv_obj_set_width(label, LV_SIZE_CONTENT);
    lv_obj_set_height(label, LV_SIZE_CONTENT);
    lv_obj_set_x(label, 0);
    lv_obj_set_y(label, 60);
    lv_obj_set_align(label, LV_ALIGN_TOP_MID);
    lv_label_set_text(label, "Camera Display");
    lv_obj_set_style_text_font(label, &lv_font_montserrat_44, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(label, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(label, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_vendor_disp_unlock();

    lv_vendor_start();
#endif

    return 0;
}

void user_app_main(void)
{

}

#if (CONFIG_SYS_CPU0 || CONFIG_SYS_CPU1)
AVDK_IPC_CHANNEL_REGISTER(lvgl_ipc, IPC_ROUTE_CPU0_CPU1, media_ipc_lvgl_callback, NULL);
#endif

int main(void)
{
#if (CONFIG_SYS_CPU0)
    rtos_set_user_app_entry((beken_thread_function_t)user_app_main);
    // bk_set_printf_sync(true);
    // shell_set_log_level(BK_LOG_WARN);
#endif
    bk_init();
    avdk_system_init();

#if (CONFIG_SYS_CPU0)
    camera_blend_init();
#endif

    return 0;
}

