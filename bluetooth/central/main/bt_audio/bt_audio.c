// Copyright 2020-2021 Beken
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

#include <os/os.h>
#include <components/log.h>

#include <os/mem.h>
#include <modules/audio_rsp_types.h>
#include <modules/audio_rsp.h>
#include <modules/sbc_encoder.h>
#include "bt_audio.h"

#include <components/avdk_ipc.h>


#define TAG "bt_audio"

enum
{
    BT_AUDIO_DEBUG_LEVEL_ERROR,
    BT_AUDIO_DEBUG_LEVEL_WARNING,
    BT_AUDIO_DEBUG_LEVEL_INFO,
    BT_AUDIO_DEBUG_LEVEL_DEBUG,
    BT_AUDIO_DEBUG_LEVEL_VERBOSE,
};

#define BT_AUDIO_DEBUG_LEVEL BT_AUDIO_DEBUG_LEVEL_INFO

#define LOGE(format, ...) do{if(BT_AUDIO_DEBUG_LEVEL >= BT_AUDIO_DEBUG_LEVEL_ERROR)   BK_LOGE(TAG, "%s:" format "\n", __func__, ##__VA_ARGS__);} while(0)
#define LOGW(format, ...) do{if(BT_AUDIO_DEBUG_LEVEL >= BT_AUDIO_DEBUG_LEVEL_WARNING) BK_LOGW(TAG, "%s:" format "\n", __func__, ##__VA_ARGS__);} while(0)
#define LOGI(format, ...) do{if(BT_AUDIO_DEBUG_LEVEL >= BT_AUDIO_DEBUG_LEVEL_INFO)    BK_LOGI(TAG, "%s:" format "\n", __func__, ##__VA_ARGS__);} while(0)
#define LOGD(format, ...) do{if(BT_AUDIO_DEBUG_LEVEL >= BT_AUDIO_DEBUG_LEVEL_DEBUG)   BK_LOGI(TAG, "%s:" format "\n", __func__, ##__VA_ARGS__);} while(0)
#define LOGV(format, ...) do{if(BT_AUDIO_DEBUG_LEVEL >= BT_AUDIO_DEBUG_LEVEL_VERBOSE) BK_LOGI(TAG, "%s:" format "\n", __func__, ##__VA_ARGS__);} while(0)


typedef struct
{
    uint32_t event;
    void *param;
    int32_t result;
    ipc_obj_t obj;
} bt_audio_mailbox_msg_t;

static uint32_t bt_audio_sync_cpu0_event_handle(uint8_t *data, uint32_t size, void *param, ipc_obj_t ipc_obj);
static uint32_t bt_audio_sync_cpu1_event_handle(uint8_t *data, uint32_t size, void *param, ipc_obj_t ipc_obj);

AVDK_IPC_CHANNEL_DEF(s_bt_audio_ipc);

#if CONFIG_SYS_CPU0
    AVDK_IPC_CHANNEL_REGISTER(s_bt_audio_ipc, IPC_ROUTE_CPU0_CPU1, bt_audio_sync_cpu0_event_handle, NULL);
#endif

#if CONFIG_SYS_CPU1
    AVDK_IPC_CHANNEL_REGISTER(s_bt_audio_ipc, IPC_ROUTE_CPU0_CPU1, bt_audio_sync_cpu1_event_handle, NULL);
#endif

#if CONFIG_SYS_CPU1
    static uint8_t s_is_rsp_inited;
    static beken_thread_t s_bt_audio_task = NULL;
    static beken_semaphore_t s_bt_audio_sema = NULL;
    static beken_semaphore_t s_bt_audio_ack_sema = NULL;

    static volatile uint32_t s_bt_audio_action;
    static bt_audio_mailbox_msg_t *s_bt_audio_action_mailbox;
    static uint32_t s_bt_audio_mailbox_size = 0;
    static uint8_t s_bt_audio_task_run;
    static aud_rsp_cfg_t s_rsp_cfg_final;
#endif

