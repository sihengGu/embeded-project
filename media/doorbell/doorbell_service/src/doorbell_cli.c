#include "bk_private/bk_init.h"
#include <components/system.h>
#include <os/os.h>
#include <components/shell_task.h>
#include "cli.h"

#include "doorbell_service.h"
#include "doorbell_devices.h"

#include <components/bk_camera_service.h>
#include <components/bk_display_service.h>
#include <components/bk_image_service.h>

#include "media_utils.h"

#include <driver/pwr_clk.h>

#define LOGI(...) BK_LOGI(TAG, ##__VA_ARGS__)
#define LOGW(...) BK_LOGW(TAG, ##__VA_ARGS__)
#define LOGE(...) BK_LOGE(TAG, ##__VA_ARGS__)
#define LOGD(...) BK_LOGD(TAG, ##__VA_ARGS__)

#define TAG "db-service"

#define CMD_CONTAIN(value) cmd_contain(argc, argv, value)
#define GET_PPI(value)     get_ppi_from_cmd(argc, argv, value)
#define GET_NAME(value)    get_name_from_cmd(argc, argv, value)
#define GET_ROTATE()    get_rotate_from_cmd(argc, argv)

#if (defined(CONFIG_SYS_CPU0))

static uvc_config_t doorbell_uvc_config = MEDIA_UVC_DEFAULT_CONFIG();

//TODO
bk_err_t media_app_pipline_multicam_display_config(dualcam_disp_config_t *dualcam_config)
{
    return BK_FAIL;
}

#if (defined(CONFIG_WIFI_TRANSFER))
static const char s_read_module_name[10] = "test";

static void cli_avdk_process_frame_callback(frame_buffer_t *frame)
{
    if (frame->sequence % 30 == 0)
    {
        LOGI("%s, frame:%p, length:%d, sequence:%d, fmt:%d\n", __func__,
             frame->frame, frame->length, frame->sequence, frame->fmt);
    }
}

void cli_avdk_doorbell_transfer_cmd(char *pcWriteBuffer, int xWriteBufferLen, int argc, char **argv)
{
    if (os_strcmp(argv[1], "start") == 0)
    {
        LOGI("read start\n");

        image_format_t format = IMAGE_MJPEG;

        if (CMD_CONTAIN("h264"))
        {
            format = IMAGE_H264;
        }

        if (CMD_CONTAIN("h265"))
        {
            format = IMAGE_H265;
        }

        if (CMD_CONTAIN("yuv"))
        {
            format = IMAGE_YUV;
        }

        camera_read_task_create(UVC_SINGLE_STREAM, format, (char *)&s_read_module_name[0], cli_avdk_process_frame_callback);
    }
    else if (os_strcmp(argv[1], "stop") == 0)
    {
        camera_read_task_delete((char *)&s_read_module_name[0]);
    }
}

#endif

void cli_avdk_doorbell_dvp_cmd(char *pcWriteBuffer, int xWriteBufferLen, int argc, char **argv)
{
#if ((CONFIG_DVP_CAMERA && CONFIG_SOC_SMP) || !CONFIG_SOC_SMP)
    bk_err_t ret = 0;
    if (os_strcmp(argv[1], "open") == 0)
    {
        LOGI("dvp open ++\n");
        bk_pm_module_vote_boot_cp1_ctrl(PM_BOOT_CP1_MODULE_NAME_USER, PM_POWER_MODULE_STATE_ON);
        media_ppi_t ppi = GET_PPI(PPI_640X480);
        bk_dvp_config_t dvp_config;
        dvp_config.width = ppi >> 16;
        dvp_config.height = ppi & 0xFFFF;
        dvp_config.fps = FPS30;
        dvp_config.id = 0;

        if (CMD_CONTAIN("yuv"))
        {
            dvp_config.img_fomat = IMAGE_YUV;
        }

        if (CMD_CONTAIN("jpeg"))
        {
            dvp_config.img_fomat = IMAGE_MJPEG;

            if (CMD_CONTAIN("enc_yuv"))
            {
                dvp_config.img_fomat |= IMAGE_YUV;
            }
        }

        if (CMD_CONTAIN("h264"))
        {
            dvp_config.img_fomat = IMAGE_H264;

            if (CMD_CONTAIN("enc_yuv"))
            {
                dvp_config.img_fomat |= IMAGE_YUV;
            }
        }

        const dvp_sensor_config_t *sensor = bk_dvp_srvc_detect();

        if (sensor == NULL)
        {
            LOGE("%s sensor not found\n");
            return;
        }
        else
        {
            LOGI("%s sensor %s found\n", __func__, sensor->name);
        }

        LOGI("dvp open ++\n");

        ret = bk_dvp_srvc_open(&dvp_config);

        bk_pm_module_vote_boot_cp1_ctrl(PM_BOOT_CP1_MODULE_NAME_USER, PM_POWER_MODULE_STATE_OFF);
        LOGI("dvp open: %d --\n", ret);
    }
    else if (os_strcmp(argv[1], "close") == 0)
    {
        LOGI("dvp close ++\n");

        ret = bk_dvp_srvc_close();

        LOGI("dvp closed: %d --\n", ret);
    }
#else
    LOGI("project do not support dvp camera\n");
#endif
}

