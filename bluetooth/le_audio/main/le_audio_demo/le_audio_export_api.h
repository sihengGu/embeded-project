#pragma once

typedef int32_t btif_ret_t;

#include <stdint.h>
#include <stdbool.h>



typedef enum
{
    DMA_HALF_ISR_TRIGGER,
    DMA_FINISH_ISR_TRIGGER,
    BT_DATA_RCV_TRIGGER,
    AUDIO_TRIGGER_NULL,
} audio_trigger_type_t;

typedef struct
{
    uint16_t iso_handle;
    uint16_t frame_dura_us;
    uint16_t octets_per_frame;
    uint32_t sample_rate;
    uint32_t audio_locations;
    uint32_t frame_cnt_per_sdu;
} bt_audio_lc3_stream_info_t;

typedef struct
{
    void     *p_bk_ts;
    uint8_t  *p_data;
    uint8_t  psf;
    uint16_t len;
    uint16_t seq_num;
    uint16_t iso_handle;
} bt_audio_lc3_stream_t;

typedef void (*bt_audio_dsp_a2dp_stream_codec_deinit)(void);
typedef void (*bt_audio_dsp_set_volume)(uint8_t id, uint32_t volume);
typedef void (*bt_audio_dsp_a2dp_stream_codec_init)(uint32_t codec_type, uint32_t sample_rate, uint32_t channels, uint8_t vol);
typedef void (*bt_audio_dsp_a2dp_rx_stream_data)(const uint8_t *p_data, uint16_t len, uint32_t pac_seq, uint32_t frame_seq, uint8_t cp_len);

typedef void (*bt_audio_dsp_sco_codec_deinit)(void);
typedef void (*bt_audio_dsp_sco_codec_init)(uint32_t codec_type, uint8_t vol);

typedef void (*bt_audio_dsp_lc3_set_dec_start)(bool start);
typedef void (*bt_audio_dsp_lc3_uplink_stream_deinit)(uint16_t iso_handle);
typedef void (*bt_audio_dsp_lc3_downlink_stream_deinit)(uint16_t iso_handle);
typedef void (*bt_audio_dsp_lc3_rx_downlink_data)(bt_audio_lc3_stream_t *p_lc3_stream);
typedef void (*bt_audio_dsp_lc3_uplink_stream_init)(bt_audio_lc3_stream_info_t *p_lc3_stream_info);
typedef void (*bt_audio_dsp_lc3_downlink_stream_init)(bt_audio_lc3_stream_info_t *p_lc3_stream_info);

typedef struct
{
    // a2dp - high layer callback
    bt_audio_dsp_a2dp_stream_codec_init     a2dp_codec_init;
    bt_audio_dsp_a2dp_stream_codec_deinit   a2dp_codec_deinit;
    bt_audio_dsp_a2dp_rx_stream_data        a2dp_rx_stream_data;

    // sco - high layer callback
    bt_audio_dsp_sco_codec_init             sco_codec_init;
    bt_audio_dsp_sco_codec_deinit           sco_codec_deinit;

    // lc3 - high layer callback
    bt_audio_dsp_lc3_downlink_stream_init   lc3_downlink_init;
    bt_audio_dsp_lc3_downlink_stream_deinit lc3_downlink_deinit;
    bt_audio_dsp_lc3_rx_downlink_data       lc3_downlink_rx_data;
    bt_audio_dsp_lc3_set_dec_start          lc3_set_decode_start;
    bt_audio_dsp_lc3_uplink_stream_init     lc3_uplink_init;
    bt_audio_dsp_lc3_uplink_stream_deinit   lc3_uplink_deinit;

    // high layer set valume callback
    bt_audio_dsp_set_volume                 set_volume;
} bt_audio_dsp_cb_t;

extern void bt_audo_dsp_ctrl_register_audio_callback(const bt_audio_dsp_cb_t *p_audio_cb);

