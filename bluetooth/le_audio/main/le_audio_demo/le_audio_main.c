#include "le_audio_ring_buffer.h"
#include"le_audio_export_api.h"
#include "le_audio_main.h"
#include "le_audio_lc3.h"

#include <components/system.h>
#include <os/os.h>
#include <os/mem.h>
#include <os/str.h>
#include <string.h>
#include <stdint.h>
#include <stdio.h>

#include <driver/uart.h>
#include "gpio_driver.h"

#include <components/bk_play_service.h>

#define TAG "le_audio"

#define LOGI(...) BK_LOGI(TAG, ##__VA_ARGS__)
#define LOGW(...) BK_LOGW(TAG, ##__VA_ARGS__)
#define LOGE(...) BK_LOGE(TAG, ##__VA_ARGS__)
#define LOGD(...) BK_LOGD(TAG, ##__VA_ARGS__)

#define LE_AUDIO_FRAME_NODES_BUFFER_SIZE      (16 * 1024)
#define LE_AUDIO_DECODER_BUFFER_SIZE      (9064 * 2)
#define DEFAULT_LE_AUDIO_VOLUME  0x5A


#define GPIO_DVP_D0		(32)
#define GPIO_DVP_D1		(33)
#define GPIO_DVP_D2		(34)
#define GPIO_DVP_D3		(35)
#define GPIO_DVP_D4		(36)
#define GPIO_DVP_D5		(37)
#define GPIO_DVP_D6		(38)
#define GPIO_DVP_D7		(39)


#define LC3_DATA_RECV_START()		do { GPIO_DOWN(GPIO_DVP_D0); GPIO_UP(GPIO_DVP_D0); } while (0)
#define LC3_DATA_RECV_END()			do { GPIO_DOWN(GPIO_DVP_D0); } while (0)

#define RING_BUFFER_FILL_START()	do { GPIO_DOWN(GPIO_DVP_D1); GPIO_UP(GPIO_DVP_D1); } while (0)
#define RING_BUFFER_FILL_END()		do { GPIO_DOWN(GPIO_DVP_D1); } while (0)

#define DAC_ISR_START()				do { GPIO_DOWN(GPIO_DVP_D2); GPIO_UP(GPIO_DVP_D2); } while (0)
#define DAC_ISR_END()				do { GPIO_DOWN(GPIO_DVP_D2); } while (0)

#define LC3_DATA_DECODE_START()		do { GPIO_DOWN(GPIO_DVP_D3); GPIO_UP(GPIO_DVP_D3); } while (0)
#define LC3_DATA_DECODE_END()		do { GPIO_DOWN(GPIO_DVP_D3); } while (0)

#define DEBUG_LOGRAW  (0)


enum
{
    BT_AUDIO_MSG_NULL = 0,
    BT_AUDIO_START_MSG = 1,
    BT_AUDIO_STOP_MSG = 2,
    BT_AUDIO_ENCODED_DATA_IND_MSG = 3,
    BT_AUDIO_HW_FEED_IND_MSG = 4,
};

typedef struct
{
    uint8_t type;
    uint16_t len;
    uint8_t *data;
} bt_le_audio_demo_msg_t;

typedef struct
{
    uint32_t frame_count;
    uint32_t len;
    uint8_t *data;
}bt_audio_pcm_msg_t;

#define BT_AUDIO_SINK_DEMO_MSG_COUNT          (60)
#define LE_AUDIO_DEMO_TASK_PRIORITY      (4)
#define CONFIG_LE_AUDIO_CACHE_FRAME_NUM    4

static bk_err_t one_spk_frame_played_cmpl_handler(void);
extern void print_hex_dump(const char *prefix, const void *buf, int len);


static uint8_t s_le_audio_vol = DEFAULT_LE_AUDIO_VOLUME;//0~0x7f
static uint8_t s_spk_is_started = 0;
static uint8_t s_frame_caching = 0;
//static uint8_t s_frames_2_spk_per_pkt = 1;

