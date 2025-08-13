#include <os/os.h>
#include <os/mem.h>
#include <os/str.h>
#include "stdio.h"
#include "sys_driver.h"

#include <driver/pwr_clk.h>
#include <components/bk_play_service.h>

#include "facial_recognition.h"
#include "doorbell_devices.h"


#if (CONFIG_FACIAL_RECOGN && CONFIG_FACIAL_ALERT)

typedef struct
{
	const uint16_t *in_data;
	uint32_t l_data;
}alert_info_t;

static alert_info_t alert_info;

static uint32_t const_data_count = 0;
static volatile uint32_t g_audio_init = 0;

#define FR_AUD_CHECK 0

TONE_FEEDBACK g_fr_tone = 0;

extern const uint16_t face_mid[10304];
extern const uint16_t face_right[7568];
extern const uint16_t face_left[7952];
extern const uint16_t face_down[7536];
extern const uint16_t face_up[7840];
extern const uint16_t enroll_done[7696];
extern const uint16_t verify_ok[8912];
//extern const uint16_t verify_timeout[9872];

extern uint8_t g_const_cmd;
extern uint8_t g_cur_status;
extern uint8_t g_verify_ok;
extern uint8_t g_enroll_done;
extern uint8_t g_direction_idx;
extern uint8_t g_dir_cur_ok;
extern int32_t fr_send_msg_1(uint32_t msg);

uint8_t g_audio_enable = 0;
uint8_t g_audio_state = 0;
static play_handle_t audio_play_handle = NULL;
#if FR_AUD_CHECK
audio_parameters_t bak_audio_params;

extern int doorbell_audio_turn_off(void);
extern int doorbell_audio_turn_on(audio_parameters_t *parameters);
#endif

void fr_audio_check_switch_off(void)
{
#if FR_AUD_CHECK
    if (g_audio_enable == BK_TRUE)
    {
        g_audio_state = g_audio_enable;
        FR_LOGI("%s turn off\n", __func__);
        doorbell_audio_turn_off();
    }
#endif
}
void fr_audio_check_switch_on(void)
{
#if FR_AUD_CHECK
    if (g_audio_state == BK_TRUE) {
        FR_LOGI("audio turn on\n");
        g_audio_state = g_audio_enable;
        doorbell_audio_turn_on(&bak_audio_params);
    }
#endif
}


static bk_err_t fr_alert_done(unsigned int data)
{
	bk_err_t ret = BK_OK;
    FR_LOGD("[+]%s. %d, %d, %d, %d\n", __func__, data, g_cur_status, g_enroll_done, g_verify_ok);
    if (data)
    {
        if (g_cur_status == FR_VERIFY && g_verify_ok == 1) {
            FR_LOGI("FR_VERIFY_DONE\n");
            fr_send_msg_1(FR_VERIFY_DONE);
        }
        /*
        else if (g_cur_status == FR_ENROLL_ING && g_dir_cur_ok == 1 && g_enroll_done == 0)
        {
            FR_LOGI("FR_ENROLL_ING %d\n", g_direction_idx);
            g_dir_cur_ok = 0;
            fr_send_msg_1(FR_ENROLL_NEXT);
        }*/
        else if (g_cur_status == FR_ENROLL_ING && g_enroll_done == 1) {
            FR_LOGI("FR_ENROLL_DONE\n");
            fr_send_msg_1(FR_ENROLL_DONE);
        }
    }

	if (ret != BK_OK) {
		FR_LOGE("write spk data fail \r\n");
	}
	return ret;
}


static bk_err_t fr_trans_alert_data_done(void)
{
	bk_err_t ret = BK_OK;
	if (g_fr_tone == VERIFY_OKAY || g_fr_tone == ENROLL_DONE)
	{
		g_const_cmd = 0;
		fr_alert_done(1);
	}
	bk_play_pause(audio_play_handle);

	const_data_count = 0;
	alert_info.l_data = 0;
	alert_info.in_data = NULL;
	return ret;
}

