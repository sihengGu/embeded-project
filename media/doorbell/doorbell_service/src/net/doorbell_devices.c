#include <common/bk_include.h>
#include "cli.h"
#include <os/mem.h>
#include <os/str.h>
#include <os/os.h>
#include <driver/int.h>
#include <common/bk_err.h>
#include <getopt.h>

#include <components/bk_voice_service.h>
#include <components/bk_voice_service_types.h>
#include <components/bk_voice_read_service.h>
#include <components/bk_voice_read_service_types.h>

#include <components/bk_uvc_camera.h>
#include <components/bk_dvp_camera_types.h>
#include <components/bk_image_service.h>
#include <components/bk_lcd.h>

#include "doorbell_comm.h"
#include "doorbell_transmission.h"
#include "doorbell_cmd.h"
#include "doorbell_devices.h"
#include "doorbell_cs2_service.h"
#include <components/wifi_transfer.h>

#include <components/bk_camera_service.h>
#include <components/bk_display_service.h>
#include <components/bk_image_service.h>

#include <driver/pwr_clk.h>

#include "cli.h"

#define TAG "db-device"

#define LOGI(...) BK_LOGW(TAG, ##__VA_ARGS__)
#define LOGW(...) BK_LOGW(TAG, ##__VA_ARGS__)
#define LOGE(...) BK_LOGE(TAG, ##__VA_ARGS__)
#define LOGD(...) BK_LOGD(TAG, ##__VA_ARGS__)

#define DB_SAMPLE_RARE_8K (8000)
#define DB_SAMPLE_RARE_16K (16000)

//#define DEBUG_CMD_TIME

#ifdef DEBUG_CMD_TIME
#define CAMERA_TURN_ON_START()              GPIO_UP(2)
#define CAMERA_TURN_ON_END()                GPIO_DOWN(2)

#define CAMERA_UVC_OPEN_START()             GPIO_UP(3)
#define CAMERA_UVC_OPEN_END()               GPIO_DOWN(3)

#define CAMERA_DVP_OPEN_START()             GPIO_UP(3)
#define CAMERA_DVP_OPEN_END()               GPIO_DOWN(3)

#define CAMERA_TRS_OPEN_START()             GPIO_UP(4)
#define CAMERA_TRS_OPEN_END()               GPIO_DOWN(4)
#else
#define CAMERA_TURN_ON_START()
#define CAMERA_TURN_ON_END()

#define CAMERA_UVC_OPEN_START()
#define CAMERA_UVC_OPEN_END()

#define CAMERA_DVP_OPEN_START()
#define CAMERA_DVP_OPEN_END()

#define CAMERA_TRS_OPEN_START()
#define CAMERA_TRS_OPEN_END()
#endif

#define CAMERA_DEVICES_REPORT (BK_FALSE)//(BK_TRUE)

typedef enum
{
    LCD_STATUS_CLOSE,
    LCD_STATUS_OPEN,
    LCD_STATUS_UNKNOWN,
} lcd_status_t;

extern const dvp_sensor_config_t **get_sensor_config_devices_list(void);
extern int get_sensor_config_devices_num(void);

extern const doorbell_service_interface_t *doorbell_current_service;


#define DEVICE_RESPONSE_SIZE (DOORBELL_NETWORK_MAX_SIZE - sizeof(db_evt_head_t))

#define UVC_DEVICE_ID (0xFDF6)


typedef struct
{
    uvc_stream_type_t stream_type;
    uint8_t pipeline_enable : 1;
    uint8_t audio_enable : 1;
    uint8_t camera_id0_en : 1;
    uint8_t camera_id1_en : 1;
    camera_type_t camera_type;
    uint16_t output_img_format;
    uint16_t receive_img_format;
    uvc_port_id_t port;
    uint16_t lcd_id;
    uint16_t video_transfer;
    media_transfer_cb_t *camera_transfer_cb;
    const media_transfer_cb_t *audio_transfer_cb;
    voice_handle_t voice_handle;
    voice_read_handle_t voice_read_handle;
} db_device_info_t;

db_device_info_t *db_device_info = NULL;


int doorbell_get_ppis(char *ppi, int capability, int size)
{
    int ret = 0;
    strcat(ppi, "[");

    if (capability & PPI_CAP_320X240)
    {
        strcat(ppi, " \"320X240\",");
    }

    if (capability & PPI_CAP_320X480)
    {
        strcat(ppi, " \"320X480\",");
    }

    if (capability & PPI_CAP_480X272)
    {
        strcat(ppi, " \"480X272\",");
    }

    if (capability & PPI_CAP_480X320)
    {
        strcat(ppi, " \"480X320\",");
    }

    if (capability & PPI_CAP_640X480)
    {
        strcat(ppi, " \"640X480\",");
    }

    if (capability & PPI_CAP_480X800)
    {
        strcat(ppi, " \"480X800\",");
    }

    if (capability & PPI_CAP_800X480)
    {
        strcat(ppi, " \"800X480\",");
    }

    if (capability & PPI_CAP_800X600)
    {
        strcat(ppi, " \"800X600\",");
    }

    if (capability & PPI_CAP_864X480)
    {
        strcat(ppi, " \"864X480\",");
    }

    if (capability & PPI_CAP_1024X600)
    {
        strcat(ppi, " \"1024X600\",");
    }

    if (capability & PPI_CAP_1280X720)
    {
        strcat(ppi, " \"1280X720\",");
    }

    if (capability & PPI_CAP_1600X1200)
    {
        strcat(ppi, " \"1600X1200\",");
    }

    if (capability & PPI_CAP_480X480)
    {
        strcat(ppi, " \"480X480\",");
    }

    if (capability & PPI_CAP_720X288)
    {
        strcat(ppi, " \"720X288\",");
    }

    if (capability & PPI_CAP_720X576)
    {
        strcat(ppi, " \"720X576\",");
    }

    if (capability & PPI_CAP_480X854)
    {
        strcat(ppi, " \"480X854\",");
    }

    ret = strlen(ppi);

    ppi[ret - 1] = ']';

    return ret;
}


