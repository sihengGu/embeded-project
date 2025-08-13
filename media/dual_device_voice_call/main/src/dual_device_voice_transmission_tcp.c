#include <common/bk_include.h>
#include "lwip/tcp.h"
#include <os/mem.h>
#include <os/os.h>
#include <os/str.h>
#include <common/bk_kernel_err.h>

#include "lwip/sockets.h"

#include "dual_device_voice_transmission.h"

#include <components/bk_voice_service.h>
#include <components/bk_voice_service_types.h>
#include <components/bk_voice_read_service.h>
#include <components/bk_voice_read_service_types.h>

#define TAG "voice_tcp"

#define LOGI(...) BK_LOGI(TAG, ##__VA_ARGS__)
#define LOGW(...) BK_LOGW(TAG, ##__VA_ARGS__)
#define LOGE(...) BK_LOGE(TAG, ##__VA_ARGS__)
#define LOGD(...) BK_LOGD(TAG, ##__VA_ARGS__)


static int voice_tcp_fd = -1;

static struct sockaddr_in *db_tcp_service = NULL;

static uint8_t voice_tcp_running = 0;

static beken_thread_t voice_tcp_handle = NULL;

static voice_device_role_t device_role = VOICE_DEVICE_ROLE_CLIENT;

voice_handle_t gl_tcp_voice_handle = NULL;
voice_read_handle_t gl_tcp_voice_read_handle = NULL;
static struct sockaddr_in tcp_audio_sender;
static int client_fd = -1;


static int voice_tcp_client_send_packet(unsigned char *data, unsigned int len, void *args)
{
    int send_byte = 0;
    send_byte = sendto(voice_tcp_fd, data, len, MSG_DONTWAIT | MSG_MORE, (struct sockaddr *)db_tcp_service, sizeof(struct sockaddr_in));
    LOGD("[client] len: %d, send_byte: %d \n", len, send_byte);
    if (send_byte >= 0)
    {

        if (send_byte != len)
        {
            LOGW("need_send: %d, send_complete: %d\n", len, send_byte);
        }
    }
    else
    {
        /* err */
        LOGE("send_byte: %d, errno: %d \n", send_byte, errno);
        send_byte = 0;
    }

    return send_byte;
}

static int voice_tcp_server_send_packet(unsigned char *data, unsigned int len, void *args)
{
    int send_byte = 0;
    send_byte = sendto(client_fd, data, len, MSG_DONTWAIT | MSG_MORE, (struct sockaddr *)&tcp_audio_sender, sizeof(struct sockaddr_in));
    LOGD("[server] len: %d, send_byte: %d \n", len, send_byte);
    if (send_byte >= 0)
    {
        if (send_byte != len)
        {
            LOGW("need_send: %d, send_complete: %d\n", len, send_byte);
        }
    }
    else
    {
        /* err */
        LOGE("send_byte: %d, errno: %d \n", send_byte, errno);
        send_byte = 0;
    }

    return send_byte;
}