static void doorbell_uvc_state_callback(bk_usb_hub_port_info *info, uint32_t state)
{
    if (state == BK_UVC_CONNECT)
    {
        bk_uvc_device_brief_info_t *uvc_device_param = (bk_uvc_device_brief_info_t *)info->usb_device_param;
        bk_uvc_config_t *uvc_device_param_config = (bk_uvc_config_t *)info->usb_device_param_config;
        uint8_t frame_num = 0; // support resolution number
        uint8_t format_index = 0; // support output image fmt index
        uint8_t index = 0, i = 0;

        LOGI("Port: %d, PID: 0x%04X, VID: 0x%04X, BCD: 0x%04X, State: %d\n",
             info->port_index,
             uvc_device_param->vendor_id,
             uvc_device_param->product_id,
             uvc_device_param->device_bcd,
             state);

        uvc_device_param_config->vendor_id = uvc_device_param->vendor_id;
        uvc_device_param_config->product_id = uvc_device_param->product_id;

        format_index = uvc_device_param->format_index.yuv_format_index;
        if (format_index > 0)
        {
            frame_num = uvc_device_param->all_frame.yuv_frame_num;
            for (index = 0; index < frame_num; index++)
            {
                LOGI("\tYUV width:%d heigth:%d index:%d\r\n",
                     uvc_device_param->all_frame.yuv_frame[index].width,
                     uvc_device_param->all_frame.yuv_frame[index].height,
                     uvc_device_param->all_frame.yuv_frame[index].index);

                for (i = 0; i < uvc_device_param->all_frame.yuv_frame[index].fps_num; i++)
                {
                    LOGI("\t\tfps:%d\r\n", uvc_device_param->all_frame.yuv_frame[index].fps[i]);
                }
            }
        }

        format_index = uvc_device_param->format_index.mjpeg_format_index;
        if (format_index > 0)
        {
            frame_num = uvc_device_param->all_frame.mjpeg_frame_num;
            for (index = 0; index < frame_num; index++)
            {
                LOGI("\tMJPEG width:%d heigth:%d index:%d\r\n",
                     uvc_device_param->all_frame.mjpeg_frame[index].width,
                     uvc_device_param->all_frame.mjpeg_frame[index].height,
                     uvc_device_param->all_frame.mjpeg_frame[index].index);

                // iterate all support fps of current resolution
                for (i = 0; i < uvc_device_param->all_frame.mjpeg_frame[index].fps_num; i++)
                {
                    LOGI("\t\tfps:%d\r\n", uvc_device_param->all_frame.mjpeg_frame[index].fps[i]);
                }
            }
        }

        format_index = uvc_device_param->format_index.h264_format_index;
        if (format_index > 0)
        {
            frame_num = uvc_device_param->all_frame.h264_frame_num;
            for (index = 0; index < frame_num; index++)
            {
                LOGI("\tH264 width:%d heigth:%d index:%d\r\n",
                     uvc_device_param->all_frame.h264_frame[index].width,
                     uvc_device_param->all_frame.h264_frame[index].height,
                     uvc_device_param->all_frame.h264_frame[index].index);

                // iterate all support fps of current resolution
                for (int i = 0; i < uvc_device_param->all_frame.h264_frame[index].fps_num; i++)
                {
                    LOGI("\t\tfps:%d\r\n", uvc_device_param->all_frame.h264_frame[index].fps[i]);
                }
            }
        }

        format_index = uvc_device_param->format_index.h265_format_index;
        if (format_index > 0)
        {
            frame_num = uvc_device_param->all_frame.h265_frame_num;
            for (index = 0; index < frame_num; index++)
            {
                LOGI("\tH265 width:%d heigth:%d index:%d\r\n",
                     uvc_device_param->all_frame.h265_frame[index].width,
                     uvc_device_param->all_frame.h265_frame[index].height,
                     uvc_device_param->all_frame.h265_frame[index].index);

                // iterate all support fps of current resolution
                for (i = 0; i < uvc_device_param->all_frame.h265_frame[index].fps_num; i++)
                {
                    LOGI("\t\tfps:%d\r\n", uvc_device_param->all_frame.h265_frame[index].fps[i]);
                }
            }
        }

    }
    else
    {
        LOGI("%s %d %d\n", __func__, __LINE__, state);
    }


}


void cli_avdk_doorbell_uvc_cmd(char *pcWriteBuffer, int xWriteBufferLen, int argc, char **argv)
{
    bk_err_t ret = 0;

    if (os_strcmp(argv[1], "open") == 0)
    {
        if (argc < 4)
        {
            LOGE("param error...\n");
            return;
        }

        media_ppi_t ppi = GET_PPI(PPI_640X480);
#if (CONFIG_MEDIA_PIPELINE_APP)
        doorbell_uvc_config.img_format = IMAGE_MJPEG | IMAGE_H264;
#endif
        doorbell_uvc_config.width = ppi >> 16;
        doorbell_uvc_config.height = ppi & 0xFFFF;
        ret = bk_camera_uvc_power_on(doorbell_uvc_state_callback);

        if (ret != BK_OK)
        {
            LOGE("uvc power on failed\n");
            return;
        }

        doorbell_uvc_config.port = os_strtoul(argv[2], NULL, 10) & 0xFF;
        LOGI("%s, open port:%d\n", __func__, doorbell_uvc_config.port);

        ret = bk_camera_uvc_open(&doorbell_uvc_config);

        if (ret != BK_OK)
        {
            LOGE("uvc open failed\n");
            return;
        }
    }
    else if (os_strcmp(argv[1], "close") == 0)
    {
        if (argc < 3)
        {
            LOGE("param error...\n");
            return;
        }

        uint8_t port = os_strtoul(argv[2], NULL, 10) & 0xFF;
        LOGI("%s, close port:%d\n", __func__, port);

        ret = bk_camera_uvc_close(port);
        ret = bk_camera_uvc_power_off();

        if (bk_img_is_camera_display_reading())
        {
            bk_img_read_camera_display_stop();
        }
    }
    else if (os_strcmp(argv[1], "change") == 0)
    {
        if (argc < 3)
        {
            LOGE("param error...\n");
            return;
        }

        uint8_t port = os_strtoul(argv[2], NULL, 10) & 0xFF;
        LOGI("%s, change use port:%d\n", __func__, port);

        bk_camera_uvc_change_main_device(port);
    }
    else
    {
        LOGI("%s, time:%d\n", __func__, media_get_current_timer());
    }

#if (CONFIG_STANDARD_DUALSTREAM)
    if(os_strcmp(argv[1], "dualH26x") == 0)
    {
        uvc_config_t g_uvc_h26x_config = MEDIA_UVC_H26X_DEFAULT_CONFIG();
        media_ppi_t ppi = GET_PPI(PPI_1280X720);

        g_uvc_h26x_config.width  = ppi >> 16;
        g_uvc_h26x_config.height = ppi & 0xFFFF;

        if (os_strcmp(argv[2], "open") == 0)
        {
            if (argc >= 4)
                g_uvc_h26x_config.port = os_strtoul(argv[3], NULL, 10) & 0xFF;

            if (os_strcmp(argv[4], "h264") == 0)
                g_uvc_h26x_config.img_format = IMAGE_H264;
            else if (os_strcmp(argv[4], "h265") == 0)
                g_uvc_h26x_config.img_format = IMAGE_H265;

            ret = bk_camera_uvc_h26x_power_on(doorbell_uvc_state_callback);
            if (ret != BK_OK)
            {
                LOGE("uvc camera h26x power on failed\r\n");
                ret = BK_FAIL;
            }
            else
            {
                ret = bk_camera_uvc_h26x_open(&g_uvc_h26x_config);
                LOGI("h26x open %d\r\n", ret);
            }
        }
        else if (os_strcmp(argv[2], "close") == 0)
        {
            if (argc >= 4)
            {
                uint8_t port = os_strtoul(argv[3], NULL, 10) & 0xFF;
                LOGI("port_id:%d\r\n", port);

                ret = bk_camera_uvc_h26x_close(g_uvc_h26x_config.port);
                bk_camera_uvc_h26x_power_off();
            }
        }
    }

#endif
}

