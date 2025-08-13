#include <common/bk_include.h>
#include "cli.h"
#include <os/mem.h>
#include <os/str.h>
#include <os/os.h>
#include <driver/int.h>
#include <common/bk_err.h>
#include <getopt.h>
#include <driver/dma.h>
#include <components/bk_voice_service.h>
#include <components/bk_voice_service_types.h>
#include <components/bk_voice_read_service.h>
#include <components/bk_voice_read_service_types.h>
#include <components/bk_dvp_camera_types.h>
#include <components/bk_image_service.h>
#include <components/bk_display_service.h>
#include <components/bk_camera_service.h>
#include <components/bk_lcd.h>
#include "av_server_transmission.h"
#include "av_server_devices.h"
#include <components/wifi_transfer.h>
#include "cli.h"

#define TAG "db-device"

#define LOGI(...) BK_LOGW(TAG, ##__VA_ARGS__)
#define LOGW(...) BK_LOGW(TAG, ##__VA_ARGS__)
#define LOGE(...) BK_LOGE(TAG, ##__VA_ARGS__)
#define LOGD(...) BK_LOGD(TAG, ##__VA_ARGS__)

typedef struct
{
	uvc_stream_type_t stream_type;
	uint16_t camera_id;
	uint16_t lcd_id;
	uint16_t video_transfer;
	uint8_t pipeline_enable;
	uint8_t audio_enable;
	media_transfer_cb_t *camera_transfer_cb;
	const media_transfer_cb_t *audio_transfer_cb;
    voice_handle_t voice_handle;
    voice_read_handle_t voice_read_handle;
} db_device_info_t;

db_device_info_t *db_device_info = NULL;


int av_server_devices_set_camera_transfer_callback(void *cb)
{
	if (db_device_info == NULL)
	{
		LOGE("db_device_info null");
		return  BK_FAIL;
	}

	db_device_info->camera_transfer_cb = (media_transfer_cb_t *)cb;

	return BK_OK;
}

int av_server_devices_set_audio_transfer_callback(const void *cb)
{
	if (db_device_info == NULL)
	{
		LOGE("db_device_info null");
		return  BK_FAIL;
	}

	db_device_info->audio_transfer_cb = (const media_transfer_cb_t *)cb;

	return BK_OK;
}

int av_server_camera_turn_on(camera_parameters_t *parameters)
{
	bk_err_t ret = BK_FAIL;
	uvc_config_t uvc_config = {0};

	LOGI("%s, id: %d, %d X %d, format: %d, Protocol: %d\n", __func__,
		parameters->id, parameters->width, parameters->height,
		parameters->format, parameters->protocol);

	if (db_device_info->camera_id != 0)
	{
		LOGI("%s, id: %d already open\n", __func__, parameters->id);
		return BK_FAIL;
	}

	if (parameters->id != UVC_DEVICE_ID)
	{
		LOGE("%s, dvp not support, do not adapt\n", __func__);
		return ret;
	}

	if (parameters->format != 0)
	{
		LOGE("%s, dvp not support, only support transfer mjpeg, need adapt\n", __func__);
		return ret;
	}

	uvc_config.width = parameters->width;
	uvc_config.height = parameters->height;
	uvc_config.fps = FPS30;

	ret = bk_camera_uvc_power_on(NULL);
	if (ret != BK_OK)
	{
		LOGE("bk_camera_uvc_power_on(NULL) failed\r\n");
		return ret;
	}

	ret = bk_camera_uvc_open(&uvc_config);

	if (ret != BK_OK)
	{
		LOGE("%s failed\n", __func__);
		return ret;
	}

    media_camera_device_t device = {0};

    device.fmt = PIXEL_FMT_JPEG;
    device.type = UVC_CAMERA;
    device.info.width = parameters->width;
    device.info.height = parameters->height;

    ret = wifi_transfer_net_camera_open(&device);

    if (ret != BK_OK)
    {
        LOGE("%s %d failed\n", __func__,__LINE__);
        return ret;
    }

#ifdef CONFIG_MEDIA_PIPELINE_APP
    db_device_info->pipeline_enable = true;
#endif

	uint8_t rot_angle = 0;
	if (db_device_info->pipeline_enable)
	{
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
	}

	if (db_device_info->pipeline_enable)
	{
	#if (!CONFIG_AIWA_SEPARATE_H264)
        pipeline_h264_cfg_t cfg = {
            .rotate = rot_angle
        };

        ret = bk_img_pipeline_h264_enable(&cfg);

		if (ret != BK_OK)
		{
			LOGE("%s h264_pipeline_open failed\n", __func__);
			return ret;
		}
	#endif
	}

	db_device_info->camera_id = parameters->id & 0xFFFF;

	return ret;
}