static beken_queue_t bt_audio_pcm_msg_queue = NULL;
static beken_queue_t bt_audio_sink_demo_msg_que = NULL;
static beken_thread_t bt_audio_sink_demo_thread_handle = NULL;
static audio_env_t g_audio_env;
static app_lc3_env_t app_lc3_env;
static uint8_t *le_audio_ring_buffer = NULL;
static uint8_t *le_audio_decoder_buffer = NULL;
static uint8_t *le_audio_pcm_buffer = NULL;

static play_handle_t audio_play_handle = NULL;

static void uart_dump_mic_data(uart_id_t id, uint32_t baud_rate)
{
	uart_config_t config = {0};
	os_memset(&config, 0, sizeof(uart_config_t));
	if (id == 0) {
		gpio_dev_unmap(GPIO_10);
		gpio_dev_map(GPIO_10, GPIO_DEV_UART1_RXD);
		gpio_dev_unmap(GPIO_11);
		gpio_dev_map(GPIO_11, GPIO_DEV_UART1_TXD);
	} else if (id == 2) {
		gpio_dev_unmap(GPIO_40);
		gpio_dev_map(GPIO_40, GPIO_DEV_UART3_RXD);
		gpio_dev_unmap(GPIO_41);
		gpio_dev_map(GPIO_41, GPIO_DEV_UART3_TXD);
	} else {
		gpio_dev_unmap(GPIO_0);
		gpio_dev_map(GPIO_0, GPIO_DEV_UART2_TXD);
		gpio_dev_unmap(GPIO_1);
		gpio_dev_map(GPIO_1, GPIO_DEV_UART2_RXD);
	}

	config.baud_rate = baud_rate;
	config.data_bits = UART_DATA_8_BITS;
	config.parity = UART_PARITY_NONE;
	config.stop_bits = UART_STOP_BITS_1;
	config.flow_ctrl = UART_FLOWCTRL_DISABLE;
	config.src_clk = UART_SCLK_XTAL_26M;

	if (bk_uart_init(id, &config) != BK_OK) {
		LOGE("init uart fail \r\n");
	} else {
		LOGI("init uart ok \r\n");
	}
}