void cli_avdk_doorbell_lcd_cmd(char *pcWriteBuffer, int xWriteBufferLen, int argc, char **argv)
{
    bk_err_t ret = 0;

    char *name = "NULL";
    rott_angle_t rotate = ROTATE_NONE;
    name = GET_NAME(name);

    if (CMD_CONTAIN("rotate"))
    {
        rotate = GET_ROTATE();
        ret = bk_img_rotate(rotate);
    }
    if (CMD_CONTAIN("scale"))
    {
        ret = bk_img_scale(480, 854);
    }

    if (os_strcmp(argv[1], "open") == 0)
    {
        LOGI("name: %s\n", name);
        bk_lcd_config_t bk_lcd_config = {0};
        bk_lcd_config.id = bk_display_get_id_by_name(name);
        LOGI("get lcd id: %d\n", bk_lcd_config.id);
        ret = bk_display_open(&bk_lcd_config);

        if (bk_camera_get_enabled_devices_num() > 0
            && !bk_img_is_camera_display_reading())
        {
            bk_img_read_camera_display_start(IMG_CODEC_FRAME);
        }
    }

    if (os_strcmp(argv[1], "close") == 0)
    {
        if (bk_img_is_camera_display_reading())
        {
            bk_img_read_camera_display_stop();
        }

        ret = bk_display_close();
    }
    if (os_strcmp(argv[1], "backlight") == 0)
    {
        //TODO
    }
    if (os_strcmp(argv[1], "display") == 0)
    {
        //TODO
    }
    if (os_strcmp(argv[1], "dma2d_blend") == 0)
    {
#if (CONFIG_LCD_DMA2D_BLEND)
        if (argc < 3)
        {
            ret = kParamErr;
            return;
        }

        bk_display_blend_cfg_t blend = {0} ;
        if (os_strcmp(argv[2], "open") == 0)
        {
            //TODO
        }
        else if (os_memcmp(argv[2], "wifi", 4) == 0)
        {
            if (argc < 4)
            {
                ret = kParamErr;
                return;
            }

            blend.param =  os_strtoul(argv[3], NULL, 10) & 0xFFFF;
            LOGI("wifi dma2d blend data = %d\r\n", blend.data[0]);
            bk_display_blend_config(DISPLAY_BLEND_WIFI, true, &blend);
        }
        else if (os_memcmp(argv[2], "clock", 4) == 0)
        {
            if (argc < 4)
            {
                ret = kParamErr;
                return;
            }

            os_memcpy(blend.data, argv[3], 5);
            LOGI("time dma2d blend data = %s\r\n", blend.data);
            bk_display_blend_config(DISPLAY_BLEND_TIME, true, &blend);
        }
        else if (os_memcmp(argv[2], "data", 4) == 0)
        {
            os_memcpy(blend.data, argv[3], 5);
            LOGI("data dma2d blend data = %s\r\n", blend.data);
            bk_display_blend_config(DISPLAY_BLEND_DATA, true, &blend);
        }
        else if (os_memcmp(argv[2], "ver", 3) == 0)
        {
            uint8_t version[] = "VL4 V1.23.34";
            os_memcpy(blend.data, version, sizeof(version));
            LOGD("ver dma2d blend data = %s\r\n", blend.data);
            bk_display_blend_config(DISPLAY_BLEND_VERSION, true, &blend);
        }
        else if (os_strcmp(argv[2], "close") == 0)
        {
            if (argc < 4)
            {
                //TODO
                LOGI(" dma2d blend close deinit\r\n");
            }
            else
            {
                if (os_strcmp(argv[3], "wifi") == 0)
                {
                    bk_display_blend_config(DISPLAY_BLEND_WIFI, false, NULL);
                }
                else if (os_strcmp(argv[3], "clock") == 0)
                {
                    bk_display_blend_config(DISPLAY_BLEND_TIME, false, NULL);
                }
                else if (os_strcmp(argv[3], "ver") == 0)
                {
                    bk_display_blend_config(DISPLAY_BLEND_VERSION, false, NULL);
                }
                else if (os_strcmp(argv[3], "data") == 0)
                {
                    bk_display_blend_config(DISPLAY_BLEND_DATA, false, NULL);
                }
                else
                {
                    //TODO
                }
            }
        }
        else
        {
            LOGI("cmd not support \r\n");
        }
#endif
    }

    if (os_strcmp(argv[1], "status") == 0)
    {
        //TODO
        ret = BK_OK;
    }

    LOGI("%s ret: %d\n", __func__, ret);
}