int av_server_camera_turn_off(void)
{
	LOGI("%s, id: %d\r\n", __func__, db_device_info->camera_id);

	if (db_device_info->camera_id == 0)
	{
		LOGI("%s, %d already close\n", __func__);
		return BK_FAIL;
	}

	if (db_device_info->pipeline_enable)
	{
		bk_img_pipeline_h264_disable();
		LOGI("%s h264_pipeline close\n", __func__);
	}

	if (db_device_info->camera_id == UVC_DEVICE_ID)
	{
		bk_camera_uvc_close(UVC_PORT_1);
		bk_camera_uvc_power_off();
	}

	db_device_info->pipeline_enable = false;
	db_device_info->camera_id = 0;

	return 0;
}

int av_server_video_transfer_turn_on(void)
{
	int ret = -1;

	if (db_device_info->video_transfer != 0)
	{
		LOGI("%s, id: %d already open\n", __func__, db_device_info->video_transfer);
		return BK_FAIL;
	}

	if (db_device_info->camera_transfer_cb)
	{
		ret = bk_wifi_transfer_frame_open(UVC_SINGLE_STREAM, db_device_info->camera_transfer_cb, IMAGE_MJPEG);
	}
	else
	{
		LOGE("media_transfer_cb: NULL\n");
	}

	db_device_info->video_transfer = 1;

	return ret;
}

int av_server_video_transfer_turn_off(void)
{
	int ret = -1;

	if (db_device_info->video_transfer == 0)
	{
		LOGI("%s, id: %d already close\n", __func__, db_device_info->video_transfer);
		return BK_FAIL;
	}

	ret = bk_wifi_transfer_frame_close();

	db_device_info->video_transfer = 0;

	return ret;
}

int av_server_display_turn_on(uint16_t id, uint16_t rotate, uint16_t fmt)
{
	LOGI("%s, id: %d, rotate: %d fmt: %d\n", __func__, id, rotate, fmt);
	if (db_device_info->lcd_id != 0)
	{
		LOGI("%s, id: %d already open\n", __func__, id);
		return BK_FAIL;
	}
	const bk_lcd_panel_t *panel = bk_display_get_pannel_by_id(id);
	if ((uint32_t)panel == BK_FAIL || panel == NULL)
	{
		LOGI("%s, could not find panel id: %d\n", __func__, id);
		return BK_FAIL;
	}

	bk_lcd_config_t lcd_config;
	lcd_config.id = id;

#if (!CONFIG_SOC_BK7256XX)
	db_device_info->pipeline_enable = true;
	if (db_device_info->pipeline_enable)
	{
		bk_display_open(&lcd_config);
	}
	else
#endif
	{
		if (rotate == 90)
			bk_img_rotate(ROTATE_90);

		bk_display_open(&lcd_config);
	}

	db_device_info->lcd_id = id;
	return 0;
}

int av_server_display_turn_off(void)
{
	LOGI("%s, id: %d", __func__, db_device_info->lcd_id);

	if (db_device_info->lcd_id == 0)
	{
		LOGI("%s, %d already close\n", __func__);
		return BK_FAIL;
	}

#if (!CONFIG_SOC_BK7256XX)
	db_device_info->pipeline_enable = true;
	if (db_device_info->pipeline_enable)
	{
		bk_err_t ret = bk_img_pipeline_display_close();

		if (ret != BK_OK)
		{
			LOGE("pipeline dec close failed\n");
		}

		ret = bk_display_close();

		if (ret == BK_OK)
		{
			LOGI("lcd close success\n");
		}
	}
	else
#endif
	{
		media_app_lcd_close();
	}

	db_device_info->lcd_id = 0;
	return 0;
}

int av_server_udp_voice_send_callback(unsigned char *data, unsigned int len)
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

static void av_server_audio_connect_state_cb_handle(uint8_t state)
{
	os_printf("[--%s--] state: %d \n", __func__, state);
}


int av_server_audio_turn_on(audio_parameters_t *parameters)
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

int av_server_audio_turn_off(void)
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

int av_server_audio_acoustics(uint32_t index, uint32_t param)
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

void av_server_audio_data_callback(uint8_t *data, uint32_t length)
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

int av_server_devices_init(void)
{
    os_printf("ML: %s %d\n", __func__,__LINE__);
	if (db_device_info == NULL)
	{
		db_device_info = os_malloc(sizeof(db_device_info_t));
	}

	if (db_device_info == NULL)
	{
		LOGE("malloc db_device_info failed");
		return  BK_FAIL;
	}

	os_memset(db_device_info, 0, sizeof(db_device_info_t));

	return BK_OK;
}

void av_server_devices_deinit(void)
{
	if (db_device_info)
	{
		os_free(db_device_info);
		db_device_info = NULL;
	}
}
