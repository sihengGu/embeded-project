#include "bk_private/bk_init.h"
#include <components/system.h>
#include <os/os.h>
#include <components/shell_task.h>

#include "cli.h"
#include <driver/pwr_clk.h>

#if (CONFIG_LVGL)
#include "lvgl.h"
#include "lv_vendor.h"
#endif
#include "doorbell_comm.h"
#include "doorbell_service.h"
#include <avdk_system.h>
#include <components/avdk_ipc.h>
#include <components/bk_camera_comm.h>
#include <components/bk_display_service.h>
#include <components/bk_tp.h>
#include <components/bk_image_service.h>
#include <components/bk_camera_service.h>


extern void user_app_main(void);
extern void rtos_set_user_app_entry(beken_thread_function_t entry);

#if (CONFIG_SYS_CPU0 || CONFIG_SYS_CPU1)
AVDK_IPC_CHANNEL_DEF(lvgl_ipc);
#endif

typedef struct
{
    uint32_t cmd;
    uint32_t param;
} app_ipc_msg_t;


typedef enum
{
    LVGL_OPEN_CMD,
    LVGL_CLOSE_CMD,
    LVGL_LVCAM_OPEN_CMD,
    LVGL_LVCAM_CLOSE_CMD,
} lvgl_ipc_cmd_t;


#if (CONFIG_SYS_CPU0)
static bool lvcam_is_open = false;
static app_ipc_msg_t *msg = NULL;
static bool pipeline_is_first_open = true;

const bk_lcd_config_t lcd_config =
{
    .id = LCD_PANEL_ST7701SN
};

void lvcamera_open(void)
{
    os_printf("%s\r\n", __func__);
    bk_err_t ret;

    if (lvcam_is_open) {
        os_printf("lvcam is already open\r\n");
        return;
    }

    if (pipeline_is_first_open) {
        pipeline_codec_cfg_t cfg = {0};
        cfg.rotate = ROTATE_90;
        cfg.output_fmt = PIXEL_FMT_RGB565_LE;

        ret = bk_img_pipeline_display_open(&cfg);
        if (ret != BK_OK)
        {
            os_printf("pipeline dec open failed\n");
        }

        if (bk_camera_get_enabled_devices_num() > 0
            && !bk_img_is_camera_display_reading())
        {
            bk_img_read_camera_display_start(IMG_CODEC_PIPELINE);
        }

        pipeline_is_first_open = false;
    }

    msg->cmd = LVGL_LVCAM_OPEN_CMD;
    msg->param = 0;
    ret = avdk_ipc_send(&lvgl_ipc, (void*)msg, sizeof(app_ipc_msg_t), MIPC_CHAN_SEND_FLAG_SYNC, 0);
    if (ret != BK_OK)
    {
        os_printf("%s avdk_ipc_send failed\n", __func__);
    }

    lvcam_is_open = true;
}

void lvcamera_close(void)
{
    os_printf("%s\r\n", __func__);
    bk_err_t ret;

    if (!lvcam_is_open) {
        os_printf("lvcam has not been opened, please input the \"lvcam open \" command\r\n");
        return;
    }

    msg->cmd = LVGL_LVCAM_CLOSE_CMD;
    msg->param = 0;
    ret = avdk_ipc_send(&lvgl_ipc, (void*)msg, sizeof(app_ipc_msg_t), MIPC_CHAN_SEND_FLAG_SYNC, 0);
    if (ret != BK_OK)
    {
        os_printf("%s avdk_ipc_send failed\n", __func__);
    }

    lvcam_is_open = false;
}

#define CMDS_COUNT  (sizeof(s_lvcamera_commands) / sizeof(struct cli_command))

void cli_lvcamera_cmd(char *pcWriteBuffer, int xWriteBufferLen, int argc, char **argv)
{
    os_printf("%s\r\n", __func__);

    if (os_strcmp(argv[1], "open") == 0)
    {
        lvcamera_open();
    }

    if (os_strcmp(argv[1], "close") == 0)
    {
        lvcamera_close();
    }
}

static const struct cli_command s_lvcamera_commands[] =
{
    {"lvcam", "lvcam", cli_lvcamera_cmd},
};

int cli_lvcamera_init(void)
{
    return cli_register_commands(s_lvcamera_commands, CMDS_COUNT);
}


void lvcamera_main_init(void)
{
    bk_err_t ret;

    cli_lvcamera_init();

    os_printf("!!!BK7258 LVGL CAMERA!!!\n");

    bk_pm_module_vote_boot_cp1_ctrl(PM_BOOT_CP1_MODULE_NAME_LVGL, PM_POWER_MODULE_STATE_ON);

    msg = os_malloc(sizeof(app_ipc_msg_t));
    if (!msg) {
        os_printf("app_ipc msg malloc fail\r\n");
        return;
    }

    msg->cmd = LVGL_OPEN_CMD;
    msg->param = (uint32_t)&lcd_config;
    ret = avdk_ipc_send(&lvgl_ipc, (void*)msg, sizeof(app_ipc_msg_t), MIPC_CHAN_SEND_FLAG_SYNC, 0);
    if (ret != BK_OK)
    {
        os_printf("%s avdk_ipc_send failed\n", __func__);
    }
}
#endif


#if (CONFIG_SYS_CPU1)
#include <components/frame_buffer.h>
#include <components/bk_lcd.h>
#include <components/media_types.h>
#include "lv_display_service.h"
#include "yuv_encode.h"
#include "mux_pipeline.h"
#include "bk_image_pipeline_codec.h"


