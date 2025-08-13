#ifndef __APP_IPC_COMMAND_H_
#define __APP_IPC_COMMAND_H_

typedef enum{
    AIC_GET_FILELEN,          //获取文件长度
    AIC_GET_FILECONTENT,      //获取整个文件内容

    
}APP_IPC_CMD_E;

typedef struct{
    uint32_t cmd;
    uint32_t param1;
    uint32_t param2;
    uint32_t param3;
    uint32_t param4;
    int32    ret;
}app_message_t;

#if (CONFIG_SYS_CPU0)
int aic_get_filelen(char *filename);
int aic_read_filecontent(char *filename, uint8 **file_content);
#endif
void aic_init(void);


#endif