int doorbell_get_supported_camera_devices(int opcode, db_channel_t *channel, doorbell_transmission_send_t cb)
{
    db_evt_head_t *evt = os_malloc(sizeof(db_evt_head_t) + DEVICE_RESPONSE_SIZE);
    char *p = (char *)(evt + 1);

    evt->opcode = opcode;
    evt->status = EVT_STATUS_OK;
    evt->flags = EVT_FLAGS_CONTINUE;

#if (CAMERA_DEVICES_REPORT == BK_TRUE)

    LOGI("DBCMD_GET_CAMERA_SUPPORTED_DEVICES\n");

    int ret = 0;
    const dvp_sensor_config_t **sensors = get_sensor_config_devices_list();
    uint32_t i, size = get_sensor_config_devices_num();


    for (i = 0; i < size; i++)
    {
        char ppi[500] = {0};

        ret = doorbell_get_ppis(ppi, sensors[i]->ppi_cap, sizeof(ppi));

        if (ret >= sizeof(ppi))
        {
            LOGE("doorbell_camera_get_ppis overflow\n");
        }

        os_memset(p, 0, DEVICE_RESPONSE_SIZE);

        LOGD("sensor: %s, ppi: %uX%u\n", sensors[i]->name,
             ppi_to_pixel_x(sensors[i]->def_ppi),
             ppi_to_pixel_y(sensors[i]->def_ppi));
        sprintf(p, "{\"name\": \"%s\", \"id\": \"%d\", \"type\": \"DVP\", \"ppi\": %s}",
                sensors[i]->name,
                sensors[i]->id,
                ppi);

        LOGI("dump: %s\n", p);

        evt->length = CHECK_ENDIAN_UINT16(strlen(p));
        doorbell_transmission_pack_send(channel, (uint8_t *)evt, sizeof(db_evt_head_t) + evt->length, cb);
    }

#else
    os_memset(p, 0, DEVICE_RESPONSE_SIZE);

    sprintf(p, "{\"name\": \"%s\", \"id\": \"%d\", \"type\": \"DVP\", \"ppi\":[\"%uX%u\"]}",
            "DVP",
            1,
            ppi_to_pixel_x(0),
            ppi_to_pixel_y(0));
    evt->length = CHECK_ENDIAN_UINT16(strlen(p));
    doorbell_transmission_pack_send(channel, (uint8_t *)evt, sizeof(db_evt_head_t) + evt->length, cb);


#endif
    os_memset(p, 0, DEVICE_RESPONSE_SIZE);

    sprintf(p, "{\"name\": \"%s\", \"id\": \"%d\", \"type\": \"UVC\", \"ppi\":[\"%uX%u\"]}",
            "UVC",
            UVC_DEVICE_ID,
            ppi_to_pixel_x(0),
            ppi_to_pixel_y(0));
    evt->length = CHECK_ENDIAN_UINT16(strlen(p));
    evt->flags = EVT_FLAGS_COMPLETE;
    doorbell_transmission_pack_send(channel, (uint8_t *)evt, sizeof(db_evt_head_t) + evt->length, cb);

    os_free(evt);

    return 0;
}

int doorbell_get_supported_lcd_devices(int opcode, db_channel_t *channel, doorbell_transmission_send_t cb)
{
    const bk_lcd_panel_t **device = bk_display_get_panels_list();
    uint32_t i, size;
    size = bk_display_get_panels_num();
    db_evt_head_t *evt = os_malloc(sizeof(db_evt_head_t) + DEVICE_RESPONSE_SIZE);
    char *p = (char *)(evt + 1);

    evt->opcode = opcode;
    evt->status = EVT_STATUS_OK;
    evt->flags = EVT_FLAGS_CONTINUE;

    LOGI("DBCMD_GET_LCD_SUPPORTED_DEVICES\n");

    if ((uint32_t)device != kGeneralErr && device != NULL)
    {
        for (i = 0; i < size; i++)
        {
            os_memset(p, 0, DEVICE_RESPONSE_SIZE);

            LOGD("lcd: %s, ppi: %uX%u\n", device[i]->name,
                 device[i]->width,
                 device[i]->height);
            sprintf(p, "{\"name\": \"%s\", \"id\": \"%d\", \"type\": \"%s\", \"ppi\":\"%uX%u\"}",
                    device[i]->name,
                    device[i]->id,
                    device[i]->type == LCD_TYPE_RGB565 ? "rgb" : "mcu",
                    device[i]->width,
                    device[i]->height);

            LOGI("dump: %s\n", p);

            evt->length = CHECK_ENDIAN_UINT16(strlen(p));

            if (i == size - 1)
            {
                evt->flags = EVT_FLAGS_COMPLETE;
            }

            doorbell_transmission_pack_send(channel, (uint8_t *)evt, sizeof(db_evt_head_t) + evt->length, cb);
        }
    }

    os_free(evt);

    return 0;
}