extern uint8_t lvgl_disp_enable;
extern lv_vnd_config_t vendor_config;
static lv_obj_t * qr;

static void lv_example_qrcode(void)
{
    LV_IMG_DECLARE(bg_img);
    lv_obj_t * img = lv_img_create(lv_scr_act());
    lv_img_set_src(img, &bg_img);
    lv_obj_align(img, LV_ALIGN_CENTER, 0, 0);

    lv_obj_t * label = lv_label_create(lv_scr_act());
    lv_obj_set_width(label, LV_SIZE_CONTENT);
    lv_obj_set_height(label, LV_SIZE_CONTENT);
    lv_obj_set_x(label, 0);
    lv_obj_set_y(label, 200);
    lv_obj_set_align(label, LV_ALIGN_TOP_MID);
    lv_label_set_text(label, "Welcome to BEKEN");
    lv_obj_set_style_text_font(label, &lv_font_montserrat_32, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(label, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(label, 255, LV_PART_MAIN | LV_STATE_DEFAULT);

    lv_color_t bg_color = lv_palette_lighten(LV_PALETTE_LIGHT_BLUE, 5);
    lv_color_t fg_color = lv_palette_darken(LV_PALETTE_BLUE, 4);
    qr = lv_qrcode_create(lv_scr_act(), 260, fg_color, bg_color);

    /*Set data*/
    const char * data = "http://www.bekencorp.com";
    lv_qrcode_update(qr, data, os_strlen(data));
    lv_obj_align(qr, LV_ALIGN_CENTER, 0, 40);

    /*Add a border with bg_color*/
    lv_obj_set_style_border_color(qr, bg_color, 0);
    lv_obj_set_style_border_width(qr, 5, 0);
}

static void lvgl_frame_buffer_free(frame_buffer_t *frame_buffer)
{
    //to do
}

 frame_buffer_callback_t lvgl_cb =
{
    .free = lvgl_frame_buffer_free,
};

void lvgl_event_open_handle(void *param)
{
    os_printf("%s EVENT_LVGL_OPEN_IND \n", __func__);
    lvgl_disp_enable = 1;

    lv_vnd_config_t lv_vnd_config = {0};
    bk_lcd_config_t *lcd_config = (bk_lcd_config_t *)param;
    const bk_lcd_panel_t *panel = get_lcd_device_by_id(lcd_config->id);
    if (panel == NULL)
    {
        os_printf("Please open lcd peripheral config macro \n");
        return;
    }

    lv_vnd_config.draw_pixel_size = (60 * 1024) / sizeof(lv_color_t);
    lv_vnd_config.draw_buf_2_1 = LV_MEM_CUSTOM_ALLOC(lv_vnd_config.draw_pixel_size * sizeof(lv_color_t));
    lv_vnd_config.draw_buf_2_2 = NULL;
    lv_vnd_config.frame_buf_1 = frame_buffer_display_malloc(panel->width * panel->height * sizeof(lv_color_t));
    lv_vnd_config.frame_buf_2 = NULL;

    lv_vnd_config.lcd_hor_res = panel->width;
    lv_vnd_config.lcd_ver_res = panel->height;
    lv_vnd_config.rotation = ROTATE_NONE;

    lv_vendor_init(&lv_vnd_config);

    bk_display_open(lcd_config);

#if (CONFIG_TP)
    drv_tp_open(panel->width, panel->height, TP_MIRROR_NONE);
#endif

    lv_vendor_disp_lock();
    lv_example_qrcode();
    lv_vendor_disp_unlock();

    lv_vendor_start();
}

void lvgl_event_close_handle(void)
{
    lcd_display_close();

    lv_vendor_stop();

    lvgl_disp_enable = 0;

    lv_vendor_deinit();

#if (CONFIG_TP)
    drv_tp_close();
#endif

    os_printf("%s\r\n", __func__);
}

void lvgl_event_lvcam_lvgl_open_handle(void)
{
    lvgl_disp_enable = 1;
    lv_vnd_config_t *vnd_config = lv_vendor_get_config();

    lv_vendor_start();

//    lv_vendor_disp_lock();
//    lv_example_qrcode();
//    lv_vendor_disp_unlock();

    //if you return to displaying a static image, no need to redraw, otherwise you need to redraw ui.
    lv_lcd_display_frame(vnd_config->frame_buf_1);
}

void lvgl_event_lvcam_lvgl_close_handle(void)
{
    lv_vendor_stop();
//    lv_qrcode_delete(qr);

    lvgl_disp_enable = 0;
}
#endif


static uint32_t media_ipc_lvgl_callback(uint8_t *data, uint32_t size, void *param, ipc_obj_t ipc_obj)
{
#if (CONFIG_SYS_CPU1)
    app_ipc_msg_t *msg = (app_ipc_msg_t *)data;

    switch (msg->cmd)
    {
        case LVGL_OPEN_CMD:
            lvgl_event_open_handle((void *)msg->param);
            break;

        case LVGL_CLOSE_CMD:
            lvgl_event_close_handle();
            break;

        case LVGL_LVCAM_OPEN_CMD:
            lvgl_event_lvcam_lvgl_close_handle();
            break;

        case LVGL_LVCAM_CLOSE_CMD:
            lvgl_event_lvcam_lvgl_open_handle();
            break;

        default:
            break;
    }
#endif

    return 0;
}

void user_app_main(void)
{
#if CONFIG_INTEGRATION_DOORBELL
    doorbell_core_init();
#endif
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

    doorbell_service_init();

#if (CONFIG_SYS_CPU0)
    lvcamera_main_init();
#endif

    return 0;
}