void cli_avdk_doorbell_pipeline_cmd(char *pcWriteBuffer, int xWriteBufferLen, int argc, char **argv)
{
    bk_err_t ret = BK_FAIL;

    if (os_strcmp(argv[1], "dualcam_top_bottom") == 0)
    {
        uint8_t port = os_strtoul(argv[2], NULL, 10) & 0xFF;
        uint8_t camera_another = 0;
        if (port == UVC_PORT_UNKNOW || port >= UVC_PORT_3)
        {
            ret = kParamErr;
            goto out;
        }
        if (port == UVC_PORT_1)
        {
            camera_another = UVC_PORT_2;
        }
        else
        {
            camera_another = UVC_PORT_1;
        }
        dualcam_disp_config_t dualcam_disp;
        dualcam_disp.cam_config[0].port = port;
        dualcam_disp.cam_config[0].camera_position = CAMERA_TOP;
        dualcam_disp.cam_config[0].camera_en = 1;

        dualcam_disp.cam_config[1].port = camera_another;
        dualcam_disp.cam_config[1].camera_position = CAMERA_BOTTOM;
        dualcam_disp.cam_config[1].camera_en = 1;

        dualcam_disp.disp_mode = DUAL_CAM_TOP_BOTTOM_DISP;
        ret = media_app_pipline_multicam_display_config(&dualcam_disp);
    }

    if (os_strcmp(argv[1], "dualcam_full") == 0)
    {
        uint8_t port = os_strtoul(argv[2], NULL, 10) & 0xFF;
        uint8_t camera_another = 0;
        if (port == UVC_PORT_UNKNOW || port >= UVC_PORT_3)
        {
            ret = kParamErr;
            goto out;
        }

        if (port == UVC_PORT_1)
        {
            camera_another = UVC_PORT_2;
        }
        else
        {
            camera_another = UVC_PORT_1;
        }
        dualcam_disp_config_t dualcam_disp = {0};
        dualcam_disp.disp_mode = SINGLE_CAM_DISP;
        dualcam_disp.cam_config[camera_another].camera_en = 0;
        dualcam_disp.cam_config[port - 1].camera_en = 1;
        dualcam_disp.cam_config[port - 1].port = port;
        dualcam_disp.cam_config[port - 1].camera_position = CAMERA_MAIN_FULL;
        ret = media_app_pipline_multicam_display_config(&dualcam_disp);
    }
    if (os_strcmp(argv[1], "dualcam_pip") == 0)
    {
        uint8_t port = os_strtoul(argv[2], NULL, 10) & 0xFF;
        uint8_t camera_another = 0;
        if (port == UVC_PORT_UNKNOW || port >= UVC_PORT_3)
        {
            ret = kParamErr;
            goto out;
        }
        if (port == UVC_PORT_1)
        {
            camera_another = UVC_PORT_2;
        }
        else
        {
            camera_another = UVC_PORT_1;
        }
        dualcam_disp_config_t dualcam_disp;
        dualcam_disp.cam_config[port - 1].port = port;
        dualcam_disp.cam_config[port - 1].camera_position = CAMERA_MAIN_FULL;
        dualcam_disp.cam_config[port - 1].camera_en = 1;

        dualcam_disp.cam_config[camera_another - 1].port = camera_another;
        dualcam_disp.cam_config[camera_another - 1].camera_position = CAMERA_SUB_INSERT;
        dualcam_disp.cam_config[camera_another - 1].camera_en = 1;

        dualcam_disp.disp_mode = DUAL_CAM_PIP_DISP;
        ret = media_app_pipline_multicam_display_config(&dualcam_disp);
    }

    if (os_strcmp(argv[1], "lcd_open") == 0)
    {
        bk_lcd_config_t config;
        char *name = "st7792";
        name = GET_NAME(name);
        config.id = bk_display_get_id_by_name(name);
        pipeline_codec_cfg_t cfg = {
            .rotate = ROTATE_NONE,
            .output_fmt = PIXEL_FMT_RGB565_LE,
        };

        if (CMD_CONTAIN("rotate"))
        {

            if (CMD_CONTAIN("sw"))
            {
                cfg.output_fmt = PIXEL_FMT_RGB888;
            }
            else
            {
                cfg.output_fmt = PIXEL_FMT_RGB565_LE;
            }
            cfg.rotate = GET_ROTATE();
        }

        //dualcam_disp_config_t dualcam_disp = {0};
#if CONFIG_SUPPORTED_IMAGE_MAX_720P
        //dualcam_disp.disp_mode = SINGLE_720P_DISP;
#else
        //dualcam_disp.disp_mode = SINGLE_CAM_DISP;
        //dualcam_disp.cam_config[1].camera_en = 0;
        //dualcam_disp.cam_config[0].camera_en = 1;
        //dualcam_disp.cam_config[0].port = 0;
        //dualcam_disp.cam_config[0].camera_position = CAMERA_MAIN_FULL;
#endif
        ret = bk_display_open(&config);

        if (ret != BK_OK)
        {
            LOGE("display open failed\n");
        }

        ret = bk_img_pipeline_display_open(&cfg);

        if (ret != BK_OK)
        {
            LOGE("pipeline dec open failed\n");
        }

        //ret = media_app_pipline_multicam_display_config(&dualcam_disp);

        if (bk_camera_get_enabled_devices_num() > 0
            && !bk_img_is_camera_display_reading())
        {
            bk_img_read_camera_display_start(IMG_CODEC_PIPELINE);
        }

    }

    if (os_strcmp(argv[1], "lcd_close") == 0)
    {
        ret = bk_img_pipeline_display_close();

        if (ret != BK_OK)
        {
            LOGE("pipeline dec close failed\n");
        }

        ret = bk_display_close();

        if (ret != BK_OK)
        {
            LOGE("display close failed\n");
        }

        if (bk_img_is_camera_display_reading())
        {
            bk_img_read_camera_display_stop();
        }
    }

    if (os_strcmp(argv[1], "h264_open") == 0)
    {
        pipeline_h264_cfg_t cfg = {
            .rotate = ROTATE_90,
        };

        ret = bk_img_pipeline_h264_enable(&cfg);

        if (ret != BK_OK)
        {
            LOGE("h264 pipeline enable failed\n");
            goto out;
        }

        if (bk_camera_get_enabled_devices_num() > 0
            && !bk_img_is_camera_display_reading())
        {
            bk_img_read_camera_display_start(IMG_CODEC_PIPELINE);
        }
    }

    if (os_strcmp(argv[1], "h264_close") == 0)
    {
        ret = bk_img_pipeline_h264_disable();

        if (ret == BK_OK && bk_img_is_camera_display_reading())
        {
            bk_img_read_camera_display_stop();
        }
    }

    if (os_strcmp(argv[1], "dump") == 0)
    {
        //ret = media_app_pipeline_dump();
    }

out:

    LOGI("%s ret: %d\n", __func__, ret);
}

void cli_avdk_doorbell_h264_cmd(char *pcWriteBuffer, int xWriteBufferLen, int argc, char **argv)
{
    bk_err_t ret = BK_FAIL;

    if (os_strcmp(argv[1], "get_config") == 0)
    {
        h264_base_config_t config;
        ret = bk_img_h264_compress_ratio_get(&config);
        if (ret == BK_OK)
        {
            LOGI("h264_encode_state:%d\r\n", config.h264_state);
            LOGI("p_frame_cnt      :%d\r\n", config.p_frame_cnt);
            LOGI("profile_id       :%d\r\n", config.profile_id);
            LOGI("qp               :%d\r\n", config.qp);
            LOGI("num_imb_bits     :%d\r\n", config.num_imb_bits);
            LOGI("num_pmb_bits     :%d\r\n", config.num_pmb_bits);
            LOGI("width            :%d\r\n", config.width);
            LOGI("height           :%d\r\n", config.height);
        }
    }

    if (os_strcmp(argv[1], "set_config") == 0)
    {
        if (argc >= 7)
        {
            compress_ratio_t compress = {0};
            compress.mode = H264_MODE;
            compress.enable = 1;
            compress.qp.init_qp = os_strtoul(argv[2], NULL, 10);
            compress.qp.i_max_qp = os_strtoul(argv[3], NULL, 10);
            compress.qp.p_max_qp = os_strtoul(argv[4], NULL, 10);
            compress.imb_bits = os_strtoul(argv[5], NULL, 10);
            compress.pmb_bits = os_strtoul(argv[6], NULL, 10);

            ret = bk_img_hw_encode_compress_ratio_set(&compress);
        }
    }

    LOGI("%s ret: %d\n", __func__, ret);
}

void cli_avdk_doorbell_jpeg_cmd(char *pcWriteBuffer, int xWriteBufferLen, int argc, char **argv)
{
    bk_err_t ret = BK_FAIL;

    if (os_strcmp(argv[1], "get_config") == 0)
    {
        // not support
    }

    if (os_strcmp(argv[1], "set_config") == 0)
    {
        if (argc >= 4)
        {
            compress_ratio_t compress = {0};
            compress.mode = JPEG_MODE;
            compress.enable = 1;
            compress.jpeg_up = os_strtoul(argv[2], NULL, 10) * 1024;
            compress.jpeg_low = os_strtoul(argv[3], NULL, 10) * 1024;
            ret = bk_img_hw_encode_compress_ratio_set(&compress);
        }
    }

    LOGI("%s ret: %d\n", __func__, ret);
}