int doorbell_get_lcd_status(int opcode, db_channel_t *channel, doorbell_transmission_send_t cb)
{
    uint32_t lcd_status = bk_display_get_state();
    db_evt_head_t *evt = os_malloc(sizeof(db_evt_head_t) + DEVICE_RESPONSE_SIZE);
    char *p = (char *)(evt + 1);

    evt->opcode = opcode;
    evt->status = EVT_STATUS_OK;
    evt->flags = EVT_FLAGS_CONTINUE;

    LOGD("DBCMD_GET_LCD_STATUS\n");
    os_memset(p, 0, DEVICE_RESPONSE_SIZE);

    if (lcd_status != LCD_STATUS_CLOSE && lcd_status != LCD_STATUS_OPEN)
    {
        lcd_status = LCD_STATUS_UNKNOWN;
    }
    sprintf(p, "{\"status\": \"%u\"}", lcd_status);
    LOGI("dump: %s\n", p);
    evt->length = CHECK_ENDIAN_UINT16(strlen(p));

    evt->flags = EVT_FLAGS_COMPLETE;

    doorbell_transmission_pack_send(channel, (uint8_t *)evt, sizeof(db_evt_head_t) + evt->length, cb);

    os_free(evt);

    return 0;
}

int doorbell_devices_set_camera_transfer_callback(void *cb)
{
    if (db_device_info == NULL)
    {
        LOGE("db_device_info null");
        return  BK_FAIL;
    }

    db_device_info->camera_transfer_cb = (media_transfer_cb_t *)cb;

    return BK_OK;
}

int doorbell_devices_set_audio_transfer_callback(const void *cb)
{
    if (db_device_info == NULL)
    {
        LOGE("db_device_info null");
        return  BK_FAIL;
    }

    db_device_info->audio_transfer_cb = (const media_transfer_cb_t *)cb;

    return BK_OK;
}

int doorbell_camera_turn_on(camera_parameters_t *parameters)
{
    CAMERA_TURN_ON_START();

    bk_err_t ret = BK_FAIL;

    LOGI("%s, camera_type: %d, %dX%d, rec_format: %d, Protocol: %d, camera_id %d, camera_out_format %d\n", __func__,
         parameters->id, parameters->width, parameters->height,
         parameters->format, parameters->protocol, parameters->camera_id, parameters->camera_out_format);

    if (parameters->stream)
    {
        db_device_info->stream_type = UVC_DOUBLE_STREAM;
        LOGI("the second stream resolution %dX%d \n", parameters->second_width, parameters->second_height);
    }
    else
    {
        db_device_info->stream_type = UVC_SINGLE_STREAM;
    }

    if (parameters->camera_id == CAMERA_ID0)
    {
        if (db_device_info->camera_id0_en == 1)
        {
            LOGI("%s, camera_id %d already open\n", __func__, parameters->camera_id);
            return EVT_STATUS_ALREADY;
        }
    }
    else if (parameters->camera_id == CAMERA_ID1)
    {
        if (db_device_info->camera_id1_en == 1)
        {
            LOGI("%s, camera_id %d already open\n", __func__, parameters->camera_id);
            return EVT_STATUS_ALREADY;
        }
    }
    else
    {
        LOGE("%s camera id 3 open not adapt\n", __func__);
        return EVT_STATUS_ERROR;
    }

    if (parameters->id == UVC_DEVICE_ID)
    {
        db_device_info->camera_type = UVC_CAMERA;
    }
    else
    {
        db_device_info->camera_type = DVP_CAMERA;
    }

    switch (parameters->format)
    {
        case 0:
            db_device_info->receive_img_format = IMAGE_MJPEG;
            break;
        case 1:
            db_device_info->receive_img_format = IMAGE_H264;
            break;
        case 2:
            db_device_info->receive_img_format = IMAGE_H265;
            break;
        default:
            break;
    }


#ifdef CONFIG_MEDIA_PIPELINE_APP
    if (db_device_info->camera_type != DVP_CAMERA && !parameters->stream)
    {
        db_device_info->pipeline_enable = true;
    }
#endif


#if 0
    if (parameters->camera_out_format == 0)
#else
    if (db_device_info->receive_img_format == IMAGE_MJPEG && parameters->camera_out_format == 0)
#endif
    {
        db_device_info->output_img_format = IMAGE_MJPEG;
        if (db_device_info->pipeline_enable)
        {
            db_device_info->output_img_format |= IMAGE_H264;
        }
    }
    else if (db_device_info->receive_img_format == IMAGE_H264 && parameters->camera_out_format == 0)
    {
        db_device_info->output_img_format = IMAGE_H264;
    }
    else if (parameters->camera_out_format != 0)
    {
        db_device_info->output_img_format = db_device_info->receive_img_format; // IMAGE_H264;
        db_device_info->pipeline_enable = false;
    }

    LOGI("%s, %d, %d\n", __func__, db_device_info->output_img_format, db_device_info->receive_img_format);

    if (db_device_info->camera_type == DVP_CAMERA)
    {
#if ((CONFIG_DVP_CAMERA && CONFIG_SOC_SMP) || !CONFIG_SOC_SMP)
        bk_pm_module_vote_boot_cp1_ctrl(PM_BOOT_CP1_MODULE_NAME_USER, PM_POWER_MODULE_STATE_ON);

        const dvp_sensor_config_t *sensor = bk_dvp_srvc_detect();

        if (sensor == NULL)
        {
            LOGE("%s sensor not found\n", __func__);
        }
        else
        {
            CAMERA_DVP_OPEN_START();
            bk_dvp_config_t dvp_config;
            dvp_config.width = parameters->width;
            dvp_config.height = parameters->height;
            dvp_config.fps = FPS30;
            dvp_config.id = sensor->id;
            if (db_device_info->output_img_format == IMAGE_MJPEG)
            {
                dvp_config.img_fomat = IMAGE_YUV | IMAGE_MJPEG;
            }
            else
            {
                dvp_config.img_fomat = IMAGE_YUV | IMAGE_H264;
            }

            ret = bk_dvp_srvc_open(&dvp_config);

            CAMERA_DVP_OPEN_END();
        }

        if (ret == BK_OK
            && LCD_STATE_ENABLED == bk_display_get_state()
            && !bk_img_is_camera_display_reading())
        {
            bk_img_read_camera_display_start(IMG_CODEC_FRAME);
        }

        bk_pm_module_vote_boot_cp1_ctrl(PM_BOOT_CP1_MODULE_NAME_USER, PM_POWER_MODULE_STATE_OFF);
#else
        goto out;
#endif
    }
    else
    {
        CAMERA_UVC_OPEN_START();
        uvc_config_t uvc_config = MEDIA_UVC_DEFAULT_CONFIG();

        uvc_config.width  = parameters->width;
        uvc_config.height = parameters->height;
        uvc_config.img_format |= db_device_info->output_img_format;
        uvc_config.port = parameters->camera_id + 1;

        ret = bk_camera_uvc_power_on(NULL);
        if (ret != BK_OK)
        {
            LOGE("uvc power on failed\r\n");
            goto out;
        }

        ret = bk_camera_uvc_open(&uvc_config);

        if (ret != BK_OK)
        {
            LOGE("%s failed\n", __func__);
            bk_camera_uvc_power_off();
            goto out;
        }

#if (CONFIG_STANDARD_DUALSTREAM)

        if (parameters->stream)
        {
            uvc_config_t uvc_h26x_config = MEDIA_UVC_H26X_DEFAULT_CONFIG();
            uvc_h26x_config.type   = UVC_DOUBLE_STREAM;
            uvc_h26x_config.width  = parameters->second_width;
            uvc_h26x_config.height = parameters->second_height;
            uvc_h26x_config.port   = parameters->camera_id + 1;
            uvc_h26x_config.img_format = db_device_info->output_img_format;

            ret = bk_camera_uvc_h26x_power_on(NULL);
            if (ret != BK_OK)
            {
                LOGE("uvc h26x power on failed\r\n");
                goto out;
            }

            ret = bk_camera_uvc_h26x_open(&uvc_h26x_config);
            if (ret != BK_OK)
            {
                LOGE("%s, %d failed\n", __func__, __LINE__);
                bk_camera_uvc_h26x_close(uvc_h26x_config.port);
                bk_camera_uvc_h26x_power_off();
                goto out;
            }
        }
#endif

        CAMERA_UVC_OPEN_END();
    }

    if (db_device_info->pipeline_enable)
    {
#if (!(CONFIG_AIWA_SEPARATE_H264))

        uint8_t rot_angle = 0;

        switch (parameters->rotate)
        {
            case 90:
                rot_angle = ROTATE_90;
                break;
            case 180:
                rot_angle = ROTATE_180;
                break;
            case 270:
                rot_angle = ROTATE_270;
                break;
            case 0:
                rot_angle = ROTATE_NONE;
                break;
            default:
                rot_angle = ROTATE_90;
                break;
        }

        pipeline_h264_cfg_t cfg =
        {
            .rotate = rot_angle,
        };

        ret = bk_img_pipeline_h264_enable(&cfg);

        if (ret != BK_OK)
        {
            LOGE("%s h264_pipeline_open failed\n", __func__);
            goto out;
        }

        if (bk_camera_get_enabled_devices_num() > 0
            && !bk_img_is_camera_display_reading())
        {
            bk_img_read_camera_display_start(IMG_CODEC_PIPELINE);
        }

#endif // !CONFIG_AIWA_SEPARATE_H264
    }

    if (parameters->camera_id == CAMERA_ID0)
    {
        db_device_info->camera_id0_en = 1;
        LOGD("%s %d camera id %d open\n", __func__, __LINE__, parameters->camera_id);
    }
    else if (parameters->camera_id == CAMERA_ID1)
    {
        db_device_info->camera_id1_en = 1;
        LOGD("%s %d camera id %d open\n", __func__, __LINE__, parameters->camera_id);
    }
    else
    {
        LOGE("%s camera id 3 not adapt\n", __func__);
    }

out:
    CAMERA_TURN_ON_END();

    return ret;
}