static void bt_le_audio_demo_task(void *arg)
{
    //LC3_DEC_INFO *p_codec_info = NULL;
    //bk_err_t ret = BK_OK;
    ///uint32_t dac_sample_rate = 0;
    //uint16_t frame_size = 0;

    while (1)
    {
        bk_err_t err;
        bt_le_audio_demo_msg_t msg;

        err = rtos_pop_from_queue(&bt_audio_sink_demo_msg_que, &msg, BEKEN_WAIT_FOREVER);

        if (kNoErr == err)
        {
            switch (msg.type)
            {
            case BT_AUDIO_START_MSG:
            {
                lea_logi("BT_AUDIO_START_MSG");

#if 0//def CONFIG_A2DP_AUDIO

                p_codec_info = (typeof(p_codec_info))msg.data;

//                s_frame_caching = 0;
//                s_spk_is_started = 0;

                if (1)//CODEC_AUDIO_SBC == p_codec_info->type)
                {
                    dac_sample_rate = p_codec_info->dec_srate_hz;
                    //s_frames_2_spk_per_pkt = (p_codec_info->cie.sbc_codec.sample_rate * 20 / 1000 / (p_codec_info->cie.sbc_codec.block_len * p_codec_info->cie.sbc_codec.subbands)) + 1;
                    frame_size = p_codec_info->frame_bytes * p_codec_info->frame_cnt; //s_frames_2_spk_per_pkt * (p_codec_info->cie.sbc_codec.block_len * p_codec_info->cie.sbc_codec.subbands) * 2 * 2;
                    //LOGI("frames_2_speaker %d, frame_size %d\r\n", s_frames_2_spk_per_pkt, frame_size);

//                    p_cache_buff  = (uint8_t *)os_malloc(A2DP_CACHE_BUFFER_SIZE);
//
//                    if (!p_cache_buff)
//                    {
//                        lea_loge("malloc cache buf failed !!");
//                    }
//                    else
//                    {
//                        ring_buffer_node_init(&s_a2dp_frame_nodes, p_cache_buff, A2DP_SBC_FRAME_BUFFER_MAX_SIZE, A2DP_CACHE_BUFFER_SIZE / A2DP_SBC_FRAME_BUFFER_MAX_SIZE);
//                    }
                }
                else
                {
                    //lea_loge("Unsupported codec %d", p_codec_info->type);
                }

                lea_logi("dac_sample_rate %d", dac_sample_rate);

                aud_intf_drv_setup_t aud_intf_drv_setup = DEFAULT_AUD_INTF_DRV_SETUP_CONFIG();
                aud_intf_spk_setup_t aud_intf_spk_setup = DEFAULT_AUD_INTF_SPK_SETUP_CONFIG();
                aud_intf_work_mode_t aud_work_mode = AUD_INTF_WORK_MODE_NULL;

                aud_intf_drv_setup.work_mode = AUD_INTF_WORK_MODE_NULL;
                aud_intf_drv_setup.task_config.priority = 3;
                aud_intf_drv_setup.aud_intf_rx_spk_data = one_spk_frame_played_cmpl_handler;
                aud_intf_drv_setup.aud_intf_tx_mic_data = NULL;
                ret = bk_aud_intf_drv_init(&aud_intf_drv_setup);

                if (ret != BK_ERR_AUD_INTF_OK)
                {
                    LOGE("bk_aud_intf_drv_init fail, ret:%d \r\n", ret);
                }
                else
                {
                    LOGI("bk_aud_intf_drv_init complete \r\n");
                }

                aud_work_mode = AUD_INTF_WORK_MODE_GENERAL;
                ret = bk_aud_intf_set_mode(aud_work_mode);

                if (ret != BK_ERR_AUD_INTF_OK)
                {
                    lea_loge("bk_aud_intf_set_mode fail, ret:%d", ret);
                }
                else
                {
                    lea_loge("bk_aud_intf_set_mode complete");
                }

                aud_intf_spk_setup.spk_chl = AUD_INTF_SPK_CHL_DUAL;
                aud_intf_spk_setup.samp_rate = dac_sample_rate;
                aud_intf_spk_setup.frame_size = frame_size;
                aud_intf_spk_setup.spk_gain = 0x5a >> 1;
                aud_intf_spk_setup.work_mode = AUD_DAC_WORK_MODE_DIFFEN;
                ret = bk_aud_intf_spk_init(&aud_intf_spk_setup);

                if (ret != BK_ERR_AUD_INTF_OK)
                {
                    lea_loge("bk_aud_intf_spk_init fail, ret:%d", ret);
                }
                else
                {
                    lea_loge("bk_aud_intf_spk_init complete");
                }
#endif
                if(msg.data && msg.len)
                {
                    os_free(msg.data);
                }
            }
            break;

            case BT_AUDIO_ENCODED_DATA_IND_MSG:
            {
				RING_BUFFER_FILL_START();
#if 1
                bk_err_t ret = BK_OK;

				uint8_t *inbuf = msg.data;
				uint32_t inlen = msg.len;
				audio_env_t *p_audio_env = &g_audio_env;

				//LOGI("push data\n");

				if (ring_buffer_node_get_free_nodes(&p_audio_env->audio_a2dp_frame_nodes))
				{
					uint8_t *node = ring_buffer_node_get_write_node(&p_audio_env->audio_a2dp_frame_nodes);
					*((uint32_t *)node) = inlen;
					os_memcpy(node + AUDIO_A2DP_LC3_RESERVED_LEN, inbuf, inlen);
				}
				else
				{
					LOGI("le audio frame nodes buffer(aac) is full\n");
				}

                os_free(msg.data);

                if (0 == s_spk_is_started)
                {
                    s_frame_caching++;

                    if (s_frame_caching <= 2)
                    {
                        one_spk_frame_played_cmpl_handler();
                    }
                    else if (CONFIG_LE_AUDIO_CACHE_FRAME_NUM == s_frame_caching)
                    {
                        ret = bk_play_start(audio_play_handle);

                        if (ret != BK_OK)
                        {
                            LOGE("play_service_run fail, ret:%d \r\n", ret);
                        }
                        else
                        {
                            LOGI("play_service_run complete \r\n");
                        }

                        s_spk_is_started = 1;
                    }
                }

#else
                os_free(msg.data);
#endif
				RING_BUFFER_FILL_END();
            }
            break;

            case BT_AUDIO_STOP_MSG:
            {
                lea_logi("BT_AUDIO_STOP_MSG");

#if 0//def CONFIG_A2DP_AUDIO

                play_service_deinit(audio_play_handle);

                if (sink_aac_decoder)
                {
                    os_free(sink_aac_decoder);
                    sink_aac_decoder = NULL;
                }

                ring_buffer_node_clear(&s_a2dp_frame_nodes);

                if (p_cache_buff)
                {
                    os_free(p_cache_buff);
                    p_cache_buff = NULL;
                }

#endif

            }
            break;

            case BT_AUDIO_HW_FEED_IND_MSG:
            {
				audio_env_t *p_audio_env = &g_audio_env;
				app_lc3_dec_env_t *p_lc3_dec_env = &app_lc3_env.dec_env;
				uint32_t decoder_len = p_lc3_dec_env->dec_context.frame_samples * 2;
				uint32_t frame_count = ring_buffer_node_get_fill_nodes(&p_audio_env->audio_a2dp_frame_nodes);
                //uint32_t i, sent_frames = s_frames_2_spk_per_pkt > frame_count ? frame_count : s_frames_2_spk_per_pkt;

				//LOGI("frame_count: %d\n", frame_count);
				//LOGI("pop data %d\n", frame_count);

				if (frame_count)
				{

					uint8_t *inbuf = ring_buffer_node_get_read_node(&p_audio_env->audio_a2dp_frame_nodes);
					uint32_t inlen = *((uint32_t *)inbuf);
                    bk_err_t ret;

					//p_audio_env->decoding_pac_seq	= (float) * ((uint32_t *)inbuf + 1);
                    inbuf += AUDIO_A2DP_LC3_RESERVED_LEN;//skip length

#if DEBUG_LOGRAW
					LOGI("pop data size: %d\n", inlen);
					print_hex_dump("pip: ", inbuf, 10);
#endif

					memset(le_audio_pcm_buffer, 0x00, decoder_len);

					LC3_DATA_DECODE_START();

					if (inlen)
					{
						lc3_decoder_proc(&p_lc3_dec_env->dec_context, inbuf, le_audio_pcm_buffer);
					}
					else
					{
						LOGE("error length\n");
						lc3_decoder_proc(&p_lc3_dec_env->dec_context, NULL, le_audio_pcm_buffer);
					}

					LC3_DATA_DECODE_END();

#if DEBUG_LOGRAW

					LOGI(">>>> %d, %d, %d, %d, %d, %d, %d, %d, decode: %d\n",
						p_lc3_dec_env->dec_context.channel,
						p_lc3_dec_env->dec_context.frame_us,
						p_lc3_dec_env->dec_context.frame_samples,
						p_lc3_dec_env->dec_context.frame_bytes,
						p_lc3_dec_env->dec_context.bitrate,
						p_lc3_dec_env->dec_context.dec_srate_hz,
						p_lc3_dec_env->dec_context.pcm_sbytes,
						p_lc3_dec_env->dec_context.frame_cnt,
						decoder_len);

					print_hex_dump("decode: ", le_audio_pcm_buffer, 10);
					BK_LOG_RAW("###########: %d, %d", inlen, decoder_len);

					for (int i = 0; i < inlen; i++)
					{
						if (i % 10 == 0)
						{
							BK_LOG_RAW("\n");
						}
						BK_LOG_RAW(" 0x%02X,", inbuf[i]);
					}

					BK_LOG_RAW("\n###########\n");

					bk_uart_write_bytes(UART_ID_2, le_audio_pcm_buffer, decoder_len);
#endif

					ret = bk_play_write_spk_data(audio_play_handle, (char *)le_audio_pcm_buffer, decoder_len);
					if (ret != decoder_len)
					{
						LOGE("write spk data fail \r\n");
					}
                    one_spk_frame_played_cmpl_handler();
				}
				else
				{
					LOGE("%s no buffer\n", __func__);
				}
            }
            break;

            default:
                break;
            }
        }
    }

    rtos_deinit_queue(&bt_audio_sink_demo_msg_que);
    bt_audio_sink_demo_msg_que = NULL;

    rtos_deinit_queue(bt_audio_pcm_msg_queue);
    bt_audio_pcm_msg_queue = NULL;

    //bt_audio_sink_demo_thread_handle = NULL;
    rtos_delete_thread(NULL);
}