#if CONFIG_SYS_CPU1
static void bt_audio_task(void *arg)
{
    int32_t ret = 0;

    while (s_bt_audio_task_run)
    {
        rtos_get_semaphore(&s_bt_audio_sema, 300);//BEKEN_WAIT_FOREVER);

        ret = 0;

        switch (s_bt_audio_action)
        {
        case 0:
            continue;
            break;

        case EVENT_BT_PCM_RESAMPLE_INIT_REQ:
            do
            {
                if (s_is_rsp_inited)
                {
                    LOGE("resample already init");
                    break;
                }

                extern bk_err_t bk_audio_osi_funcs_init(void);
                bk_audio_osi_funcs_init();

                bt_audio_resample_init_req_t *cfg = (typeof(cfg))s_bt_audio_action_mailbox->param;

                os_memset(&s_rsp_cfg_final, 0, sizeof(s_rsp_cfg_final));

                s_rsp_cfg_final.src_rate = cfg->src_rate;
                s_rsp_cfg_final.src_ch = cfg->src_ch;
                s_rsp_cfg_final.src_bits = cfg->src_bits;
                s_rsp_cfg_final.dest_rate = cfg->dest_rate;
                s_rsp_cfg_final.dest_ch = cfg->dest_ch;
                s_rsp_cfg_final.dest_bits = cfg->dest_bits;
                s_rsp_cfg_final.complexity = cfg->complexity;
                s_rsp_cfg_final.down_ch_idx = cfg->down_ch_idx;

                LOGI("resample init %p %d %d %d %d %d %d %d %d", cfg,
                     s_rsp_cfg_final.src_rate,
                     s_rsp_cfg_final.src_ch,
                     s_rsp_cfg_final.src_bits,
                     s_rsp_cfg_final.dest_rate,
                     s_rsp_cfg_final.dest_ch,
                     s_rsp_cfg_final.dest_bits,
                     s_rsp_cfg_final.complexity,
                     s_rsp_cfg_final.down_ch_idx);

                ret = bk_aud_rsp_init(s_rsp_cfg_final);

                if (ret)
                {
                    LOGE("bk_aud_rsp_init err %d !!", ret);
                    ret = -1;
                    break;
                }

                s_is_rsp_inited = 1;

            }
            while (0);

            if (ret)
            {
                if (s_is_rsp_inited)
                {
                    bk_aud_rsp_deinit();
                    s_is_rsp_inited = 0;
                }
            }

            break;

        case EVENT_BT_PCM_RESAMPLE_DEINIT_REQ:
            do
            {
                if (!s_is_rsp_inited)
                {
                    LOGE("resample already deinit");
                    break;
                }

                ret = bk_aud_rsp_deinit();

                if (ret)
                {
                    LOGE("bk_aud_rsp_deinit err %d !!", ret);
                    ret = -1;
                    break;
                }

                s_is_rsp_inited = 0;

            }
            while (0);

            if (ret)
            {
                if (s_is_rsp_inited)
                {
                    bk_aud_rsp_deinit();
                    s_is_rsp_inited = 0;
                }
            }

            break;

        case EVENT_BT_PCM_RESAMPLE_REQ:
        {
            //GPIO_UP(35);
            bt_audio_resample_req_t *param = (typeof(param))(s_bt_audio_action_mailbox->param);

            uint32_t in_len = *(param->in_bytes_ptr) / (s_rsp_cfg_final.src_bits / 8);
            uint32_t out_len = *(param->out_bytes_ptr) / (s_rsp_cfg_final.dest_bits / 8);

            LOGD("resample start %p %p %p %d %d", param, param->in_addr, param->out_addr, in_len, out_len);

            ret = bk_aud_rsp_process((int16_t *)param->in_addr, &in_len, (int16_t *)param->out_addr, &out_len);

            if (ret)
            {
                LOGE("bk_aud_rsp_process err %d !!", ret);
            }
            else
            {
                *(param->in_bytes_ptr) = in_len * (s_rsp_cfg_final.src_bits / 8);
                *(param->out_bytes_ptr) = out_len * (s_rsp_cfg_final.dest_bits / 8);
            }

            LOGD("resample done %d %d", in_len, out_len);
            //GPIO_DOWN(35);
        }
        break;

        case EVENT_BT_PCM_ENCODE_INIT_REQ:
            ret = 0;
            break;

        case EVENT_BT_PCM_ENCODE_DEINIT_REQ:
            ret = 0;
            break;

        case EVENT_BT_PCM_ENCODE_REQ:
        {
            //GPIO_UP(37);

            bt_audio_encode_req_t *param = (typeof(param))(s_bt_audio_action_mailbox->param);

            if (!param || !param->handle || !param->in_addr || !param->out_len_ptr)
            {
                LOGE("encode req param err");
                ret = -1;
                break;
            }

            int32_t encode_len = 0;

            if (param->type != 0)
            {
                LOGE("type not match %d", param->type);
                ret = -1;
                break;
            }

            encode_len = sbc_encoder_encode((SbcEncoderContext *)param->handle, (const int16_t *)param->in_addr);

            if (!encode_len)
            {
                LOGE("encode err %d", encode_len);
                ret = -1;
                break;
            }

            *param->out_len_ptr = encode_len;

            //GPIO_DOWN(37);
        }
        break;

        default:
            LOGE("unknow event 0x%x", s_bt_audio_action);
            ret = -1;
            break;
        }

        s_bt_audio_action = 0;
        s_bt_audio_action_mailbox->result = ret;
        //avdk_ipc_send(&s_bt_audio_ipc, (uint8_t *)s_bt_audio_action_mailbox, s_bt_audio_mailbox_size, MIPC_CHAN_SEND_FLAG_SYNC, 0);
        avdk_ipc_obj_free(s_bt_audio_action_mailbox->obj, 0);
    }

    LOGI("exit");

    rtos_delete_thread(NULL);
}