#if (CONFIG_MEDIA_MAJOR)
void media_uvc_printf_emun_information(bk_usb_hub_port_info *port_info)
{
    bk_uvc_device_brief_info_t *uvc_device_param = (bk_uvc_device_brief_info_t *)port_info->usb_device_param;
    bk_uvc_config_t *uvc_device_param_config = (bk_uvc_config_t *)port_info->usb_device_param_config;
    uint8_t frame_num = 0; // support resolution number
    uint8_t format_index = 0; // support output image fmt index
    uint8_t index = 0, i = 0;

    LOGI("CAM_ID:0x%x\r\n", port_info->port_index - 1);
    LOGI("VID:0x%x\r\n", uvc_device_param->vendor_id);
    LOGI("PID:0x%x\r\n", uvc_device_param->product_id);
    LOGI("BCD:0x%x\r\n", uvc_device_param->device_bcd);
    uvc_device_param_config->vendor_id = uvc_device_param->vendor_id;
    uvc_device_param_config->product_id = uvc_device_param->product_id;

    format_index = uvc_device_param->format_index.yuv_format_index;
    if (format_index > 0)
    {
        frame_num = uvc_device_param->all_frame.yuv_frame_num;
        for (index = 0; index < frame_num; index++)
        {
            LOGI("YUV width:%d heigth:%d index:%d\r\n",
                 uvc_device_param->all_frame.yuv_frame[index].width,
                 uvc_device_param->all_frame.yuv_frame[index].height,
                 uvc_device_param->all_frame.yuv_frame[index].index);

            for (i = 0; i < uvc_device_param->all_frame.yuv_frame[index].fps_num; i++)
            {
                LOGI("YUV fps:%d\r\n", uvc_device_param->all_frame.yuv_frame[index].fps[i]);
            }
        }
    }

    format_index = uvc_device_param->format_index.mjpeg_format_index;
    if (format_index > 0)
    {
        frame_num = uvc_device_param->all_frame.mjpeg_frame_num;
        for (index = 0; index < frame_num; index++)
        {
            LOGI("MJPEG width:%d heigth:%d index:%d\r\n",
                 uvc_device_param->all_frame.mjpeg_frame[index].width,
                 uvc_device_param->all_frame.mjpeg_frame[index].height,
                 uvc_device_param->all_frame.mjpeg_frame[index].index);

            // iterate all support fps of current resolution
            for (i = 0; i < uvc_device_param->all_frame.mjpeg_frame[index].fps_num; i++)
            {
                LOGI("MJPEG fps:%d\r\n", uvc_device_param->all_frame.mjpeg_frame[index].fps[i]);
            }
        }
    }

    format_index = uvc_device_param->format_index.h264_format_index;
    if (format_index > 0)
    {
        frame_num = uvc_device_param->all_frame.h264_frame_num;
        for (index = 0; index < frame_num; index++)
        {
            LOGI("H264 width:%d heigth:%d index:%d\r\n",
                 uvc_device_param->all_frame.h264_frame[index].width,
                 uvc_device_param->all_frame.h264_frame[index].height,
                 uvc_device_param->all_frame.h264_frame[index].index);

            // iterate all support fps of current resolution
            for (int i = 0; i < uvc_device_param->all_frame.h264_frame[index].fps_num; i++)
            {
                LOGI("H264 fps:%d\r\n", uvc_device_param->all_frame.h264_frame[index].fps[i]);
            }
        }
    }

    format_index = uvc_device_param->format_index.h265_format_index;
    if (format_index > 0)
    {
        frame_num = uvc_device_param->all_frame.h265_frame_num;
        for (index = 0; index < frame_num; index++)
        {
            LOGI("H265 width:%d heigth:%d index:%d\r\n",
                 uvc_device_param->all_frame.h265_frame[index].width,
                 uvc_device_param->all_frame.h265_frame[index].height,
                 uvc_device_param->all_frame.h265_frame[index].index);

            // iterate all support fps of current resolution
            for (i = 0; i < uvc_device_param->all_frame.h265_frame[index].fps_num; i++)
            {
                LOGI("H265 fps:%d\r\n", uvc_device_param->all_frame.h265_frame[index].fps[i]);
            }
        }
    }
}

void media_uvc_reset_camera_ppi(uvc_config_t *config)
{
    if (config == NULL)
    {
        LOGI("%s, device info empty\r\n", __func__);
    }

    uvc_config_t tmp_device = MEDIA_UVC_DEFAULT_CONFIG();

    os_memcpy(&tmp_device, config, sizeof(uvc_config_t));

    if (bk_camera_uvc_set_config(&tmp_device) != BK_OK)
    {
        LOGI("%s, reset failed.....\r\n", __func__);
    }
}

void media_uvc_state_callback(bk_usb_hub_port_info *param, uint32_t state)
{
    LOGI("%s, %d, state:%d\r\n", __func__, __LINE__, state);
    switch (state)
    {
        case BK_UVC_CONNECT:
            //          media_uvc_printf_emun_information((bk_usb_hub_port_info *)param);
            break;

        case BK_UVC_DISCONNECT:
            LOGI("%s, %d, state:%d\r\n", __func__, __LINE__, state);
            break;

        case BK_UVC_PPI_ERROR:
           // media_uvc_reset_camera_ppi((uvc_config_t *)param);
            break;

        default:
            break;
    }
}