static int bt_le_audio_demo_task_init(void)
{
    bk_err_t ret = BK_OK;

    if ((!bt_audio_sink_demo_thread_handle) && (!bt_audio_sink_demo_msg_que))
    {
        ret = rtos_init_queue(&bt_audio_sink_demo_msg_que,
                              "bt_audio_sink_demo_msg_que",
                              sizeof(bt_le_audio_demo_msg_t),
                              BT_AUDIO_SINK_DEMO_MSG_COUNT);

        if (ret != kNoErr)
        {
            lea_loge("msg queue failed");
            return BK_FAIL;
        }

        ret = rtos_init_queue(&bt_audio_pcm_msg_queue,
                              "bt_audio_pcm_msg_queue",
                              sizeof(bt_audio_pcm_msg_t),
                              100);

        if (ret != kNoErr)
        {
            lea_loge("msg queue failed");
            return BK_FAIL;
        }

        ret = rtos_create_thread(&bt_audio_sink_demo_thread_handle,
                                 LE_AUDIO_DEMO_TASK_PRIORITY,
                                 "bt_le_audio_demo_task",
                                 (beken_thread_function_t)bt_le_audio_demo_task,
                                 1024 * 6,
                                 (beken_thread_arg_t)0);

        if (ret != kNoErr)
        {
            lea_loge("task fail");
            rtos_deinit_queue(&bt_audio_sink_demo_msg_que);
            bt_audio_sink_demo_msg_que = NULL;
            bt_audio_sink_demo_thread_handle = NULL;
        }

        return kNoErr;
    }
    else
    {
        return kInProgressErr;
    }
}