int doorbell_camera_turn_off(uint16_t camera_id)
{
    LOGI("%s, camera_id: %d type:%d\r\n", __func__, camera_id, db_device_info->camera_type);

    if (camera_id >= CAMERA_ID_MAX)
    {
        camera_id = CAMERA_ID0;
    }

    if (camera_id == CAMERA_ID0)
    {
        if (db_device_info->camera_id0_en == 0)
        {
            LOGI("%s, camera_id %d already close\n", __func__, camera_id);
            return EVT_STATUS_ALREADY;
        }
        db_device_info->camera_id0_en = 0;
    }
    else if (camera_id == CAMERA_ID1)
    {
        if (db_device_info->camera_id1_en == 0)
        {
            LOGI("%s, camera_id %d already close\n", __func__, camera_id);
            return EVT_STATUS_ALREADY;
        }
        db_device_info->camera_id1_en = 0;
    }
    else
    {
        LOGE("%s camera id 3 not adapt\n", __func__);
        return EVT_STATUS_ERROR;
    }

    if ((!db_device_info->camera_id0_en) && (!db_device_info->camera_id1_en))
    {
        if (db_device_info->pipeline_enable)
        {
            bk_img_pipeline_h264_disable();
        }
        doorbell_video_transfer_turn_off();
        LOGI("%s %d all camera close, h264 close, wifi transfer close\n", __func__, __LINE__);
    }

    if (db_device_info->camera_type == UVC_CAMERA)
    {
        bk_camera_uvc_close(camera_id + 1);
        bk_camera_uvc_power_off();

        if (bk_img_is_camera_display_reading())
        {
            bk_img_read_camera_display_stop();
        }
    }
    else
    {
#if ((CONFIG_DVP_CAMERA && CONFIG_SOC_SMP) || !CONFIG_SOC_SMP)

        bk_dvp_srvc_close();

        if (bk_img_is_camera_display_reading())
        {
            bk_img_read_camera_display_stop();
        }
#else
        return EVT_STATUS_ERROR;
#endif
    }

    return EVT_STATUS_OK;
}