static void voice_tcp_client_main(void *thread_param)
{
    bk_err_t ret = BK_OK;
    uint32_t *buffer;
    int r_size;
    voice_read_cfg_t voice_read_cfg = VOICE_READ_CFG_DEFAULT();
    voice_cfg_t voice_cfg = VOICE_BY_ONBOARD_MIC_SPK_AAC_CFG_DEFAULT();//VOICE_BY_ONBOARD_MIC_SPK_CFG_DEFAULT();//VOICE_BY_ONBOARD_MIC_SPK_CFG_DEFAULT();

    buffer = os_malloc(TCP_TRANSFER_BUF_SIZE + 1);
    if (buffer == NULL)
    {
        goto tcp_client_exit;
    }
    os_memset(buffer, 0x00, TCP_TRANSFER_BUF_SIZE + 1);

    db_tcp_service = (struct sockaddr_in *)os_malloc(sizeof(struct sockaddr_in));
    if (!db_tcp_service)
    {
        LOGE("db_tcp_service os_malloc failed\n");
        goto tcp_client_exit;
    }

    while (1)
    {
        // for data transfer
        voice_tcp_fd = socket(AF_INET, SOCK_STREAM, 0);
        if (voice_tcp_fd == -1)
        {
            LOGE("socket failed\n");
            goto tcp_client_exit;
        }

        db_tcp_service->sin_family = AF_INET;
        db_tcp_service->sin_port = htons(VOICE_PORT);
        db_tcp_service->sin_addr.s_addr = inet_addr("192.168.188.1");

        while (1)
        {
            ret = connect(voice_tcp_fd, (struct sockaddr *)db_tcp_service, sizeof(struct sockaddr_in));
            if (ret < 0)
            {
                LOGE("connect err: %d\r\n", ret);
                rtos_delay_milliseconds(500);
                continue;
            }
            else
            {
                LOGI("%s connect complete \n", __func__);
                break;
            }
        }
        LOGI("av_tcp_client connect complete \n");

        LOGI("av_tcp_client start \n");

        gl_tcp_voice_handle = bk_voice_init(&voice_cfg);
        if (!gl_tcp_voice_handle)
        {
            LOGE("voice init fail\n");
            goto tcp_client_exit;
        }

        voice_read_cfg.voice_handle = gl_tcp_voice_handle;
        voice_read_cfg.max_read_size = AAC_ENCODER_OUT_RB_SIZE / 2;
        voice_read_cfg.voice_read_callback = voice_tcp_client_send_packet;
        voice_read_cfg.args = NULL;
        gl_tcp_voice_read_handle = bk_voice_read_init(&voice_read_cfg);
        if (!gl_tcp_voice_read_handle)
        {
            LOGE("voice read init fail\n");
            goto tcp_client_exit;
        }

        if (BK_OK != bk_voice_start(gl_tcp_voice_handle))
        {
            LOGE("voice start fail\n");
            goto tcp_client_exit;
        }

        bk_voice_read_start(gl_tcp_voice_read_handle);

        LOGI("voice start... \n");

        voice_tcp_running = 1;

        while (voice_tcp_running)
        {
            r_size = recv(voice_tcp_fd, buffer, TCP_TRANSFER_BUF_SIZE, 0);
            if (r_size > 0)
            {
                LOGD("r_size: %d\n", r_size);
                ret = bk_voice_write_spk_data(gl_tcp_voice_handle, (char *)buffer, r_size);
                if (ret <= 0)
                {
                    LOGE("write speaker data fial, ret: %d\n", ret);
                }
            }
            else
            {
                // close this socket
                LOGI("recv close fd:%d, rcv_len:%d\n", voice_tcp_fd, r_size);
                close(voice_tcp_fd);
                voice_tcp_fd = -1;

                /* close audio */
                bk_voice_read_stop(gl_tcp_voice_read_handle);
                bk_voice_stop(gl_tcp_voice_handle);
                bk_voice_read_deinit(gl_tcp_voice_read_handle);
                bk_voice_deinit(gl_tcp_voice_handle);
                gl_tcp_voice_handle = NULL;
                gl_tcp_voice_read_handle  = NULL;

                goto tcp_client_exit;
            }
        }
    }

tcp_client_exit:
    if (buffer)
    {
        os_free(buffer);
        buffer = NULL;
    }

    if (db_tcp_service)
    {
        os_free(db_tcp_service);
        db_tcp_service = NULL;
    }

    if (voice_tcp_fd >= 0)
    {
        closesocket(voice_tcp_fd);
        voice_tcp_fd = -1;
    }

    voice_tcp_running = 0;

    voice_tcp_handle = NULL;
    rtos_delete_thread(NULL);
}


static bk_err_t voice_tcp_client_init(void)
{
    int ret = rtos_create_thread(&voice_tcp_handle,
                                 BEKEN_APPLICATION_PRIORITY,
                                 "voice_tcp_client",
                                 (beken_thread_function_t)voice_tcp_client_main,
                                 THREAD_SIZE,
                                 (beken_thread_arg_t)NULL);

    return ret;
}