static void bt_le_audio_demo_send_msg(uint32_t msg_id, void *arg, uint32_t len)
{
    bt_le_audio_demo_msg_t demo_msg;
    int rc = -1;

    os_memset(&demo_msg, 0x0, sizeof(bt_le_audio_demo_msg_t));

    if (bt_audio_sink_demo_msg_que == NULL)
    {
        return;
    }

    if(arg && len)
    {
        demo_msg.data = (uint8_t *) os_malloc(len);

        if (demo_msg.data == NULL)
        {
            lea_loge("malloc failed");
            return;
        }

        os_memcpy(demo_msg.data, arg, len);
        demo_msg.len = len;
    }
    else if(arg && !len)
    {
        demo_msg.data = arg;
    }

    demo_msg.type = msg_id;

    rc = rtos_push_to_queue(&bt_audio_sink_demo_msg_que, &demo_msg, BEKEN_NO_WAIT);

    if (kNoErr != rc)
    {
        lea_loge("send queue failed");
    }
}

static bk_err_t one_spk_frame_played_cmpl_handler(void)
{
    bt_le_audio_demo_msg_t demo_msg;
    int rc = -1;

    if (bt_audio_sink_demo_msg_que == NULL)
    {
        return BK_OK;
    }

	DAC_ISR_START();

    demo_msg.type = BT_AUDIO_HW_FEED_IND_MSG;
    demo_msg.len = 0;

    rc = rtos_push_to_queue(&bt_audio_sink_demo_msg_que, &demo_msg, BEKEN_NO_WAIT);

    if (kNoErr != rc)
    {
        lea_loge("send queue failed");
    }

	DAC_ISR_END();

    return BK_OK;
}



