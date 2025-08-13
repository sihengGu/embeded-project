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
#include <components/bk_display_service.h>
#include <components/bk_tp.h>


extern void user_app_main(void);
extern void rtos_set_user_app_entry(beken_thread_function_t entry);
extern int bk_cli_init(void);
extern void bk_set_jtag_mode(uint32_t cpu_id, uint32_t group_id);

#define DRAW_BUFFER_SIZE   (120 * 1024)

#define CMDS_COUNT  (sizeof(s_benchmark_commands) / sizeof(struct cli_command))

const bk_lcd_config_t lcd_config =
{
    .id = LCD_PANEL_HX8282
};

void cli_benchmark_cmd(char *pcWriteBuffer, int xWriteBufferLen, int argc, char **argv)
{
    os_printf("%s\r\n", __func__);
}

static const struct cli_command s_benchmark_commands[] =
{
    {"benchmark", "benchmark", cli_benchmark_cmd},
};

int cli_benchmark_init(void)
{
    return cli_register_commands(s_benchmark_commands, CMDS_COUNT);
}


static void widgets_init(void)
{
    os_printf("%s EVENT_LVGL_OPEN_IND \n", __func__);
    lv_vnd_config_t lv_vnd_config = {0};
    const bk_lcd_panel_t *panel = get_lcd_device_by_id(lcd_config.id);
    if (panel == NULL)
    {
        os_printf("Please open lcd peripheral config macro \n");
        return;
    }

    lv_vnd_config.draw_pixel_size = DRAW_BUFFER_SIZE;
    lv_vnd_config.draw_buf_2_1 = os_malloc(lv_vnd_config.draw_pixel_size);
    lv_vnd_config.draw_buf_2_2 = NULL;
    lv_vnd_config.frame_buf_1 = frame_buffer_display_malloc(panel->width * panel->height * sizeof(lv_color16_t));
    lv_vnd_config.frame_buf_2 = frame_buffer_display_malloc(panel->width * panel->height * sizeof(lv_color16_t));

    lv_vnd_config.lcd_hor_res = panel->width;
    lv_vnd_config.lcd_ver_res = panel->height;
    lv_vnd_config.rotation = ROTATE_NONE;

    lv_vendor_init(&lv_vnd_config);

    bk_display_open((bk_lcd_config_t *)&lcd_config);

#if (CONFIG_TP)
    drv_tp_open(panel->width, panel->height, TP_MIRROR_X_Y_COORD);
#endif

    lv_vendor_disp_lock();
    lv_demo_widgets();
    lv_vendor_disp_unlock();

    lv_vendor_start();
}

void user_app_main(void)
{

}

int main(void)
{
#if (CONFIG_SYS_CPU0)
    rtos_set_user_app_entry((beken_thread_function_t)user_app_main);
    // bk_set_printf_sync(true);
    // shell_set_log_level(BK_LOG_WARN);
#endif

    bk_init();

    avdk_system_init();

    widgets_init();

    return 0;
}

