#include "bk_private/bk_init.h"
#include <components/system.h>
#include <os/os.h>
#include <components/shell_task.h>
#include <driver/pwr_clk.h>
#include "cli.h"

#if CONFIG_LVGL
#include "lv_vendor.h"
#include "lv_demo_benchmark.h"
#endif
#include <avdk_system.h>
#include <components/bk_display_service.h>
#include <components/bk_tp.h>
#include <components/avdk_ipc.h>

#if CONFIG_ATE
#include <components/ate.h>
#endif

extern void user_app_main(void);
extern void rtos_set_user_app_entry(beken_thread_function_t entry);

AVDK_IPC_CHANNEL_DEF(lvgl_ipc);

#define CMDS_COUNT  (sizeof(s_benchmark_commands) / sizeof(struct cli_command))

const bk_lcd_config_t lcd_config =
{
    .id = LCD_PANEL_ST7701S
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


#if (CONFIG_SYS_CPU0)
void benchmark_init(void)
{
    bk_err_t ret;
    os_printf("!!!BK7258 LVGL BENCHMARK!!!\r\n");

    cli_benchmark_init();

    bk_pm_module_vote_boot_cp1_ctrl(PM_BOOT_CP1_MODULE_NAME_LVGL, PM_POWER_MODULE_STATE_ON);

    ret = avdk_ipc_send(&lvgl_ipc, (void*)&lcd_config, sizeof(lcd_config), MIPC_CHAN_SEND_FLAG_SYNC, 0);
    if (ret != BK_OK)
    {
        os_printf("avdk_ipc_send failed\n");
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
        os_printf("Please open lcd peripheral config macro \n");
        return 1;
    }

    os_printf("%s %s, size: %d \n", __func__, panel->name, size);

#ifdef CONFIG_LVGL_USE_PSRAM
    lv_vnd_config.draw_pixel_size = panel->width * panel->height;
    lv_vnd_config.frame_buf_1 = frame_buffer_display_malloc(lv_vnd_config.draw_pixel_size * sizeof(lv_color16_t));
    lv_vnd_config.frame_buf_2 = frame_buffer_display_malloc(lv_vnd_config.draw_pixel_size * sizeof(lv_color16_t));
    lv_vnd_config.draw_buf_2_1 = lv_vnd_config.frame_buf_1->frame;
    lv_vnd_config.draw_buf_2_2 = lv_vnd_config.frame_buf_2->frame;
#else

#if CONFIG_LV_ATTRIBUTE_FAST_MEM_L2
    #define DRAW_BUFFER_SIZE    (116 * 1024 / 2)
#else
    #define DRAW_BUFFER_SIZE    (128 * 1024 / 2)
#endif
#define PSRAM_FRAME_BUFFER ((0x60000000UL) + 5 * 1024 * 1024)
    static __attribute__((section(".lvgl_draw"))) uint8_t draw_buf1[DRAW_BUFFER_SIZE];
    static __attribute__((section(".lvgl_draw"))) uint8_t draw_buf2[DRAW_BUFFER_SIZE];
    lv_vnd_config.draw_pixel_size = DRAW_BUFFER_SIZE;
    lv_vnd_config.draw_buf_2_1 = (lv_color16_t *)draw_buf1;
    lv_vnd_config.draw_buf_2_2 = (lv_color16_t *)draw_buf2;
    lv_vnd_config.frame_buf_1 = frame_buffer_display_malloc(panel->width * panel->height * sizeof(lv_color16_t));
    lv_vnd_config.frame_buf_2 = NULL;
#endif
    lv_vnd_config.lcd_hor_res = panel->width;
    lv_vnd_config.lcd_ver_res = panel->height;
    lv_vnd_config.rotation = ROTATE_NONE;

    lv_vendor_init(&lv_vnd_config);

    bk_display_open(lcd_config);

#if (CONFIG_TP)
    drv_tp_open(panel->width, panel->height, TP_MIRROR_NONE);
#endif

    lv_vendor_disp_lock();
    lv_demo_benchmark();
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

#if (CONFIG_LV_CODE_LOAD_PSRAM)
    bk_pm_module_vote_psram_ctrl(PM_POWER_PSRAM_MODULE_NAME_LVGL_CODE_RUN,PM_POWER_MODULE_STATE_ON);
#endif
    // bk_set_printf_sync(true);
    // shell_set_log_level(BK_LOG_WARN);
#endif
    bk_init();

#if CONFIG_ATE
    if (ate_is_enabled())
    {
        os_printf("ate enabled is %d\r\n", ate_is_enabled());
    }
    else
#endif
    {
        avdk_system_init();

#if (CONFIG_SYS_CPU0)
        benchmark_init();
#endif
    }

    return 0;
}