int doorbell_video_transfer_turn_on(void)
{
    CAMERA_TRS_OPEN_START();
    int ret = BK_FAIL;

    LOGI("%s, %d\n", __func__, __LINE__);

    if (db_device_info->video_transfer != 0)
    {
        LOGI("%s, id: %d already open\n", __func__, db_device_info->video_transfer);
        ret = EVT_STATUS_ALREADY;
        goto out;
    }

    if (db_device_info->camera_transfer_cb)
    {
#ifdef CONFIG_WIFI_TRANSFER
        ret = bk_wifi_transfer_frame_open(db_device_info->stream_type, db_device_info->camera_transfer_cb, db_device_info->receive_img_format);
#endif
    }
    else
    {
        LOGE("media_transfer_cb: NULL\n");
    }

    db_device_info->video_transfer = 1;

out:

    CAMERA_TRS_OPEN_END();

    return ret;
}

int doorbell_video_transfer_turn_off(void)
{
    int ret = -1;

    if (db_device_info->video_transfer == 0)
    {
        LOGI("%s, id: %d already close\n", __func__, db_device_info->video_transfer);
        return EVT_STATUS_ALREADY;
    }

#ifdef CONFIG_WIFI_TRANSFER
    ret = bk_wifi_transfer_frame_close();
#endif

    db_device_info->video_transfer = 0;

#ifdef CONFIG_INTEGRATION_DOORBELL_CS2
    doorbell_cs2_img_timer_deinit();
#endif

    return ret;
}

int doorbell_display_turn_on(uint16_t id, uint16_t rotate, uint16_t fmt)
{
    LOGI("%s, id: %d, rotate: %d fmt: %d\n", __func__, id, rotate, fmt);

    bk_err_t ret = BK_FAIL;
    pipeline_codec_cfg_t cfg;

    if (db_device_info->lcd_id != 0)
    {
        LOGI("%s, id: %d already open\n", __func__, id);
        return EVT_STATUS_ALREADY;
    }
    const bk_lcd_panel_t *device = bk_display_get_pannel_by_id(id);
    if ((uint32_t)device == BK_FAIL || device == NULL)
    {
        LOGI("%s, could not find device id: %d\n", __func__, id);
        return EVT_STATUS_ERROR;
    }

    bk_lcd_config_t config = {0};
    config.id = bk_display_get_id_by_name(device->name);

#ifdef CONFIG_MEDIA_PIPELINE_APP
    if (db_device_info->camera_type != DVP_CAMERA)
    {
        db_device_info->pipeline_enable = true;
    }
#endif

    if (db_device_info->pipeline_enable)
    {
        if (fmt == 0)
        {
            cfg.output_fmt = PIXEL_FMT_RGB565_LE;
        }
        else if (fmt == 1)
        {
            cfg.output_fmt = PIXEL_FMT_RGB888;
        }
        else
        {
            cfg.output_fmt = PIXEL_FMT_RGB565_LE;
        }

        switch (rotate)
        {
            case 90:
                cfg.rotate = ROTATE_90;
                break;
            case 180:
                cfg.rotate = ROTATE_180;
                break;
            case 270:
                cfg.rotate = ROTATE_270;
                break;
            case 0:
            default:
                cfg.rotate = ROTATE_NONE;
                break;
        }

        ret = bk_display_open(&config);

        if (ret != BK_OK)
        {
            LOGE("display open failed\n");
            return EVT_STATUS_ERROR;
        }

        ret = bk_img_pipeline_display_open(&cfg);

        if (ret != BK_OK)
        {
            LOGE("pipeline dec open failed\n");
            return EVT_STATUS_ERROR;
        }

        if (bk_camera_get_enabled_devices_num() > 0
            && !bk_img_is_camera_display_reading())
        {
            bk_img_read_camera_display_start(IMG_CODEC_PIPELINE);
        }

#if (!CONFIG_DUALCAMERA_SCALE_ROTATE_DISPLAY)
        //dualcam_disp_config_t dualcam_disp = {0};
#if CONFIG_SUPPORTED_IMAGE_MAX_720P
        //dualcam_disp.disp_mode = SINGLE_720P_DISP;
#else
        //dualcam_disp.disp_mode = SINGLE_CAM_DISP;
        //dualcam_disp.cam_config[1].camera_en = 0;
        //dualcam_disp.cam_config[0].camera_en = 1;
        //dualcam_disp.cam_config[0].port = UVC_PORT_1;
        //dualcam_disp.cam_config[0].camera_position = CAMERA_MAIN_FULL;
#endif
        //media_app_pipline_multicam_display_config(&dualcam_disp);
#endif
    }
    else
    {
        if (rotate == 90)
        {
            bk_img_rotate(ROTATE_90);
        }

        bk_display_open(&config);

        if (bk_camera_get_enabled_devices_num() > 0
            && !bk_img_is_camera_display_reading())
        {
            bk_img_read_camera_display_start(IMG_CODEC_FRAME);
        }
    }

    db_device_info->lcd_id = id;

    return 0;
}