static bk_err_t bt_audio_init_handle(bt_audio_mailbox_msg_t *msg, uint32_t size)
{
    int ret = 0;

    LOGI("");

    if (s_bt_audio_task)
    {
        LOGE("already init");
        goto end;
    }

    if (!s_bt_audio_sema)
    {
        ret = rtos_init_semaphore(&s_bt_audio_sema, 1);
    }

    if (ret)
    {
        LOGE("sema init failed");
        ret = -1;
        goto end;
    }

    if (!s_bt_audio_ack_sema)
    {
        ret = rtos_init_semaphore(&s_bt_audio_ack_sema, 1);
    }

    if (ret)
    {
        LOGE("sema init failed");
        ret = -1;
        goto end;
    }

    s_bt_audio_task_run = 1;
    ret = rtos_create_thread(&s_bt_audio_task,
                             4,
                             "bt_audio_task",
                             (beken_thread_function_t)bt_audio_task,
                             1024 * 5,
                             (beken_thread_arg_t)NULL);

    if (ret)
    {
        LOGE("task init failed");
        ret = -1;
        goto end;
    }

end:

    if (ret)
    {
        if (s_bt_audio_task)
        {
            s_bt_audio_task_run = 0;
            rtos_thread_join(s_bt_audio_task);
            s_bt_audio_task = NULL;
        }

        if (s_bt_audio_sema)
        {
            rtos_deinit_semaphore(&s_bt_audio_sema);
            s_bt_audio_sema = NULL;
        }

        if (s_bt_audio_ack_sema)
        {
            rtos_deinit_semaphore(&s_bt_audio_ack_sema);
            s_bt_audio_ack_sema = NULL;
        }
    }

    msg->result = ret;
    //avdk_ipc_send(&s_bt_audio_ipc, (uint8_t *)msg, size, MIPC_CHAN_SEND_FLAG_SYNC, 0);

    return ret;
}


