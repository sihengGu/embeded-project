#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "modules/lc3_codec.h"
#include "ring_buffer_node.h"

typedef struct
{
    lc3_dec_info_t dec_context;
    void         *decoder_buff;
    uint16_t     dec_iso_handle;
    uint8_t      dec_set_trigger;
    uint8_t      dec_start;
    uint8_t      dec_ntf;
    uint8_t      dec_init_done;
} app_lc3_dec_env_t;

typedef struct
{
    lc3_enc_info_t enc_context;
    void        *p_encoder_buff;
    uint32_t     dma_isr_cnt;
    uint16_t     enc_iso_handle;
    uint16_t     seq_number;
    uint16_t     pcm_len;
    uint16_t     enc_len;
    uint8_t      enc_init_done;
} app_lc3_enc_env_t;

typedef struct
{
    app_lc3_dec_env_t dec_env;
    app_lc3_enc_env_t enc_env;
} app_lc3_env_t;

typedef struct
{
    bool     audio_init_done;
    uint8_t  audio_src_id;
    uint8_t  audio_chan;
    uint8_t  audio_codec_type;
    uint32_t audio_dac_music_sample_rate;
    uint32_t audio_dac_voice_sample_rate;
    uint32_t audio_dac_hints_sample_rate;

    int32_t  audio_music_volume;
    int32_t  audio_music_volume2;
    int32_t  audio_voice_volume;
    int32_t  audio_voice_volume2;
    int32_t  audio_hints_volume;
    int32_t  audio_hints_volume2;

    uint32_t adc_dma;
    uint32_t dac_music_dma;
    uint32_t dac_voice_dma;
    uint32_t dac_hints_dma;

    ring_buffer_t audio_adc_rb;
    ring_buffer_t audio_dac_music_rb;
    ring_buffer_t audio_dac_voice_rb;
    ring_buffer_t audio_dac_hints_rb;

    RingBufferNodeContext audio_a2dp_frame_nodes;
    //ring_buffer_node_t audio_hints_frame_nodes;

    void    *audio_a2dp_decoder_handle;
    void    *audio_a2dp_frame_nodes_buffer;
    void    *audio_hints_frame_nodes_buffer;
    void    *audio_hints_decoder_handle;
    void    *audio_hfp_decoder_handle;
    void    *audio_hfp_encoder_handle;

    uint32_t audio_msg_q;
    uint32_t audio_task_handle;
    #if AUIDO_DAC_PLAY_VIA_I2S
    uint32_t g_i2s_dma;
    #endif
    //voice_info_t voice_info;
    float        decoding_pac_seq;
    uint32_t     decoding_frame_seq;
    uint32_t     music_dma_isr_cnt;
    uint32_t     voice_dma_isr_cnt;
    uint32_t     hints_dma_isr_cnt;
    uint32_t     frames_per_packet;

    uint32_t     frames_per_isr;     //consume frames every dma isr
    uint16_t     decode_pac_seq;     //pac dma isr should decode
    uint16_t     decode_frame_seq;   //frame dma isr should decode
    uint32_t     continuous_overflow_cnt;
    uint32_t     underflow_cnt;
    uint32_t     slow_pac_cnt;
    uint32_t     slow_times_cnt;
    uint32_t     retrigger_cnt;
    uint32_t     hint_used_chan_id;

    uint8_t      *p_music_fill_buff;
    uint8_t      *p_hints_fill_buff;

    uint32_t     music_fill_size;
    uint32_t     hints_fill_size;
    uint32_t     decoder_error_cnt;
    //aac_temp_t   aac_temp;
} audio_env_t;

#define LC3_TRIGGER_AUDIO_SDU_LIMIT             (2)
#define AUDIO_A2DP_LC3_RESERVED_LEN             (12) // sdu len(4Bytes) + seq(4Bytes) + reserved(4Bytes)

#define AUDIO_A2DP_LC3_DEC_CHAN_CNT_MAX         (2)
#define AUDIO_A2DP_LC3_DEC_ONE_CHAN_BUF_SIZE    (sizeof(lc3_decoder_mem_48k_t))
#define AUDIO_A2DP_LC3_DEC_BUFF_SIZE            (AUDIO_A2DP_LC3_DEC_ONE_CHAN_BUF_SIZE * AUDIO_A2DP_LC3_DEC_CHAN_CNT_MAX + 8)

#define BTIF_A2DP_CODEC_LC3                 (0xFE)

void app_audio_lc3_downlink_stream_init(bt_audio_lc3_stream_info_t *p_lc3_stream_info);
void app_audio_lc3_downlink_stream_buffering(uint8_t *p_data, uint32_t dlen, uint32_t seq);
void app_audio_lc3_downlink_stream_deinit(uint16_t iso_handle);
void app_audio_lc3_set_dec_start(bool start);
void app_audio_lc3_rx_downlink_data(bt_audio_lc3_stream_t *p_lc3_stream);
void app_audio_lc3_uplink_stream_init(bt_audio_lc3_stream_info_t *p_lc3_stream_info);
void app_audio_lc3_uplink_stream_deinit(uint16_t iso_handle);