int doorbell_display_turn_off(void)
{
    bk_err_t ret = BK_FAIL;
    LOGI("%s, id: %d\n", __func__, db_device_info->lcd_id);

    if (db_device_info->lcd_id == 0)
    {
        LOGI("%s, %d already close\n", __func__);
        return EVT_STATUS_ALREADY;
    }


    if (db_device_info->pipeline_enable)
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
    else
    {
        bk_display_close();
    }

    if (bk_img_is_camera_display_reading())
    {
        bk_img_read_camera_display_stop();
    }

    db_device_info->lcd_id = 0;

    return 0;
}

int doorbell_multicam_display_config(uint16_t disp_mode, uint16_t camera_main, uint16_t camera_sub)
{
    bk_err_t ret = BK_OK;

#if (defined(CONFIG_SOC_SMP))
    return BK_FAIL;
#else

    LOGI("%s, disp_mode: %d, camera_main:%d , camera_sub:%d", __func__, disp_mode, camera_main, camera_sub);
    if (disp_mode == 0)
        //single display
    {
        //dualcam_disp_config_t dualcam_disp = {0};
        //dualcam_disp.disp_mode = SINGLE_CAM_DISP;
        //dualcam_disp.cam_config[camera_sub].camera_en = 0;
        //dualcam_disp.cam_config[camera_main].camera_en = 1;
        //dualcam_disp.cam_config[camera_main].port = camera_main + 1;
        //dualcam_disp.cam_config[camera_main].camera_position = CAMERA_MAIN_FULL;
        //ret = media_app_pipline_multicam_display_config(&dualcam_disp);
    }
    else if (disp_mode == 1)  //dualcam top-bottom display
    {
        //dualcam_disp_config_t dualcam_disp = {0};
        //dualcam_disp.cam_config[camera_main].port = camera_main;
        //dualcam_disp.cam_config[camera_main].camera_position = CAMERA_TOP;
        //dualcam_disp.cam_config[camera_main].camera_en = 1;

        //dualcam_disp.cam_config[camera_sub].port = camera_sub + 1;
        //dualcam_disp.cam_config[camera_sub].camera_position = CAMERA_BOTTOM;
        //dualcam_disp.cam_config[camera_sub].camera_en = 1;

        //dualcam_disp.disp_mode = DUAL_CAM_TOP_BOTTOM_DISP;
        //ret = media_app_pipline_multicam_display_config(&dualcam_disp);
    }
    else if (disp_mode == 2)  //picture in picture
    {
        //dualcam_disp_config_t dualcam_disp = {0};
        //dualcam_disp.cam_config[camera_main].port = camera_main + 1;
        //dualcam_disp.cam_config[camera_main].camera_position = CAMERA_MAIN_FULL;
        //dualcam_disp.cam_config[camera_main].camera_en = 1;

        //dualcam_disp.cam_config[camera_sub].port = camera_sub + 1;
        //dualcam_disp.cam_config[camera_sub].camera_position = CAMERA_SUB_INSERT;
        //dualcam_disp.cam_config[camera_sub].camera_en = 1;

        //dualcam_disp.disp_mode = DUAL_CAM_PIP_DISP;
        //ret = media_app_pipline_multicam_display_config(&dualcam_disp);
    }
    else
    {
        LOGW("%s, ERR disp_mode: %d", __func__);
    }

#endif
    return ret;
}

int doorbell_udp_voice_send_callback(unsigned char *data, unsigned int len, void *args)
{
    if (db_device_info == NULL)
    {
        LOGE("%s, db_device_info NULL\n", __func__);
        return BK_FAIL;
    }

    if (db_device_info->audio_transfer_cb == NULL)
    {
        LOGE("%s, audio_transfer_cb NULL\n", __func__);
        return BK_FAIL;
    }

    if (len > db_device_info->audio_transfer_cb->get_tx_size())
    {
        LOGE("%s, buffer over flow %d %d\n", __func__, len, db_device_info->audio_transfer_cb->get_tx_size());
        return BK_FAIL;
    }

    uint8_t *buffer = db_device_info->audio_transfer_cb->get_tx_buf();

    if (db_device_info->audio_transfer_cb->prepare)
    {
        db_device_info->audio_transfer_cb->prepare(data, len);
    }

    return db_device_info->audio_transfer_cb->send(buffer, len);
}

int doorbell_audio_turn_off(void)
{
    if (db_device_info->audio_enable == BK_FALSE)
    {
        LOGI("%s already turn off\n", __func__);

        return BK_FAIL;
    }

    LOGI("%s entry\n", __func__);

    db_device_info->audio_enable = BK_FALSE;

    if (doorbell_current_service
        && doorbell_current_service->audio_state_changed)
    {
        doorbell_current_service->audio_state_changed(DB_TURN_OFF);
    }

    if (db_device_info->voice_read_handle)
    {
        bk_voice_read_stop(db_device_info->voice_read_handle);
    }

    if (db_device_info->voice_handle)
    {
        bk_voice_stop(db_device_info->voice_handle);
    }

    if (db_device_info->voice_read_handle)
    {
        bk_voice_read_deinit(db_device_info->voice_read_handle);
    }

    if (db_device_info->voice_handle)
    {
        bk_voice_deinit(db_device_info->voice_handle);
    }
    db_device_info->voice_read_handle = NULL;
    db_device_info->voice_handle  = NULL;

    LOGI("%s out\n", __func__);

    return BK_OK;
}

bk_err_t doorbell_audio_event_handle(vioce_evt_t event, void *param, void *args)
{
    doorbell_msg_t msg;

    switch (event)
    {
        case VOC_EVT_MIC_NOT_SUPPORT:
        case VOC_EVT_SPK_NOT_SUPPORT:
        case VOC_EVT_ERROR_UNKNOW:
        case VOC_EVT_STOP:
            LOGI("%s, -->>event: %d\n", __func__, event);
            msg.event = DBEVT_VOICE_EVENT;
            msg.param = event;
            doorbell_send_msg(&msg);
            break;

        default:
            break;
    }

    return BK_OK;
}