static bk_err_t bt_audio_deinit_handle(bt_audio_mailbox_msg_t *msg, uint32_t size)
{
    int ret = 0;

    LOGI("");

    if (!s_bt_audio_task)
    {
        LOGE("already deinit");
        goto end;
    }

    s_bt_audio_task_run = 0;
    rtos_thread_join(s_bt_audio_task);
    s_bt_audio_task = NULL;

    if (s_bt_audio_sema)
    {
        rtos_deinit_semaphore(&s_bt_audio_sema);
        s_bt_audio_sema = NULL;
    }

    if (s_bt_audio_ack_sema)
    {
        rtos_deinit_semaphore(&s_bt_audio_ack_sema);
        s_bt_audio_ack_sema = NULL;
    }
end:

    if (ret)
    {
        if (s_bt_audio_task)
        {
            s_bt_audio_task_run = 0;
            rtos_thread_join(s_bt_audio_task);
            s_bt_audio_task = NULL;
        }

        if (s_bt_audio_sema)
        {
            rtos_deinit_semaphore(&s_bt_audio_sema);
            s_bt_audio_sema = NULL;
        }

        if (s_bt_audio_ack_sema)
        {
            rtos_deinit_semaphore(&s_bt_audio_ack_sema);
            s_bt_audio_ack_sema = NULL;
        }
    }

    msg->result = ret;
    //avdk_ipc_send(&s_bt_audio_ipc, (uint8_t *)msg, size, MIPC_CHAN_SEND_FLAG_SYNC, 0);

    return ret;
}

static uint32_t bt_audio_sync_cpu1_event_handle(uint8_t *data, uint32_t size, void *param, ipc_obj_t ipc_obj)
{
    bk_err_t ret = 0;

    bt_audio_mailbox_msg_t *msg = (bt_audio_mailbox_msg_t *)data;

    switch (msg->event)
    {
    case EVENT_BT_AUDIO_INIT_REQ:
        ret = bt_audio_init_handle(msg, size);
        msg->result = ret;

        break;

    case EVENT_BT_AUDIO_DEINIT_REQ:
        ret = bt_audio_deinit_handle(msg, size);
        msg->result = ret;

        break;

    default:
        if (!s_bt_audio_task || !s_bt_audio_sema)
        {
            LOGE("task not run");
            msg->result = -1;
            //avdk_ipc_send(&s_bt_audio_ipc, (uint8_t *)msg, size, MIPC_CHAN_SEND_FLAG_SYNC, 0);
            break;
        }
        //GPIO_UP(43);
        if (EVENT_BT_PCM_RESAMPLE_REQ != msg->event && EVENT_BT_PCM_ENCODE_REQ != msg->event)
        {
            LOGI("evt %d", msg->event);
        }

        avdk_ipc_obj_extract(ipc_obj);
        msg->obj = ipc_obj;

        s_bt_audio_action_mailbox = msg;
        s_bt_audio_action = msg->event;
        s_bt_audio_mailbox_size = size;

        if (s_bt_audio_sema)
        {
            rtos_set_semaphore(&s_bt_audio_sema);
        }
        //GPIO_DOWN(43);
        break;
    }

    return ret;
}
#endif

#if CONFIG_SYS_CPU0
static uint32_t bt_audio_sync_cpu0_event_handle(uint8_t *data, uint32_t size, void *param, ipc_obj_t ipc_obj)
{
    bt_audio_mailbox_msg_t *msg = (bt_audio_mailbox_msg_t *)data;

    return msg->result;
}
#endif



#if CONFIG_SYS_CPU0
bk_err_t bt_audio_ipc_send_msg(uint32_t event, void *param, uint32_t size)
{
    bt_audio_mailbox_msg_t msg = {0};

    switch(event)
    {
    case EVENT_BT_PCM_RESAMPLE_REQ:
        //GPIO_UP(34);
        break;

    case EVENT_BT_PCM_ENCODE_REQ:
        //GPIO_UP(36);
        break;

    default:
        break;
    }

    msg.event = event;
    msg.param = param;
    msg.result = 1;

    int ret = avdk_ipc_send(&s_bt_audio_ipc, (uint8_t *)&msg, sizeof(msg), MIPC_CHAN_SEND_FLAG_SYNC, 0);

    if (ret != BK_OK)
    {
        LOGE("send bt audio ipc msg fail");
        return -1;
    }

    switch(event)
    {
    case EVENT_BT_PCM_RESAMPLE_REQ:
        //GPIO_DOWN(34);
        break;

    case EVENT_BT_PCM_ENCODE_REQ:
        //GPIO_DOWN(36);
        break;

    default:
        break;
    }

    if (msg.result)
    {
        LOGE("excute bt audio event fail %d", msg.result);
        return msg.result;
    }

    return BK_OK;
}
#endif

int32_t bt_audio_ipc_init(void)
{
    return 0;
}