static void bt_le_audio_demo_lc3_downlink_init(bt_audio_lc3_stream_info_t *p_lc3_stream_info)
{
	LOGI("%s\n", __func__);

	uint8_t chan_cnt = 0;
	uint16_t sdu_len = 0;
	uint32_t music_dac_buff_size = 0;
	audio_env_t *p_audio_env = &g_audio_env;
	app_lc3_dec_env_t *p_app_lc3_dec = &app_lc3_env.dec_env;
	lc3_dec_info_t *p_lc3_dec_context = &p_app_lc3_dec->dec_context;
	//app_env_t *p_app_env = app_env_get_ptr();

	if (p_app_lc3_dec->dec_init_done)
	{
		lea_loge("downlink already exist(%d/0x%x/0x%x)\n",
					 p_app_lc3_dec->dec_init_done, p_app_lc3_dec->dec_iso_handle, p_lc3_stream_info->iso_handle);
		lea_assert(0);
		return;
	}

	p_audio_env->audio_codec_type = BTIF_A2DP_CODEC_LC3;
	//app_audio_init();

	for (int i = 0; i < 32; i++)
	{
		if (BIT(i) & p_lc3_stream_info->audio_locations)
		{
			chan_cnt++;
		}
	}

	lea_assert(chan_cnt);

	LOGI("(%d, 0x%x) channel num: %d\n", p_lc3_stream_info->sample_rate, p_lc3_stream_info->audio_locations, chan_cnt);

	p_audio_env->audio_chan = chan_cnt;
	memset(p_lc3_dec_context, 0x00, sizeof(lc3_dec_info_t));
	p_lc3_dec_context->channel = chan_cnt;
	p_lc3_dec_context->frame_us = p_lc3_stream_info->frame_dura_us;
	p_lc3_dec_context->frame_samples = (p_lc3_stream_info->sample_rate * p_lc3_stream_info->frame_dura_us * p_lc3_dec_context->channel) / 1000000UL;
	p_lc3_dec_context->frame_bytes = p_lc3_stream_info->octets_per_frame;
	p_lc3_dec_context->dec_srate_hz = p_lc3_stream_info->sample_rate;
	p_lc3_dec_context->pcm_sbytes = 2; // 16bit
	p_lc3_dec_context->frame_cnt = p_lc3_stream_info->frame_cnt_per_sdu;
	p_app_lc3_dec->decoder_buff = le_audio_decoder_buffer;

	if(!p_app_lc3_dec->decoder_buff)
	{
		lea_loge("alloc err");
	}

	lc3_decoder_init(p_lc3_dec_context, (uint8_t *)p_app_lc3_dec->decoder_buff);
	p_audio_env->audio_a2dp_decoder_handle = (void *)p_lc3_dec_context;
	music_dac_buff_size = p_lc3_dec_context->frame_samples * p_lc3_dec_context->pcm_sbytes * 2 * chan_cnt;

	sdu_len = p_lc3_stream_info->octets_per_frame * p_lc3_stream_info->frame_cnt_per_sdu + AUDIO_A2DP_LC3_RESERVED_LEN;
	p_audio_env->audio_codec_type = BTIF_A2DP_CODEC_LC3;

	if (!p_audio_env->audio_a2dp_frame_nodes_buffer)
	{
		p_audio_env->audio_a2dp_frame_nodes_buffer = (void *)le_audio_ring_buffer;
	}

	ring_buffer_node_init(&p_audio_env->audio_a2dp_frame_nodes, p_audio_env->audio_a2dp_frame_nodes_buffer, sdu_len, LE_AUDIO_FRAME_NODES_BUFFER_SIZE / sdu_len);

	switch (p_lc3_stream_info->sample_rate)
	{
	case 8000:
	case 16000:
	{
#if 0
		if (p_app_env)
		{
			p_audio_env->audio_voice_volume = p_app_env->env_cfg.system_para.vol_hfp;
		}
		else
		{
			p_audio_env->audio_voice_volume = HFP_VOL_DFT;
		}

		app_audio_dac_open(AUDIO_SOURCE_ID_VOICE, p_lc3_stream_info->sample_rate, p_lc3_dec_context->channel, music_dac_buff_size);
#endif
	}
	break;

	case 48000:
	{
#if 0
		if (p_app_env)
		{
			p_audio_env->audio_voice_volume = p_app_env->env_cfg.system_para.vol_a2dp;
		}
		else
		{
			p_audio_env->audio_voice_volume = A2DP_VOL_LVL_DFT;
		}

		app_audio_dac_open(AUDIO_SOURCE_ID_MUSIC, p_lc3_stream_info->sample_rate, p_lc3_dec_context->channel, music_dac_buff_size);
#endif
	}
	break;

	default:
		lea_assert_ext(0, "sample_rate err %d", p_lc3_stream_info->sample_rate);
		break;
	}

	p_app_lc3_dec->dec_init_done = true;
	p_app_lc3_dec->dec_iso_handle = p_lc3_stream_info->iso_handle;
	bk_err_t ret = BK_OK;

    play_push_cfg_t config = PLAY_PUSH_CFG_DEFAULT();
    config.play_cfg.onboard_spk_cfg.task_prio = 3;
    if (chan_cnt == 1)
    {
        config.play_cfg.onboard_spk_cfg.chl_num = 1;
    }
    else
    {
        config.play_cfg.onboard_spk_cfg.chl_num = 2;
    }

	config.play_cfg.onboard_spk_cfg.samp_rate = p_lc3_stream_info->sample_rate;
	//aud_intf_spk_setup.frame_size = p_lc3_dec_context->frame_samples * 2;
	config.play_cfg.onboard_spk_cfg.spk_gain = s_le_audio_vol >> 1;
	config.play_cfg.onboard_spk_cfg.work_mode = AUD_DAC_WORK_MODE_DIFFEN;
	audio_play_handle = bk_play_push_init(&config);
	if (audio_play_handle == NULL)
	{
		LOGE("play_service_push_init fail, ret:%d \r\n", ret);
	}
	else
	{
		LOGI("play_service_push_init complete \r\n");
	}

	LOGI("%s dac: %d, sdu: %d, samples: %d, sample rate: %d\n",
			__func__,
			music_dac_buff_size,
			sdu_len,
			p_lc3_dec_context->frame_samples,
			p_lc3_stream_info->sample_rate);
}