static void voice_tcp_server_main(void)
{
    int rcv_len = 0;
    //  struct sockaddr_in server;
    bk_err_t ret = BK_OK;
    u8 *rcv_buf = NULL;
    voice_read_cfg_t voice_read_cfg = VOICE_READ_CFG_DEFAULT();
    voice_cfg_t voice_cfg = VOICE_BY_ONBOARD_MIC_SPK_AAC_CFG_DEFAULT();//VOICE_BY_ONBOARD_MIC_SPK_CFG_DEFAULT();//VOICE_BY_ONBOARD_MIC_SPK_CFG_DEFAULT();
    fd_set watchfd;

    LOGI("%s entry\n", __func__);

    rcv_buf = (u8 *) os_malloc((TCP_TRANSFER_BUF_SIZE + 1) * sizeof(u8));
    if (!rcv_buf)
    {
        LOGE("tcp os_malloc failed\n");
        goto out;
    }

    db_tcp_service = (struct sockaddr_in *)os_malloc(sizeof(struct sockaddr_in));
    if (!db_tcp_service)
    {
        LOGE("db_tcp_service os_malloc failed\n");
        goto out;
    }

    // for data transfer
    voice_tcp_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (voice_tcp_fd == -1)
    {
        LOGE("socket failed\n");
        goto out;
    }

    db_tcp_service->sin_family = AF_INET;
    db_tcp_service->sin_port = htons(VOICE_PORT);
    db_tcp_service->sin_addr.s_addr = inet_addr("0.0.0.0");

    tcp_audio_sender.sin_family = AF_INET;
    tcp_audio_sender.sin_port = htons(VOICE_PORT);
    tcp_audio_sender.sin_addr.s_addr = inet_addr("192.168.188.100");

    if (bind(voice_tcp_fd, (struct sockaddr *)db_tcp_service, sizeof(struct sockaddr_in)) == -1)
    {
        LOGE("bind failed\n");
        goto out;
    }

    if (listen(voice_tcp_fd, 0) == -1)
    {
        LOGE("listen failed\n");
        goto out;
    }

    LOGI("%s: start listen \n", __func__);

    while (1)
    {
        FD_ZERO(&watchfd);
        FD_SET(voice_tcp_fd, &watchfd);

        LOGI("waiting for a new connection\n");
        ret = select(voice_tcp_fd + 1, &watchfd, NULL, NULL, NULL);
        if (ret <= 0)
        {
            LOGE("select ret:%d\n", ret);
            continue;
        }
        else
        {
            // is new connection
            if (FD_ISSET(voice_tcp_fd, &watchfd))
            {
                struct sockaddr_in client_addr;
                socklen_t cliaddr_len = 0;

                cliaddr_len = sizeof(client_addr);

                client_fd = accept(voice_tcp_fd, (struct sockaddr *)&client_addr, &cliaddr_len);
                if (client_fd < 0)
                {
                    LOGE("accept return fd:%d\n", client_fd);
                    break;
                }

                LOGI("accept a new connection fd:%d\n", client_fd);

                LOGI("av_tcp_client start \n");

                gl_tcp_voice_handle = bk_voice_init(&voice_cfg);
                if (!gl_tcp_voice_handle)
                {
                    LOGE("voice init fail\n");
                    goto out;
                }

                voice_read_cfg.voice_handle = gl_tcp_voice_handle;
                voice_read_cfg.max_read_size = AAC_ENCODER_OUT_RB_SIZE / 2;
                voice_read_cfg.voice_read_callback = voice_tcp_server_send_packet;
                voice_read_cfg.args = NULL;
                gl_tcp_voice_read_handle = bk_voice_read_init(&voice_read_cfg);
                if (!gl_tcp_voice_read_handle)
                {
                    LOGE("voice read init fail\n");
                    goto out;
                }

                if (BK_OK != bk_voice_start(gl_tcp_voice_handle))
                {
                    LOGE("voice start fail\n");
                    goto out;
                }

                bk_voice_read_start(gl_tcp_voice_read_handle);

                LOGI("voice start... \n");

                //              av_server_socket_set_qos(client_fd, IP_QOS_PRIORITY_HIGH);

                voice_tcp_running = 1;
                while (voice_tcp_running)
                {
                    rcv_len = recv(client_fd, rcv_buf, TCP_TRANSFER_BUF_SIZE, 0);
                    if (rcv_len > 0)
                    {
                        LOGD("rcv_len: %d\n", rcv_len);
                        ret = bk_voice_write_spk_data(gl_tcp_voice_handle, (char *)rcv_buf, rcv_len);
                        if (ret <= BK_OK)
                        {
                            LOGE("write speaker data fial, ret: %d\n", ret);
                        }
                    }
                    else
                    {
                        // close this socket
                        LOGI("aud recv close fd:%d, rcv_len:%d, error_code:%d\n", client_fd, rcv_len, errno);
                        close(client_fd);
                        client_fd = -1;

                        /* close audio */
                        bk_voice_read_stop(gl_tcp_voice_read_handle);
                        bk_voice_stop(gl_tcp_voice_handle);
                        bk_voice_read_deinit(gl_tcp_voice_read_handle);
                        bk_voice_deinit(gl_tcp_voice_handle);
                        gl_tcp_voice_handle = NULL;
                        gl_tcp_voice_read_handle  = NULL;

                        break;
                    }
                }
            }
        }
    }

out:

    if (rcv_buf)
    {
        os_free(rcv_buf);
        rcv_buf = NULL;
    }

    if (db_tcp_service)
    {
        os_free(db_tcp_service);
        db_tcp_service = NULL;
    }

    if (voice_tcp_fd >= 0)
    {
        closesocket(voice_tcp_fd);
        voice_tcp_fd = -1;
    }

    voice_tcp_running = 0;

    voice_tcp_handle = NULL;
    rtos_delete_thread(NULL);
}

static bk_err_t voice_tcp_server_init(void)
{
    int ret = rtos_create_thread(&voice_tcp_handle,
                                 BEKEN_APPLICATION_PRIORITY,
                                 "voice_tcp_server",
                                 (beken_thread_function_t)voice_tcp_server_main,
                                 THREAD_SIZE,
                                 (beken_thread_arg_t)NULL);

    return ret;
}


bk_err_t dual_device_voice_transmission_tcp_init(voice_device_role_t role)
{
    int ret;

    device_role = role;

    if (device_role == VOICE_DEVICE_ROLE_CLIENT)
    {
        ret = voice_tcp_client_init();
        if (ret != BK_OK)
        {
            LOGE("Error: create voice_task failed!\n");
            return ret;
        }
    }
    else
    {
        ret = voice_tcp_server_init();
        if (ret != BK_OK)
        {
            LOGE("Error: create voice_task failed!\n");
            return ret;
        }
    }

    return kNoErr;
}

bk_err_t dual_device_voice_transmission_tcp_deinit(void)
{
    GLOBAL_INT_DECLARATION();

    if (voice_tcp_running)
    {
        return BK_OK;
    }

    GLOBAL_INT_DISABLE();
    voice_tcp_running = 0;
    GLOBAL_INT_RESTORE();

    while (voice_tcp_handle)
    {
        rtos_delay_milliseconds(10);
    }

    return BK_OK;
}