int doorbell_audio_turn_on(audio_parameters_t *parameters)
{
    voice_cfg_t voice_cfg = {0};

    if (db_device_info->audio_enable == BK_TRUE)
    {
        LOGI("%s already turn on\n", __func__);

        return BK_FAIL;
    }

    LOGI("%s, AEC: %d, UAC: %d, sample rate: %d, %d, fmt: %d, %d\n", __func__,
         parameters->aec, parameters->uac, parameters->rmt_recorder_sample_rate,
         parameters->rmt_player_sample_rate, parameters->rmt_recoder_fmt, parameters->rmt_player_fmt);

    uint32_t mic_sample_rate = 8000;
    uint32_t spk_sample_rate = 8000;
    switch (parameters->rmt_recorder_sample_rate)
    {
        case DB_SAMPLE_RARE_8K:
            mic_sample_rate = 8000;
            break;

        case DB_SAMPLE_RARE_16K:
            mic_sample_rate = 16000;
            break;

        default:
            mic_sample_rate = 8000;
            break;
    }

    switch (parameters->rmt_player_sample_rate)
    {
        case DB_SAMPLE_RARE_8K:
            spk_sample_rate = 8000;
            break;

        case DB_SAMPLE_RARE_16K:
            spk_sample_rate = 16000;
            break;

        default:
            spk_sample_rate = 8000;
            break;
    }


    if (parameters->uac == 1)
    {
        voice_cfg_t voice_uac_cfg = VOICE_BY_UAC_MIC_SPK_CFG_DEFAULT();
        voice_cfg = voice_uac_cfg;
        voice_cfg.mic_cfg.uac_mic_cfg.samp_rate = mic_sample_rate;
        voice_cfg.mic_cfg.uac_mic_cfg.frame_size = mic_sample_rate * 2 * 20 / 1000; //one frame size(20ms)
        voice_cfg.mic_cfg.uac_mic_cfg.out_rb_size = voice_cfg.mic_cfg.uac_mic_cfg.frame_size;

        voice_cfg.spk_cfg.uac_spk_cfg.samp_rate = spk_sample_rate;
        voice_cfg.spk_cfg.uac_spk_cfg.frame_size = spk_sample_rate * 2 * 20 / 1000; //one frame size(20ms)
    }
    else
    {
        voice_cfg_t voice_onboard_cfg = VOICE_BY_ONBOARD_MIC_SPK_CFG_DEFAULT();
        voice_cfg = voice_onboard_cfg;
        voice_cfg.mic_cfg.onboard_mic_cfg.adc_cfg.samp_rate = mic_sample_rate;
        voice_cfg.mic_cfg.onboard_mic_cfg.frame_size = mic_sample_rate * 2 * 20 / 1000; //one frame size(20ms)
        voice_cfg.mic_cfg.onboard_mic_cfg.out_rb_size = voice_cfg.mic_cfg.onboard_mic_cfg.frame_size;

        voice_cfg.spk_cfg.onboard_spk_cfg.samp_rate = spk_sample_rate;
        voice_cfg.spk_cfg.onboard_spk_cfg.frame_size = spk_sample_rate * 2 * 20 / 1000; //one frame size(20ms)
    }

    if (parameters->aec == 1)
    {
        voice_cfg.aec_en = true;
        voice_cfg.aec_cfg.aec_alg_cfg.aec_cfg.fs = mic_sample_rate;
    }
    else
    {
        voice_cfg.aec_en = false;
    }

    switch (parameters->rmt_recoder_fmt)
    {
        case CODEC_FORMAT_G711A:
        case CODEC_FORMAT_G711U:
        {
            /* g711 encoder config */
            g711_encoder_cfg_t g711_encoder_cfg = DEFAULT_G711_ENCODER_CONFIG();
            voice_cfg.enc_cfg.g711_enc_cfg = g711_encoder_cfg;
            if (parameters->rmt_recoder_fmt == CODEC_FORMAT_G711A)
            {
                voice_cfg.enc_type = AUDIO_ENC_TYPE_G711A;
                voice_cfg.enc_cfg.g711_enc_cfg.enc_mode = G711_ENC_MODE_A_LOW;
            }
            else
            {
                voice_cfg.enc_type = AUDIO_ENC_TYPE_G711U;
                voice_cfg.enc_cfg.g711_enc_cfg.enc_mode = G711_ENC_MODE_U_LOW;
            }
            voice_cfg.enc_cfg.g711_enc_cfg.buf_sz = mic_sample_rate * 2 * 20 / 1000; //one frame size(20ms)
            voice_cfg.enc_cfg.g711_enc_cfg.out_rb_size = voice_cfg.enc_cfg.g711_enc_cfg.buf_sz >> 1;
            /* config raw_read input buffer */
            voice_cfg.read_pool_size = voice_cfg.enc_cfg.g711_enc_cfg.out_rb_size;

            /* g711 decoder config */
            g711_decoder_cfg_t g711_decoder_cfg = DEFAULT_G711_DECODER_CONFIG();
            voice_cfg.dec_cfg.g711_dec_cfg = g711_decoder_cfg;
            if (parameters->rmt_recoder_fmt == CODEC_FORMAT_G711A)
            {
                voice_cfg.dec_type = AUDIO_DEC_TYPE_G711A;
                voice_cfg.dec_cfg.g711_dec_cfg.dec_mode = G711_DEC_MODE_A_LOW;
            }
            else
            {
                voice_cfg.dec_type = AUDIO_DEC_TYPE_G711U;
                voice_cfg.dec_cfg.g711_dec_cfg.dec_mode = G711_DEC_MODE_U_LOW;
            }
            voice_cfg.dec_cfg.g711_dec_cfg.out_rb_size = spk_sample_rate * 2 * 20 / 1000; //one frame size(20ms)
            voice_cfg.dec_cfg.g711_dec_cfg.buf_sz = voice_cfg.dec_cfg.g711_dec_cfg.out_rb_size >> 1;
            /* config raw_write output buffer */
            voice_cfg.write_pool_size = voice_cfg.dec_cfg.g711_dec_cfg.buf_sz;
        }
        break;

        case CODEC_FORMAT_PCM:
        {
            /* pcm encoder config */
            voice_cfg.enc_type = AUDIO_ENC_TYPE_PCM;
            voice_cfg.enc_cfg.pcm_enc_cfg = 0;      // not used
            voice_cfg.dec_type = AUDIO_DEC_TYPE_PCM;
            voice_cfg.dec_cfg.pcm_dec_cfg = 0;      //not used

            /* config raw_read input buffer and raw_write output buffer */
            voice_cfg.read_pool_size = mic_sample_rate * 2 * 20 / 1000; //one frame size(20ms)
            voice_cfg.write_pool_size = spk_sample_rate * 2 * 20 / 1000; //one frame size(20ms)
        }
        break;

        default:
        {
            LOGE("not support encoder format\n");
            goto error;
        }
        break;
    }

    voice_cfg.event_handle = doorbell_audio_event_handle;
    voice_cfg.args = NULL;
    db_device_info->voice_handle = bk_voice_init(&voice_cfg);
    if (!db_device_info->voice_handle)
    {
        LOGE("voice init fail\n");
        goto error;
    }

    voice_read_cfg_t voice_read_cfg = VOICE_READ_CFG_DEFAULT();
    voice_read_cfg.voice_handle = db_device_info->voice_handle;
    voice_read_cfg.max_read_size = mic_sample_rate * 2 * 20 / 1000; //one frame size(20ms)
    voice_read_cfg.voice_read_callback = doorbell_udp_voice_send_callback;
    voice_read_cfg.args = NULL;
    voice_read_cfg.task_stack = 1024 * 2;
    db_device_info->voice_read_handle = bk_voice_read_init(&voice_read_cfg);
    if (!db_device_info->voice_read_handle)
    {
        LOGE("voice read init fail\n");
        goto error;
    }

    if (BK_OK != bk_voice_start(db_device_info->voice_handle))
    {
        LOGE("voice start fail\n");
        goto error;
    }

    if (BK_OK != bk_voice_read_start(db_device_info->voice_read_handle))
    {
        LOGE("voice read start fail\n");
        goto error;
    }

    db_device_info->audio_enable = BK_TRUE;

    if (doorbell_current_service
        && doorbell_current_service->audio_state_changed)
    {
        doorbell_current_service->audio_state_changed(DB_TURN_ON);
    }

    return BK_OK;
error:
    if (db_device_info->voice_read_handle)
    {
        bk_voice_read_stop(db_device_info->voice_read_handle);
    }

    if (db_device_info->voice_handle)
    {
        bk_voice_stop(db_device_info->voice_handle);
    }

    if (db_device_info->voice_read_handle)
    {
        bk_voice_read_deinit(db_device_info->voice_read_handle);
    }

    if (db_device_info->voice_handle)
    {
        bk_voice_deinit(db_device_info->voice_handle);
    }
    db_device_info->voice_read_handle = NULL;
    db_device_info->voice_handle  = NULL;

    return BK_FAIL;
}