static void bt_le_audio_demo_lc3_downlink_deinit(uint16_t iso_handle)
{
	LOGI("%s\n", __func__);

    //audio_env_t *p_audio_env = &g_audio_env;
    app_lc3_dec_env_t *p_app_lc3_dec = &app_lc3_env.dec_env;

    lea_logw("0x%x", iso_handle);

    if (p_app_lc3_dec->dec_init_done && iso_handle == p_app_lc3_dec->dec_iso_handle)
    {
        // deinit app_lc3_env
        memset(p_app_lc3_dec, 0x00, sizeof(app_lc3_dec_env_t));
    }
}

static void bt_le_audio_demo_lc3_set_dec_start(bool start)
{
	LOGI("%s: %d\n", __func__, start);

    app_lc3_env.dec_env.dec_start = start;
    //bt_le_audio_demo_send_msg(start ? BT_AUDIO_START_MSG : BT_AUDIO_STOP_MSG, &app_lc3_env.dec_env.dec_context, 0);
}

static void bt_le_audio_lc3_downlink_stream_buffering(uint8_t *p_data, uint32_t dlen, uint32_t seq)
{
#if 0
    audio_env_t *p_audio_env = &g_audio_env;

    if (ring_buffer_node_get_free_nodes(&p_audio_env->audio_a2dp_frame_nodes))
    {
        uint8_t *node = ring_buffer_node_get_write_node(&p_audio_env->audio_a2dp_frame_nodes);
        *((uint32_t *)node)     = dlen;
        *((uint32_t *)node + 1) = seq;
        //*((uint32_t *)node + 2) = frame_seq;
        memcpy(node + 12, p_data, dlen);
        p_audio_env->continuous_overflow_cnt = 0;
    }
    else
    {
        p_audio_env->continuous_overflow_cnt++;
        lea_loge("nodes buffer is full\n");
        return;
    }
#endif
}

