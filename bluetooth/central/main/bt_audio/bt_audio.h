#pragma once

#include "os/os.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief define bt audio config
 * @{
 */


typedef enum
{
    EVENT_BT_AUDIO_INIT_REQ = 0,
    EVENT_BT_AUDIO_DEINIT_REQ,
    EVENT_BT_PCM_RESAMPLE_INIT_REQ,
    EVENT_BT_PCM_RESAMPLE_DEINIT_REQ,
    EVENT_BT_PCM_RESAMPLE_REQ,
    EVENT_BT_PCM_ENCODE_INIT_REQ,
    EVENT_BT_PCM_ENCODE_DEINIT_REQ,
    EVENT_BT_PCM_ENCODE_REQ
} bt_audio_event_t;


typedef struct
{
    int32_t src_rate;
    int32_t src_ch;
    int32_t src_bits;
    int32_t dest_rate;
    int32_t dest_ch;
    int32_t dest_bits;
    int32_t complexity;
    int32_t down_ch_idx;
} bt_audio_resample_init_req_t;

typedef struct
{
    uint8 *in_addr;
    uint32_t *in_bytes_ptr;
    uint8_t *out_addr;
    uint32_t *out_bytes_ptr;
} bt_audio_resample_req_t;

typedef struct
{
    void *handle;
    uint8_t type;
    uint8_t *in_addr;
    uint32_t *out_len_ptr;
} bt_audio_encode_req_t;

#if (CONFIG_SYS_CPU0)
bk_err_t bt_audio_ipc_send_msg(uint32_t event, void *param, uint32_t size);
#endif

int32_t bt_audio_ipc_init(void);

#ifdef __cplusplus
}
#endif