int doorbell_audio_acoustics(uint32_t index, uint32_t param)
{
    LOGI("%s, %u, %u\n", __func__, index, param);

#if 0
    bk_err_t ret = BK_FAIL;

    switch (index)
    {
        case AA_ECHO_DEPTH:
            ret = voice_srv_set_aec_para(VOICE_AEC_EC_DEPTH, param);
            break;
        case AA_MAX_AMPLITUDE:
            ret = voice_srv_set_aec_para(VOICE_AEC_TXRX_THR, param);
            break;
        case AA_MIN_AMPLITUDE:
            ret = voice_srv_set_aec_para(VOICE_AEC_TXRX_FLR, param);
            break;
        case AA_NOISE_LEVEL:
            ret = voice_srv_set_aec_para(VOICE_AEC_NS_LEVEL, param);
            break;
        case AA_NOISE_PARAM:
            ret = voice_srv_set_aec_para(VOICE_AEC_NS_PARA, param);
            break;
    }

    return ret;
#endif
    return BK_OK;
}

void doorbell_audio_data_callback(uint8_t *data, uint32_t length)
{
    bk_err_t ret = BK_OK;

    if (db_device_info->audio_enable)
    {
        ret = bk_voice_write_spk_data(db_device_info->voice_handle, (char *)data, length);

        if (ret != BK_OK)
        {
            //LOGE("write speaker data fail\n", length);
        }
    }
}

int doorbell_devices_init(void)
{
    if (db_device_info == NULL)
    {
        db_device_info = os_malloc(sizeof(db_device_info_t));
        LOGE("%s malloc db_device_info size %d", __func__,  sizeof(db_device_info_t));
    }

    if (db_device_info == NULL)
    {
        LOGE("malloc db_device_info failed");
        return  BK_FAIL;
    }

    os_memset(db_device_info, 0, sizeof(db_device_info_t));
    db_device_info->port = UVC_PORT_MAX;

    return BK_OK;
}

void doorbell_devices_deinit(void)
{
    if (db_device_info)
    {
        os_free(db_device_info);
        db_device_info = NULL;
    }
}
