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
#include <os/str.h>
#include <os/mem.h>
#include <stdio.h>
#include <stdlib.h>
#include <modules/src.h>
#include "ff.h"
#include "diskio.h"
#include <modules/pm.h>
#include "cli.h"


#define BLOCK_SIZE    (128)
#define FRAME_SIZE_IN    (128)
#define FARME_LEN_IN    (FRAME_SIZE_IN * 4)


static void cli_src_test_help(void)
{
    os_printf("cli_src_test_cmd {xxx.pcm xxx.pcm 44.1to48|48to44.1}\n");
}

/* Sample Rate Conversion: 48K dual channel 16bit -> 44.1K dual channel 16bit */
void cli_src_test_cmd(char *pcWriteBuffer, int xWriteBufferLen, int argc, char **argv)
{
    char in_file_name[50];
    char out_file_name[50];
    FIL file_in;
    FIL file_out;
    int16_t *in_addr = NULL;
    int16_t *out_addr = NULL;
    FRESULT fr;
    uint32 uiTemp = 0;
    uint32_t file_total_size = 0;
    bool file_empty_flag = false;

    SRCContext *src = NULL;
    uint32_t rsid = SRC_ID_U147D160;
    bk_err_t ret = BK_OK;
    int32_t ch;
    int32_t pcm_sbits;
    int32_t frame_size_out = 0;

    if (argc != 4)
    {
        cli_src_test_help();
        return;
    }

    /* set cpu frequency to 320MHz */
    //bk_pm_module_vote_cpu_freq(PM_DEV_ID_PSRAM, PM_CPU_FRQ_320M);

    ch = 2;
    pcm_sbits = 16;

    sprintf(in_file_name, "1:/%s", argv[1]);
    fr = f_open(&file_in, in_file_name, FA_OPEN_EXISTING | FA_READ);
    if (fr != FR_OK)
    {
        os_printf("open %s fail\n", in_file_name);
        return;
    }

    sprintf(out_file_name, "1:/%s", argv[2]);
    fr = f_open(&file_out, out_file_name, FA_CREATE_ALWAYS | FA_WRITE);
    if (fr != FR_OK)
    {
        os_printf("open %s fail\n", out_file_name);
        return;
    }

    if (os_strcmp(argv[3], "44.1to48") == 0)
    {
        rsid = SRC_ID_U160D147;
    }
    else
    {
        rsid = SRC_ID_U147D160;
    }

    int32_t src_malloc_size = src_size(rsid, BLOCK_SIZE, ch);
    src = (SRCContext *)os_malloc(src_malloc_size);
    if (src == NULL)
    {
        os_printf("os_malloc src: %d fail\n", src_malloc_size);
        return;
    }
    os_printf("src size: %d\n", src_malloc_size);

    /* init audio resample */
    ret = src_init(src, rsid, BLOCK_SIZE, ch);
    if (ret != BK_OK)
    {
        os_printf("init src fail\n");
        return;
    }

    in_addr = (int16_t *)os_malloc(FARME_LEN_IN);
    out_addr = (int16_t *)os_malloc(FARME_LEN_IN * 2);
    if (in_addr == NULL || out_addr == NULL)
    {
        os_printf("malloc fail\n");
        return;
    }
    os_memset(in_addr, 0, FARME_LEN_IN);
    os_memset(out_addr, 0, FARME_LEN_IN);

    file_total_size = f_size(&file_in);
    os_printf("file_total_size = %d\n", file_total_size);
    while (!file_empty_flag)
    {
        fr = f_read(&file_in, in_addr, FARME_LEN_IN, &uiTemp);
        if (fr != FR_OK)
        {
            os_printf("read in data fail\n");
            break;
        }

        if (uiTemp == 0 || uiTemp < FARME_LEN_IN)
        {
            file_empty_flag = true;
            break;
        }

        frame_size_out = src_exec_ex(src, (void *)in_addr, pcm_sbits, (void *)out_addr, pcm_sbits, FRAME_SIZE_IN);
        if (frame_size_out <= 0)
        {
            os_printf("src_exec_ex fail\n");
            break;
        }

        fr = f_write(&file_out, (void *)out_addr, frame_size_out * 4, &uiTemp);
        if (fr != FR_OK)
        {
            os_printf("write output data %s fail\n", out_file_name);
            break;
        }
    }

    fr = f_close(&file_out);
    if (fr != FR_OK)
    {
        os_printf("close out file %s fail\n", out_file_name);
        return;
    }

    fr = f_close(&file_in);
    if (fr != FR_OK)
    {
        os_printf("close out file %s fail\n", in_file_name);
        return;
    }

    if (in_addr)
    {
        os_free(in_addr);
        in_addr = NULL;
    }
    if (out_addr)
    {
        os_free(out_addr);
        out_addr = NULL;
    }

    if (src)
    {
        os_free(src);
        src = NULL;
    }

    os_printf("src test complete\n");
}


#define SRC_CMD_CNT (sizeof(s_src_commands) / sizeof(struct cli_command))
static const struct cli_command s_src_commands[] =
{
    {"src_test", "src_test {xxx.pcm xxx.pcm 44.1to48|48to44.1}", cli_src_test_cmd},
};

int cli_src_init(void)
{
    return cli_register_commands(s_src_commands, SRC_CMD_CNT);
}

