#include <os/os.h>
#include "bk_private/bk_init.h"
#include <components/system.h>
#include <driver/pwr_clk.h>
#include <avdk_system.h>
#include <components/avdk_ipc.h>
#include <components/bk_lcd.h>
#include "cli.h"
#include "media_utils.h"
#include <components/bk_display_service.h>

#include "media_utils.h"
#include "lcd_service.h"

extern void user_app_main(void);
extern void rtos_set_user_app_entry(beken_thread_function_t entry);

#define LOGI(...) BK_LOGI(TAG, ##__VA_ARGS__)
#define LOGW(...) BK_LOGW(TAG, ##__VA_ARGS__)
#define LOGE(...) BK_LOGE(TAG, ##__VA_ARGS__)
#define LOGD(...) BK_LOGD(TAG, ##__VA_ARGS__)
#define TAG "lcd_example"

#if (CONFIG_SYS_CPU0)
AVDK_IPC_CHANNEL_DEF(lcd_example_ipc);
#endif


#if (CONFIG_SYS_CPU0)

bk_lcd_config_t lcd_config =
{
    .id = LCD_PANEL_ST7701SN
};

#if (CONFIG_SYS_CPU0)
void lcd_open_handle(app_ipc_msg_t *msg)
{
    bk_err_t ret;

    bk_pm_module_vote_boot_cp1_ctrl(PM_BOOT_CP1_MODULE_NAME_VIDP_LCD, PM_POWER_MODULE_STATE_ON);
    
    ret = avdk_ipc_send(&lcd_example_ipc, (void*)msg, sizeof(app_ipc_msg_t), MIPC_CHAN_SEND_FLAG_SYNC, 0);
    if (ret != BK_OK)
    {
        LOGI("%s avdk_ipc_send failed\n", __func__);
    }

    LOGI("%s ===>>>> END \r\n", __func__);
}

void lcd_close_handle(app_ipc_msg_t *msg)
{
    LOGI("%s \r\n", __func__);
    bk_err_t ret;

    ret = avdk_ipc_send(&lcd_example_ipc, (void*)msg, sizeof(app_ipc_msg_t), MIPC_CHAN_SEND_FLAG_SYNC, 0);
    if (ret != BK_OK)
    {
        LOGI("%s avdk_ipc_send failed\n", __func__);
    }
    
    bk_pm_module_vote_boot_cp1_ctrl(PM_BOOT_CP1_MODULE_NAME_VIDP_LCD, PM_POWER_MODULE_STATE_OFF);
    LOGI("%s ===>>>> END \r\n", __func__);
}
#endif



#define CMDS_COUNT  (sizeof(s_lcd_8080_commands) / sizeof(struct cli_command))
#define GET_NAME(value)    get_name_from_cmd(argc, argv, value)

void cli_lcd_example_cmd(char *pcWriteBuffer, int xWriteBufferLen, int argc, char **argv)
{
    char *name = "NULL";
    lcd_panel_id_t id = LCD_PANEL_UNKNOW;

    if (argc < 2)
    {
        LOGI("cli err !!!, lcd_example close/ open/ lcd_st7796s/ 'lcd_name' \n");
        return;
    }
    if (os_strcmp(argv[1], "close") == 0)
    {
        app_ipc_msg_t msg = {0};
        msg.cmd = LCD_CLOSE_CMD;
        msg.param = 0;
        lcd_close_handle(&msg);
        return;
    }
    else if (os_strcmp(argv[1], "open") == 0)
    {
        LOGI("open lcd id %d \n", lcd_config.id);
        app_ipc_msg_t msg = {0};
        msg.cmd = LCD_OPEN_CMD;
        msg.param = (uint32_t)&lcd_config;
        lcd_open_handle(&msg);
    }
    else
    {
        name = GET_NAME(name);
        if (name)
        {
            id = bk_display_get_id_by_name(name);
        }
        else
        {
            LOGE("error !!!, lcd name %s\n", name);
            return;
        }

        if (id == lcd_config.id)
        {
            LOGW("warning !!!, lcd id %d already open \n", lcd_config.id);
            return;
        }

        lcd_config.id = id;
        LOGI("open lcd id %d \n", lcd_config.id);
        if (lcd_config.id != LCD_PANEL_UNKNOW)
        {
            app_ipc_msg_t  msg = {0};
            msg.cmd = LCD_OPEN_CMD;
            msg.param = (uint32_t)&lcd_config;
            lcd_close_handle(&msg);
            msg.cmd = LCD_OPEN_CMD;
            msg.param = (uint32_t)&lcd_config;
            lcd_open_handle(&msg);
        }
    }
}

static const struct cli_command s_lcd_8080_commands[] =
{
    {"lcd_example", "lcd_example", cli_lcd_example_cmd},
};

int cli_lcd_example_init(void)
{
    return cli_register_commands(s_lcd_8080_commands, CMDS_COUNT);
}
#endif


void user_app_main(void)
{
}

static uint32_t media_ipc_lcd_8080_callback(uint8_t *data, uint32_t size, void *param, ipc_obj_t ipc_obj)
{
#if (CONFIG_SYS_CPU1)
    app_ipc_msg_t *msg = (app_ipc_msg_t *)data;

    switch (msg->cmd)
    {
        case LCD_OPEN_CMD:
            lcd_example_open_handle((void *)msg->param);
            break;

        case LCD_CLOSE_CMD:
            lcd_example_close_handle();
            break;

        default:
            break;
    }
#endif
    return 0;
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

#if (CONFIG_SYS_CPU0)
    LOGI("!!!BK7258 8080 LCD EXAMPLE !!!\n");
    cli_lcd_example_init();

    app_ipc_msg_t msg = {0}; 
    msg.cmd = LCD_OPEN_CMD;
    msg.param = (uint32_t)&lcd_config;
    lcd_open_handle(&msg);
#endif

    return 0;
}

#if (CONFIG_SYS_CPU0 || CONFIG_SYS_CPU1)
AVDK_IPC_CHANNEL_REGISTER(lcd_example_ipc, IPC_ROUTE_CPU0_CPU1, media_ipc_lcd_8080_callback, NULL);
#endif