bk_err_t fr_read_spk_data_from_const_data(char *data, uint32_t size, void *args)
{
    uint32_t remain = 0;

    /* write a frame alert data to speaker buff */
    remain = alert_info.l_data - const_data_count;
    FR_LOGD("cst : %d, %d, %d, %d\n", size, const_data_count, remain, alert_info.l_data);
	if (remain >= size) {
		/* write a fram speaker data to speaker_ring_buff */
		os_memset(data, 0x00, size);
        os_memcpy(data, (char *)&alert_info.in_data[const_data_count/2], size);
		const_data_count += size;
		if (const_data_count == alert_info.l_data) {
            fr_trans_alert_data_done();
		}
	} else {
        FR_LOGD("remain : %d, size : %d, const : %d, %d\n", remain, size, const_data_count, alert_info.l_data); ////e.g remain : 224, size : 320
        if (remain == 0 || const_data_count == 0)
            return 0;
		uint8_t *temp_data = (uint8_t *)os_malloc(size);
		if (!temp_data) {
            FR_LOGI("%s malloc fail %d\n", __func__, __LINE__);
		} else {
			os_memcpy(temp_data, (uint8_t *)&alert_info.in_data[const_data_count/2], remain);
            os_memset((temp_data+remain), 0x00, (size-remain));
		//  ret = bk_aud_intf_write_spk_data((uint8_t *)temp_data, size);
            os_memcpy(data, (char *)temp_data, size);
			const_data_count += remain;
			if (const_data_count == alert_info.l_data) {
                fr_trans_alert_data_done();
			}
			os_free(temp_data);
			temp_data = NULL;
		}
	}
	return size;
}

void fr_audio_init(void)
{
	play_pull_cfg_t config = PLAY_PULL_CFG_DEFAULT();
	config.task_cfg.pull_spk_data_cb = fr_read_spk_data_from_const_data;
    config.task_cfg.args = NULL;
	audio_play_handle = bk_play_pull_init(&config);
	if (audio_play_handle)
		g_audio_init = 1;
}

void fr_cli_aud_intf_play_const_data_cmd(TONE_FEEDBACK tone, uint8_t ss)
{
    FR_LOGD("%s, %d\n", __func__, ss);
	bk_err_t ret = BK_OK; __maybe_unused_var(ret);
	if (ss == 1) {
        g_fr_tone = tone;
        switch(g_fr_tone)
        {
            case VERIFY_OKAY:
                alert_info.in_data = &verify_ok[0];
                alert_info.l_data = sizeof(verify_ok);
                break;
            case VERIFY_TIMEOUT:
            //  alert_info.in_data = &verify_timeout[0];
            //  alert_info.l_data = sizeof(verify_timeout);
                break;
            case VERIFY_NOUSER:
                break;
            case ENROLL_FACE_MID:
                alert_info.in_data = &face_mid[0];
                alert_info.l_data = sizeof(face_mid);
                break;
            case ENROLL_FACE_RIGHT:
                alert_info.in_data = &face_right[0];
                alert_info.l_data = sizeof(face_right);
                break;
            case ENROLL_FACE_LEFT:
                alert_info.in_data = &face_left[0];
                alert_info.l_data = sizeof(face_left);
                break;
            case ENROLL_FACE_DOWN:
                alert_info.in_data = &face_down[0];
                alert_info.l_data = sizeof(face_down);
                break;
            case ENROLL_FACE_UP:
                alert_info.in_data = &face_up[0];
                alert_info.l_data = sizeof(face_up);
                break;
            case ENROLL_DONE:
                alert_info.in_data = &enroll_done[0];
                alert_info.l_data = sizeof(enroll_done);
                break;
            default:
                break;
        }

		g_const_cmd = 1;
		const_data_count = 0;
		if (g_fr_tone == VERIFY_OKAY || g_fr_tone == ENROLL_FACE_MID) {
			if (g_audio_init == 0)
				fr_audio_init();
		}
		ret = bk_play_start(audio_play_handle);
	}
    else if (ss == 0) {
		if (tone == ENROLL_DONE)
		{
			alert_info.in_data = NULL;
			alert_info.l_data  = 0;
			g_const_cmd = 0;
			const_data_count = 0;
		}
		return ;
	}
}
#endif
