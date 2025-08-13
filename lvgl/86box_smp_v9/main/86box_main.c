#include "bk_private/bk_init.h"
#include <components/system.h>
#include <os/os.h>
#include <components/shell_task.h>

#include "cli.h"

#if CONFIG_LVGL
#include "lv_vendor.h"
#include "page_load_ctrol.h"
#endif
#include <avdk_system.h>
#include <components/bk_display_service.h>
#include <components/bk_tp.h>


extern void user_app_main(void);
extern void rtos_set_user_app_entry(beken_thread_function_t entry);
extern int bk_cli_init(void);
extern void bk_set_jtag_mode(uint32_t cpu_id, uint32_t group_id);

#define DRAW_BUFFER_SIZE   (45 * 1024)

#define CMDS_COUNT  (sizeof(s_86box_commands) / sizeof(struct cli_command))

const bk_lcd_config_t lcd_config =
{
    .id = LCD_PANEL_ST7701S
};

void cli_86box_cmd(char *pcWriteBuffer, int xWriteBufferLen, int argc, char **argv)
{
    os_printf("%s\r\n", __func__);
}

static const struct cli_command s_86box_commands[] =
{
    {"86box", "86box", cli_86box_cmd},
};

int cli_86box_init(void)
{
    return cli_register_commands(s_86box_commands, CMDS_COUNT);
}


static void lv_86box_init(void)
{
    os_printf("!!!BK7258 LVGL V9 86box smp !!!\r\n");

    cli_86box_init();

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
    drv_tp_open(panel->width, panel->height, TP_MIRROR_NONE);
#endif

    lv_vendor_disp_lock();
    hor_page_load_main();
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

    lv_86box_init();

    return 0;
}