void media_cli_test_cmd(char *pcWriteBuffer, int xWriteBufferLen, int argc, char **argv)
{
    int ret = -2;
    char *msg = NULL;

    LOGI("%s +++\n", __func__);

    if (argc <= 2)
    {
        ret = kParamErr;
        goto output;
    }
    else
    {
        if (os_strcmp(argv[1], "dvp") == 0)
        {
            media_ppi_t ppi = GET_PPI(PPI_640X480);
            bk_dvp_config_t dvp_config;
            dvp_config.width = ppi >> 16;
            dvp_config.height = ppi & 0xFFFF;
            dvp_config.fps = FPS20;
            dvp_config.id = 0;

            if (CMD_CONTAIN("yuv"))
            {
                dvp_config.img_fomat = IMAGE_YUV;
            }

            if (CMD_CONTAIN("jpeg"))
            {
                dvp_config.img_fomat = IMAGE_MJPEG;

                if (CMD_CONTAIN("enc_yuv"))
                {
                    dvp_config.img_fomat |= IMAGE_YUV;
                }
            }

            if (CMD_CONTAIN("h264"))
            {
                dvp_config.img_fomat = IMAGE_H264;

                if (CMD_CONTAIN("enc_yuv"))
                {
                    dvp_config.img_fomat |= IMAGE_YUV;
                }
            }

            if (os_strcmp(argv[2], "open") == 0)
            {
                ret = bk_dvp_srvc_open(&dvp_config);

                if ((LCD_STATE_ENABLED == bk_display_get_state())
                    && !bk_img_is_camera_display_reading())
                {
                    bk_img_read_camera_display_start(IMG_CODEC_FRAME);
                }
            }

            if (os_strcmp(argv[2], "close") == 0)
            {
                if (bk_img_is_camera_display_reading())
                {
                    bk_img_read_camera_display_stop();
                }

                ret = bk_dvp_srvc_close();
            }
        }

        if (os_strcmp(argv[1], "uvc") == 0)
        {
            media_ppi_t ppi = GET_PPI(PPI_640X480);
            uvc_config_t config = MEDIA_UVC_DEFAULT_CONFIG();
            config.img_format = IMAGE_MJPEG | IMAGE_H264;

            config.width = ppi >> 16;
            config.height = ppi & 0xFFFF;

            if (CMD_CONTAIN("h264"))
            {
                config.img_format = IMAGE_H264;
            }

            if (CMD_CONTAIN("h265"))
            {
                config.img_format = IMAGE_H265;
            }

            if (os_strcmp(argv[2], "open") == 0)
            {
                if (argc >= 4)
                {
                    config.port = os_strtoul(argv[3], NULL, 10) & 0xFF;
                    LOGI("camera_id:%d\r\n", config.port);

                    if (bk_camera_uvc_power_on(media_uvc_state_callback) != BK_OK)
                    {
                        LOGE("uvc camera power on failed\r\n");
                        ret = BK_FAIL;
                    }
                    else
                    {
                        ret = bk_camera_uvc_open(&config);
                    }
                }
                else
                {
                    ret = BK_ERR_PARAM;
                }

                if (LCD_STATE_ENABLED == bk_display_get_state()
                    && !bk_img_is_camera_display_reading())
                {
                    bk_img_read_camera_display_start(IMG_CODEC_FRAME);
                }

            }
            else if (os_strcmp(argv[2], "set_param") == 0)
            {
                if (argc >= 4)
                {
                    config.port = os_strtoul(argv[3], NULL, 10) & 0xFF;
                    LOGI("camera_id:%d\r\n", config.port);
                    ret = bk_camera_uvc_set_config(&config);
                }
                else
                {
                    ret = BK_ERR_PARAM;
                }

            }
            else if (os_strcmp(argv[2], "close") == 0)
            {
                if (argc >= 4)
                {
                    uint8_t port = os_strtoul(argv[3], NULL, 10) & 0xFF;
                    LOGI("port_id:%d\r\n", port);

                    ret = bk_camera_uvc_close(port);
                    bk_camera_uvc_power_off();

                    if (bk_img_is_camera_display_reading())
                    {
                        bk_img_read_camera_display_stop();
                    }
                }
            }
        }


#if (CONFIG_STANDARD_DUALSTREAM)
		if(os_strcmp(argv[1], "dualH26x") == 0)
		{
			uvc_config_t g_uvc_h26x_config = MEDIA_UVC_H26X_DEFAULT_CONFIG();
			media_ppi_t ppi = GET_PPI(PPI_1280X720); __maybe_unused_var(ppi);

			g_uvc_h26x_config.width  = ppi >> 16;
			g_uvc_h26x_config.height = ppi & 0xFFFF;

			if (os_strcmp(argv[2], "open") == 0)
			{
				if (argc >= 4)
					g_uvc_h26x_config.port = os_strtoul(argv[3], NULL, 10) & 0xFF;

				if (os_strcmp(argv[4], "h264") == 0)
					g_uvc_h26x_config.img_format = IMAGE_H264;
				else if (os_strcmp(argv[4], "h265") == 0)
					g_uvc_h26x_config.img_format = IMAGE_H265;

				ret = bk_camera_uvc_h26x_power_on(media_uvc_state_callback);
				if (ret != BK_OK)
				{
					LOGE("uvc camera h26x power on failed\r\n");
					ret = BK_FAIL;
				}
				else
				{
					ret = bk_camera_uvc_h26x_open(&g_uvc_h26x_config);
					LOGI("h26x open %d\r\n", ret);
				}
			}
			else if (os_strcmp(argv[2], "close") == 0)
			{
				if (argc >= 4)
				{
					uint8_t port = os_strtoul(argv[3], NULL, 10) & 0xFF;
					LOGI("port_id:%d\r\n", port);

					ret = bk_camera_uvc_h26x_close(g_uvc_h26x_config.port);
					bk_camera_uvc_h26x_power_off();
				}
			}
		}

#endif



        if (os_strcmp(argv[1], "compress") == 0)
        {
            compress_ratio_t compress = {0};

            if (os_strcmp(argv[2], "h264") == 0)
            {
                if (argc >= 8)
                {
                    compress.mode = H264_MODE;
                    compress.enable = 1;
                    compress.qp.init_qp = os_strtoul(argv[3], NULL, 10);
                    compress.qp.i_max_qp = os_strtoul(argv[4], NULL, 10);
                    compress.qp.p_max_qp = os_strtoul(argv[5], NULL, 10);
                    compress.imb_bits = os_strtoul(argv[6], NULL, 10);
                    compress.pmb_bits = os_strtoul(argv[7], NULL, 10);

                    ret = bk_img_hw_encode_compress_ratio_set(&compress);
                }
            }
            else if (os_strcmp(argv[2], "jpeg") == 0)
            {
                if (argc >= 6)
                {
                    compress.mode = JPEG_MODE;
                    compress.enable = os_strtoul(argv[3], NULL, 10);
                    compress.jpeg_up = 1024 * os_strtoul(argv[4], NULL, 10);
                    compress.jpeg_low = 1024 * os_strtoul(argv[5], NULL, 10);

                    ret = bk_img_hw_encode_compress_ratio_set(&compress);
                }
            }
        }

        if (os_strcmp(argv[1], "storage") == 0)
        {
#ifdef CONFIG_IMAGE_STORAGE
            image_format_t format = IMAGE_MJPEG;

            if (CMD_CONTAIN("h264"))
            {
                format = H264_MODE;
            }

            if (CMD_CONTAIN("h265"))
            {
                format = H264_MODE;
            }

            if (CMD_CONTAIN("yuv"))
            {
                format = H264_MODE;
            }

            if (os_strcmp(argv[2], "open") == 0)
            {
                ret = bk_image_recode_open(format);
            }
            else if (os_strcmp(argv[2], "close") == 0)
            {
                ret = bk_image_recode_close();
            }
            else if (os_strcmp(argv[2], "start") == 0)
            {
                ret = bk_image_recode_start();
            }
            else if (os_strcmp(argv[2], "stop") == 0)
            {
                ret = bk_image_recode_stop();
            }
            else
            {
                ret = kParamErr;
            }
#endif
        }

        if (os_strcmp(argv[1], "lcd") == 0)
        {
            char *name = "NULL";
            rott_angle_t rotate = ROTATE_NONE;
            //rott_angle_t yuv2rgb = ROTATE_NONE;
            name = GET_NAME(name);

            if (CMD_CONTAIN("rotate"))
            {
                rotate = GET_ROTATE();
                ret = bk_img_rotate(rotate);
            }
            if (CMD_CONTAIN("scale"))
            {
                ret = bk_img_scale(480, 854);
            }
            if (os_strcmp(argv[2], "open") == 0)
            {
                bk_lcd_config_t bk_lcd_config = {0};
                bk_lcd_config.id = bk_display_get_id_by_name(name);
                LOGI("get lcd id: %d\n", bk_lcd_config.id);
                ret = bk_display_open(&bk_lcd_config);

                if (bk_camera_get_enabled_devices_num() > 0
                    && !bk_img_is_camera_display_reading())
                {
                    bk_img_read_camera_display_start(IMG_CODEC_FRAME);
                }
            }

            if (os_strcmp(argv[2], "close") == 0)
            {
                if (bk_img_is_camera_display_reading())
                {
                    bk_img_read_camera_display_stop();
                }

                ret = bk_display_close();
            }
            if (os_strcmp(argv[2], "backlight") == 0)
            {
                uint8_t level = os_strtoul(argv[3], NULL, 10) & 0xFF;
                ret = media_app_lcd_set_backlight(level);
            }
            if (os_strcmp(argv[2], "display") == 0)
            {
                //TODO
            }
            if (os_strcmp(argv[2], "dma2d_blend") == 0)
            {
                if (argc < 4)
                {
                    ret = kParamErr;
                    goto output;
                }

                bk_display_blend_cfg_t blend = {0} ;
                if (os_strcmp(argv[3], "open") == 0)
                {
                    //TODO
                }
                else if (os_memcmp(argv[3], "wifi", 4) == 0)
                {
                    if (argc < 5)
                    {
                        ret = kParamErr;
                        goto output;
                    }

                    blend.param =  os_strtoul(argv[4], NULL, 10) & 0xFFFF;
                    LOGI("wifi dma2d blend data = %d\r\n", blend.data[0]);
                    bk_display_blend_config(DISPLAY_BLEND_WIFI, true, &blend);
                }
                else if (os_memcmp(argv[3], "clock", 4) == 0)
                {
                    if (argc < 5)
                    {
                        ret = kParamErr;
                        goto output;
                    }

                    os_memcpy(blend.data, argv[4], 5);
                    LOGI("time dma2d blend data = %s\r\n", blend.data);
                    bk_display_blend_config(DISPLAY_BLEND_TIME, true, &blend);
                }
                else if (os_memcmp(argv[3], "data", 4) == 0)
                {
                    os_memcpy(blend.data, argv[4], 5);
                    LOGI("data dma2d blend data = %s\r\n", blend.data);
                    bk_display_blend_config(DISPLAY_BLEND_DATA, true, &blend);
                }
                else if (os_memcmp(argv[3], "ver", 3) == 0)
                {
                    uint8_t version[] = "VL4 V1.23.34";
                    os_memcpy(blend.data, version, sizeof(version));
                    LOGD("ver dma2d blend data = %s\r\n", blend.data);
                    bk_display_blend_config(DISPLAY_BLEND_VERSION, true, &blend);
                }
                else if (os_strcmp(argv[3], "close") == 0)
                {
                    if (argc < 5)
                    {
                        //TODO
                        LOGI(" dma2d blend close deinit\r\n");
                    }
                    else
                    {
                        if (os_strcmp(argv[4], "wifi") == 0)
                        {
                            bk_display_blend_config(DISPLAY_BLEND_WIFI, false, NULL);
                        }
                        else if (os_strcmp(argv[4], "clock") == 0)
                        {
                            bk_display_blend_config(DISPLAY_BLEND_TIME, false, NULL);
                        }
                        else if (os_strcmp(argv[4], "ver") == 0)
                        {
                            bk_display_blend_config(DISPLAY_BLEND_VERSION, false, NULL);
                        }
                        else if (os_strcmp(argv[4], "data") == 0)
                        {
                            bk_display_blend_config(DISPLAY_BLEND_DATA, false, NULL);
                        }
                        else
                        {
                            //TODO
                        }
                    }
                }
                else
                {
                    LOGI("cmd not support \r\n");
                }
            }
            if (os_strcmp(argv[2], "status") == 0)
            {
                //TODO
                ret = BK_OK;
            }
        }

        if (os_strcmp(argv[1], "pipeline") == 0)
        {
            if (os_strcmp(argv[2], "dualcam_top_bottom") == 0)
            {
                uint8_t port = os_strtoul(argv[3], NULL, 10) & 0xFF;
                uint8_t camera_another = 0;
                if (port == UVC_PORT_UNKNOW || port >= UVC_PORT_3)
                {
                    ret = kParamErr;
                    goto output;
                }
                if (port == UVC_PORT_1)
                {
                    camera_another = UVC_PORT_2;
                }
                else
                {
                    camera_another = UVC_PORT_1;
                }
                dualcam_disp_config_t dualcam_disp;
                dualcam_disp.cam_config[0].port = port;
                dualcam_disp.cam_config[0].camera_position = CAMERA_TOP;
                dualcam_disp.cam_config[0].camera_en = 1;

                dualcam_disp.cam_config[1].port = camera_another;
                dualcam_disp.cam_config[1].camera_position = CAMERA_BOTTOM;
                dualcam_disp.cam_config[1].camera_en = 1;

                dualcam_disp.disp_mode = DUAL_CAM_TOP_BOTTOM_DISP;
                ret = media_app_pipline_multicam_display_config(&dualcam_disp);
            }

            if (os_strcmp(argv[2], "dualcam_full") == 0)
            {
                uint8_t port = os_strtoul(argv[3], NULL, 10) & 0xFF;
                uint8_t camera_another = 0;
                if (port == UVC_PORT_UNKNOW || port >= UVC_PORT_3)
                {
                    ret = kParamErr;
                    goto output;
                }

                if (port == UVC_PORT_1)
                {
                    camera_another = UVC_PORT_2;
                }
                else
                {
                    camera_another = UVC_PORT_1;
                }
                dualcam_disp_config_t dualcam_disp = {0};
                dualcam_disp.disp_mode = SINGLE_CAM_DISP;
                dualcam_disp.cam_config[camera_another].camera_en = 0;
                dualcam_disp.cam_config[port - 1].camera_en = 1;
                dualcam_disp.cam_config[port - 1].port = port;
                dualcam_disp.cam_config[port - 1].camera_position = CAMERA_MAIN_FULL;
                ret = media_app_pipline_multicam_display_config(&dualcam_disp);
            }
            if (os_strcmp(argv[2], "dualcam_pip") == 0)
            {
                uint8_t port = os_strtoul(argv[3], NULL, 10) & 0xFF;
                uint8_t camera_another = 0;
                if (port == UVC_PORT_UNKNOW || port >= UVC_PORT_3)
                {
                    ret = kParamErr;
                    goto output;
                }
                if (port == UVC_PORT_1)
                {
                    camera_another = UVC_PORT_2;
                }
                else
                {
                    camera_another = UVC_PORT_1;
                }
                dualcam_disp_config_t dualcam_disp;
                dualcam_disp.cam_config[port - 1].port = port;
                dualcam_disp.cam_config[port - 1].camera_position = CAMERA_MAIN_FULL;
                dualcam_disp.cam_config[port - 1].camera_en = 1;

                dualcam_disp.cam_config[camera_another - 1].port = camera_another;
                dualcam_disp.cam_config[camera_another - 1].camera_position = CAMERA_SUB_INSERT;
                dualcam_disp.cam_config[camera_another - 1].camera_en = 1;

                dualcam_disp.disp_mode = DUAL_CAM_PIP_DISP;
                ret = media_app_pipline_multicam_display_config(&dualcam_disp);
            }

            if (os_strcmp(argv[2], "lcd_open") == 0)
            {
                bk_lcd_config_t config;
                char *name = "st7792";
                name = GET_NAME(name);
                config.id = bk_display_get_id_by_name(name);
                pipeline_codec_cfg_t cfg = {
                    .rotate = ROTATE_NONE,
                    .output_fmt = PIXEL_FMT_RGB565_LE,
                };

                if (CMD_CONTAIN("rotate"))
                {

                    if (CMD_CONTAIN("sw"))
                    {
                        cfg.output_fmt = PIXEL_FMT_RGB888;
                    }
                    else
                    {
                        cfg.output_fmt = PIXEL_FMT_RGB565_LE;
                    }
                    cfg.rotate = GET_ROTATE();
                }

                dualcam_disp_config_t dualcam_disp = {0};
#if CONFIG_SUPPORTED_IMAGE_MAX_720P
                dualcam_disp.disp_mode = SINGLE_720P_DISP;
#else
                dualcam_disp.disp_mode = SINGLE_CAM_DISP;
                dualcam_disp.cam_config[1].camera_en = 0;
                dualcam_disp.cam_config[0].camera_en = 1;
                dualcam_disp.cam_config[0].port = UVC_PORT_1;
                dualcam_disp.cam_config[0].camera_position = CAMERA_MAIN_FULL;
#endif
                ret = bk_display_open(&config);

                if (ret != BK_OK)
                {
                    LOGE("display open failed\n");
                }

                ret = bk_img_pipeline_display_open(&cfg);

                if (ret != BK_OK)
                {
                    LOGE("pipeline dec open failed\n");
                }


                ret = media_app_pipline_multicam_display_config(&dualcam_disp);
            }

            if (os_strcmp(argv[2], "lcd_close") == 0)
            {
                ret = bk_img_pipeline_display_close();

                if (ret != BK_OK)
                {
                    LOGE("pipeline dec close failed\n");
                }

                ret = bk_display_close();

                if (ret != BK_OK)
                {
                    LOGE("display close failed\n");
                }
            }

            if (os_strcmp(argv[2], "h264_open") == 0)
            {
                pipeline_h264_cfg_t cfg = {
                    .rotate = ROTATE_NONE,
                };
                ret = bk_img_pipeline_h264_enable(&cfg);
            }

            if (os_strcmp(argv[2], "h264_close") == 0)
            {
                ret = bk_img_pipeline_h264_disable();
            }

            if (os_strcmp(argv[2], "dump") == 0)
            {
                ret = media_app_pipeline_dump();
            }
        }

        if (os_strcmp(argv[1], "h264") == 0)
        {
            if (os_strcmp(argv[2], "get_config") == 0)
            {
                h264_base_config_t config;
                ret = bk_img_h264_compress_ratio_get(&config);
                if (ret == BK_OK)
                {
                    LOGI("h264_encode_state:%d\r\n", config.h264_state);
                    LOGI("p_frame_cnt      :%d\r\n", config.p_frame_cnt);
                    LOGI("profile_id       :%d\r\n", config.profile_id);
                    LOGI("qp               :%d\r\n", config.qp);
                    LOGI("num_imb_bits     :%d\r\n", config.num_imb_bits);
                    LOGI("num_pmb_bits     :%d\r\n", config.num_pmb_bits);
                    LOGI("width            :%d\r\n", config.width);
                    LOGI("height           :%d\r\n", config.height);
                }
            }

            if (os_strcmp(argv[2], "reset") == 0)
            {
                ret = bk_img_pipeline_h264_idr_reset();
            }
        }

        if (os_strcmp(argv[1], "fb") == 0)
        {
            static frame_buffer_t *new_frame = NULL;

            if (os_strcmp(argv[2], "init") == 0)
            {
                ret = media_app_frame_buffer_jpeg_init();
            }

            if (os_strcmp(argv[2], "malloc") == 0)
            {
                new_frame = media_app_frame_buffer_jpeg_malloc();
                ret = BK_OK;
            }

            if (os_strcmp(argv[2], "push") == 0)
            {
                ret = media_app_frame_buffer_jpeg_push(new_frame);
            }

            if (os_strcmp(argv[2], "clear") == 0)
            {
                ret = media_app_frame_buffer_jpeg_free(new_frame);
            }
        }
    }

output:

    if (ret == -2)
    {
        LOGE("%s unknow cmd\n", __func__);
    }

    if (ret == kParamErr)
    {
        LOGE("%s param error cmd\n", __func__);
    }

    if (ret != BK_OK)
    {
        msg = CLI_CMD_RSP_ERROR;
    }
    else
    {
        msg = CLI_CMD_RSP_SUCCEED;
    }

    LOGI("%s ---complete\n", __func__);

    os_memcpy(pcWriteBuffer, msg, os_strlen(msg));
}
#endif

static const struct cli_command s_avdk_commands[] =
{
#if (defined(CONFIG_WIFI_TRANSFER))
    {"read", "...", cli_avdk_doorbell_transfer_cmd},
#endif
    {"dvp", "...", cli_avdk_doorbell_dvp_cmd},
    {"uvc", "...", cli_avdk_doorbell_uvc_cmd},
    {"lcd", "...", cli_avdk_doorbell_lcd_cmd},
    {"pipeline", "...", cli_avdk_doorbell_pipeline_cmd},
    {"h264", "get|set", cli_avdk_doorbell_h264_cmd},
    {"jpeg", "get|set", cli_avdk_doorbell_jpeg_cmd},
#if (CONFIG_MEDIA_MAJOR)
    {"media", "media...", media_cli_test_cmd},
#endif
};

#define AMP_TEST_CMD_CNT  (sizeof(s_avdk_commands) / sizeof(struct cli_command))

#endif

void doorbell_cli_init(void)
{
#if (defined(CONFIG_SYS_CPU0))
    cli_register_commands(s_avdk_commands, AMP_TEST_CMD_CNT);
#endif
}
