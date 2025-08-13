#include "os/os.h"
#include "os/mem.h"
#include "os/str.h"
#include <components/avdk_ipc.h>
#include "app_ipc_command.h"

#define TAG "AIC"

#define LOGI(...) BK_LOGI(TAG, ##__VA_ARGS__)
#define LOGW(...) BK_LOGW(TAG, ##__VA_ARGS__)
#define LOGE(...) BK_LOGE(TAG, ##__VA_ARGS__)
#define LOGD(...) BK_LOGD(TAG, ##__VA_ARGS__)

#if (CONFIG_SOC_BK7258)
#if (CONFIG_SYS_CPU1)
#include "bk_posix.h"
#endif

AVDK_IPC_CHANNEL_DEF(aic_channel);

#if (CONFIG_SYS_CPU1)
static uint32_t aic_cpu1_callback(uint8_t *data, uint32_t size, void *param, ipc_obj_t ipc_obj)
{
    app_message_t *msg = (app_message_t *)data;
    int ret = 0;

    switch(msg->cmd)
    {
        case AIC_GET_FILELEN:
            {
                char *filename = (char *)msg->param1;
                struct stat statbuf;
                
                ret = stat(filename, &statbuf);
                if(BK_OK != ret)
                {
                    LOGE("[%s][%d]%s fail\r\n", __func__, __LINE__, filename);
                    break;
                }

                msg->ret = statbuf.st_size;
                LOGI("[%s][%d]%s len:%d\r\n", __func__, __LINE__, filename, msg->ret);
                ret = msg->ret;
            }
            break;

        case AIC_GET_FILECONTENT:
            {
                char *filename = (char *)msg->param1;
                uint8 *file_content = (uint8 *)msg->param2;
                int filelen = msg->param3;
                int fd = -1;

                fd = open(filename, O_RDONLY);
                if(fd <= 0)
                {
                    LOGE("[%s][%d]%s fail\r\n", __func__, __LINE__, filename);
                    break;
                }

                msg->ret = read(fd, file_content, filelen);
                close(fd);
                ret = msg->ret;
            }
            break;
    }

    return ret;
}

#if (CONFIG_SYS_CPU0 || CONFIG_SYS_CPU1)
AVDK_IPC_CHANNEL_REGISTER(aic_channel, IPC_ROUTE_CPU0_CPU1, aic_cpu1_callback, "cpu1");
#endif

void aic_init(void)
{

}

#elif (CONFIG_SYS_CPU0)
static uint32_t aic_cpu0_callback(uint8_t *data, uint32_t size, void *param, ipc_obj_t ipc_obj)
{
    app_message_t *msg = (app_message_t *)data;
    int ret = 0;

    switch(msg->cmd)
    {
        
    }

    return ret;
}

#if (CONFIG_SYS_CPU0 || CONFIG_SYS_CPU1)
AVDK_IPC_CHANNEL_REGISTER(aic_channel, IPC_ROUTE_CPU0_CPU1, aic_cpu0_callback, "cpu0");
#endif

void aic_init(void)
{

}

int aic_get_filelen(char *filename)
{
    app_message_t *msg = NULL;
    int ret = 0;
    char *filename_ptr = NULL;

    do{
        LOGD("[%s][%d]\r\n", __func__, __LINE__);
        msg = os_malloc(sizeof(app_message_t));
        if(!msg)
        {
            ret = BK_ERR_NO_MEM;
            break;
        }

        filename_ptr = os_malloc(os_strlen(filename) + 1);
        if(!filename_ptr)
        {
            os_free(msg);
            ret = BK_ERR_NO_MEM;
            break;
        }

        os_snprintf(filename_ptr, (os_strlen(filename) + 1), "%s", filename);
        msg->param1 = (uint32_t)filename_ptr;
        msg->cmd = AIC_GET_FILELEN;

        ret = avdk_ipc_send(&aic_channel, (void*)msg, sizeof(app_message_t), MIPC_CHAN_SEND_FLAG_SYNC, 0);
        ret = msg->ret;

        os_free(filename_ptr);
        os_free(msg);
    }while(0);

    return ret;
}

int aic_read_filecontent(char *filename, uint8 **file_content)
{
    int filelen = 0;
    bk_err_t ret = BK_FAIL;
    app_message_t *msg = NULL;
    uint8 *file_buff = NULL;
    char *filename_ptr = NULL;
    
    do{
        filelen = aic_get_filelen(filename);
        if(filelen <= 0)
        {
            LOGD("[%s][%d] get len fail\r\n", __func__, __LINE__);
            break;
        }

        file_buff = psram_malloc(filelen);
        if(!file_buff)
        {
            ret = BK_ERR_NO_MEM;
            break;
        }

        msg = os_malloc(sizeof(app_message_t));
        if(!msg)
        {
            psram_free(file_buff);
            ret = BK_ERR_NO_MEM;
            break;
        }

        filename_ptr = os_malloc(os_strlen(filename) + 1);
        if(!filename_ptr)
        {
            psram_free(file_buff);
            os_free(msg);
            ret = BK_ERR_NO_MEM;
            break;
        }

        os_snprintf(filename_ptr, (os_strlen(filename) + 1), "%s", filename);
        msg->param1 = (uint32_t)filename_ptr;
        msg->param2 = (uint32_t)file_buff;
        msg->param3 = filelen;
        msg->cmd = AIC_GET_FILECONTENT;
        ret = avdk_ipc_send(&aic_channel, (void*)msg, sizeof(app_message_t), MIPC_CHAN_SEND_FLAG_SYNC, 0);
        ret = msg->ret;  //len of the file
        os_free(msg);
        os_free(filename_ptr);

        if(ret <= 0)
        {
            psram_free(file_buff);
        }
        else
        {
            *file_content = file_buff;
        }
    }while(0);

    return ret;
}

#endif
#else
void aic_init(void)
{
}
#endif