static void bt_le_audio_demo_lc3_rx_downlink_data(bt_audio_lc3_stream_t *p_lc3_stream)
{
	//LOGI("LC3 sequence: %d, length: %d\n", p_lc3_stream->seq_num, p_lc3_stream->len);
    app_lc3_dec_env_t *p_lc3_dec = &app_lc3_env.dec_env;

    if (p_lc3_stream->p_data == NULL
        || p_lc3_stream->len == 0)
    {
        LOGE("%s invalid data: 0x%p length: %d\n",
            __func__ , p_lc3_stream->p_data, p_lc3_stream->len);
        return;
    }

	LC3_DATA_RECV_START();

    if (p_lc3_dec->dec_start && p_lc3_stream->iso_handle == p_lc3_dec->dec_iso_handle)
    {

		if (p_lc3_stream->len > (p_lc3_dec->dec_context.frame_bytes * p_lc3_dec->dec_context.frame_cnt))
		{
			LOGW("%s size: %d overflow dorp it\n", __func__, p_lc3_stream->len);
		}
		else
		{
			//LOGI("LC3 sequence: %d, length: %d\n", p_lc3_stream->seq_num, p_lc3_stream->len);

        //AUD_TPORT(24, true, true);
        //bt_le_audio_lc3_downlink_stream_buffering(p_lc3_stream->p_data, p_lc3_stream->len, p_lc3_stream->seq_num);

//        if (!p_lc3_dec->dec_ntf && app_a2dp_get_filled_frame() == LC3_TRIGGER_AUDIO_SDU_LIMIT)
//        {
//            //app_audio_start_decoder();
//            p_lc3_dec->dec_ntf = true;
//
//            if (!p_lc3_dec->dec_set_trigger)
//            {
//                p_lc3_dec->dec_set_trigger = true;
//            }
//        }

#if DEBUG_LOGRAW
			LOGI("input data size: %d\n", p_lc3_stream->len);
			print_hex_dump("input: ", p_lc3_stream->p_data, 10);
#endif

	        bt_le_audio_demo_send_msg(BT_AUDIO_ENCODED_DATA_IND_MSG, p_lc3_stream->p_data, p_lc3_stream->len);
		}

        //AUD_TPORT(24, true, false);
    }

	LC3_DATA_RECV_END();

}

void bt_le_audio_demo_lc3_uplink_stream_init(bt_audio_lc3_stream_info_t *p_lc3_stream_info)
{
	LOGI("%s\n", __func__);

}

void bt_le_audio_demo_lc3_uplink_stream_deinit(uint16_t iso_handle)
{
	LOGI("%s\n", __func__);

}

int32_t bt_le_audio_demo_main(void)
{
    static const bt_audio_dsp_cb_t app_audio_dsp_ctrl_cb =
    {
        //        // a2dp - high layer callback
        //        .a2dp_codec_init            = app_a2dp_stream_codec_init,
        //        .a2dp_codec_deinit          = app_a2dp_stream_codec_deinit,
        //        .a2dp_rx_stream_data        = app_a2dp_rx_stream_data,
        //
        //        // sco - high layer callback
        //        .sco_codec_init             = app_sco_codec_init,
        //        .sco_codec_deinit           = app_sco_codec_deinit,

        // lc3 - high layer callback
        .lc3_downlink_init          = bt_le_audio_demo_lc3_downlink_init,
        .lc3_downlink_deinit        = bt_le_audio_demo_lc3_downlink_deinit,
        .lc3_downlink_rx_data       = bt_le_audio_demo_lc3_rx_downlink_data,
        .lc3_set_decode_start       = bt_le_audio_demo_lc3_set_dec_start,
        .lc3_uplink_init            = bt_le_audio_demo_lc3_uplink_stream_init,
        .lc3_uplink_deinit          = bt_le_audio_demo_lc3_uplink_stream_deinit,

        // high layer set valume callback
        //.set_volume                 = app_audio_dac_set_volume,
    };

	le_audio_ring_buffer = os_malloc(LE_AUDIO_FRAME_NODES_BUFFER_SIZE);

	if (le_audio_ring_buffer == NULL)
	{
		LOGE("%s malloc le_audio_ring_buffer failed\n", __func__);
	}

	le_audio_decoder_buffer = os_malloc(LE_AUDIO_DECODER_BUFFER_SIZE);

	if (le_audio_decoder_buffer == NULL)
	{
		LOGE("%s malloc le_audio_decoder_buffer failed\n", __func__);
	}

	le_audio_pcm_buffer = os_malloc(1024 * 2);
	
	   if (le_audio_pcm_buffer == NULL)
	   {
		   LOGE("%s malloc le_audio_pcm_buffer failed\n", __func__);
	   }

	uart_dump_mic_data(UART_ID_2, 2000000);

    bt_le_audio_demo_task_init();

    bt_audo_dsp_ctrl_register_audio_callback(&app_audio_dsp_ctrl_cb);

    return 0;
}

