#include "bk_private/bk_init.h"
#include <components/system.h>
#include <os/os.h>
#include <components/shell_task.h>

#include "cli.h"

#if CONFIG_LVGL
#include "lv_vendor.h"
#include "lv_demo_widgets.h"
#endif
#include <avdk_system.h>
#include <components/avdk_ipc.h>
#include "lvgl_vfs_init.h"
#include "app_ipc_command.h"
#include <components/bk_display_service.h>
#include <components/bk_tp.h>
#include <driver/pwr_clk.h>


#define TAG "MAIN"

#define LOGI(...) BK_LOGI(TAG, ##__VA_ARGS__)
#define LOGW(...) BK_LOGW(TAG, ##__VA_ARGS__)
#define LOGE(...) BK_LOGE(TAG, ##__VA_ARGS__)
#define LOGD(...) BK_LOGD(TAG, ##__VA_ARGS__)

extern void user_app_main(void);
extern void rtos_set_user_app_entry(beken_thread_function_t entry);

#define CMDS_COUNT  (sizeof(s_widgets_commands) / sizeof(struct cli_command))

AVDK_IPC_CHANNEL_DEF(lvgl_ipc);

const bk_lcd_config_t lcd_config =
{
    .id = LCD_PANEL_HX8282,
};

void cli_widgets_cmd(char *pcWriteBuffer, int xWriteBufferLen, int argc, char **argv)
{
    LOGI("%s\r\n", __func__);

    if(argc == 2)
    {
        if(argv[1][0] == '1')
        {
        #if CONFIG_VFS
            extern int aic_get_filelen(char *filename);
            LOGI("%s filelen:%d\r\n", __func__, aic_get_filelen("/avatar.jpg"));
        #endif
        }
    }
}

static const struct cli_command s_widgets_commands[] =
{
    {"widgets", "widgets", cli_widgets_cmd},
};

int cli_widgets_init(void)
{
    return cli_register_commands(s_widgets_commands, CMDS_COUNT);
}


#if (CONFIG_SYS_CPU0)
void widgets_init(void)
{
    bk_err_t ret;
    LOGI("!!!BK7258 LVGL WIDGETS!!!\r\n");

    cli_widgets_init();

    bk_pm_module_vote_boot_cp1_ctrl(PM_BOOT_CP1_MODULE_NAME_LVGL, PM_POWER_MODULE_STATE_ON);

    ret = avdk_ipc_send(&lvgl_ipc, (void*)&lcd_config, sizeof(lcd_config), MIPC_CHAN_SEND_FLAG_SYNC, 0);

    if (ret != BK_OK)
    {
        LOGE("avdk_ipc_send failed\n");
    }
}
#endif

static uint32_t media_ipc_lvgl_callback(uint8_t *data, uint32_t size, void *param, ipc_obj_t ipc_obj)
{
#if (CONFIG_SYS_CPU1)
    lv_vnd_config_t lv_vnd_config = {0};
    bk_lcd_config_t *lcd_config = (bk_lcd_config_t *)data;
    const bk_lcd_panel_t *panel = get_lcd_device_by_id(lcd_config->id);
    if (panel == NULL)
    {
        LOGE("Please open lcd peripheral config macro \n");
        return 1;
    }

    LOGI("%s %s, size: %d \n", __func__, panel->name, size);

    #if CONFIG_VFS
        lvgl_vfs_init();
        lvgl_load_img();
    #endif

#ifdef CONFIG_LVGL_USE_PSRAM
    lv_vnd_config.draw_pixel_size = panel->width * panel->height;
    lv_vnd_config.frame_buf_1 = frame_buffer_display_malloc(lv_vnd_config.draw_pixel_size * sizeof(lv_color_t));
    lv_vnd_config.frame_buf_2 = frame_buffer_display_malloc(lv_vnd_config.draw_pixel_size * sizeof(lv_color_t));
    lv_vnd_config.draw_buf_2_1 = lv_vnd_config.frame_buf_1->frame;
    lv_vnd_config.draw_buf_2_2 = lv_vnd_config.frame_buf_2->frame;
#else
    lv_vnd_config.draw_pixel_size = (120 * 1024) / sizeof(lv_color_t);
    lv_vnd_config.draw_buf_2_1 = LV_MEM_CUSTOM_ALLOC(lv_vnd_config.draw_pixel_size * sizeof(lv_color_t));
    lv_vnd_config.draw_buf_2_2 = NULL;
    lv_vnd_config.frame_buf_1 = frame_buffer_display_malloc(panel->width * panel->height * sizeof(lv_color_t));
    lv_vnd_config.frame_buf_2 = frame_buffer_display_malloc(panel->width * panel->height * sizeof(lv_color_t));
#endif
    lv_vnd_config.lcd_hor_res = panel->width;
    lv_vnd_config.lcd_ver_res = panel->height;
    lv_vnd_config.rotation = ROTATE_NONE;

    lv_vendor_init(&lv_vnd_config);

    bk_display_open(lcd_config);

#if (CONFIG_TP)
    drv_tp_open(panel->width, panel->height, TP_MIRROR_X_Y_COORD);
#endif

    lv_vendor_disp_lock();
    lv_demo_widgets();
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
    widgets_init();
#endif

    return 0;
}

