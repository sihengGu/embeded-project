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
#include <modules/audio_vad.h>
#include "ff.h"
#include "diskio.h"
#include "cli.h"


#define FARME_SIZE 320

static void cli_vad_test_help(void)
{
    os_printf("aud_vad_test {8000|16000|32000|48000 xxx.pcm}\n");
}

void cli_vad_test_cmd(char *pcWriteBuffer, int xWriteBufferLen, int argc, char **argv)
{
    char in_file_name[50];
    FIL file_in;
    int16_t *in_addr = NULL;
    FRESULT fr;
    uint32 uiTemp = 0;
    uint32_t rsp_size = 0;

    bk_err_t ret = BK_OK;
    int result = 0;
    int samp_rate = 0;

    if (argc != 3)
    {
        cli_vad_test_help();
        return;
    }

    samp_rate = os_strtoul(argv[1], NULL, 10);
    sprintf(in_file_name, "1:/%s", argv[2]);
    fr = f_open(&file_in, in_file_name, FA_OPEN_EXISTING | FA_READ);
    if (fr != FR_OK)
    {
        os_printf("open %s fail\n", in_file_name);
        return;
    }

    /* init audio vad */
    ret = bk_aud_vad_init(FARME_SIZE / 2, samp_rate);
    if (ret != BK_OK)
    {
        os_printf("init vad fail\n");
        return;
    }

    in_addr = (int16_t *)os_malloc(FARME_SIZE);
    if (in_addr != NULL)
    {
        os_printf("malloc ok\n");
    }
    else
    {
        os_printf("malloc fail\n");
        return;
    }
    os_memset(in_addr, 0, FARME_SIZE);

    rsp_size = f_size(&file_in);
    os_printf("rsp_size = %d\n", rsp_size);
    while (1)
    {
        fr = f_read(&file_in, in_addr, FARME_SIZE, &uiTemp);
        if (fr != FR_OK)
        {
            os_printf("read in data fail\n");
            break;
        }

        if (uiTemp == 0 || uiTemp < FARME_SIZE)
        {
            break;
        }

        result = bk_aud_vad_process(in_addr);
        if (result == 1)
        {
            os_printf("speech\n");
        }
        else if (result == 0)
        {
            os_printf("noise/silence\n");
        }
        else if (result == BK_FAIL)
        {
            os_printf("bk_aud_vad_process fail %d\n", result);
            break;
        }
    }

    os_printf("break while\n");

    fr = f_close(&file_in);
    if (fr != FR_OK)
    {
        os_printf("close out file %s fail\n", in_file_name);
        return;
    }

    bk_aud_vad_deinit();

    os_printf("vad test complete\n");

    os_printf("test finish\n");
}

#define VAD_CMD_CNT (sizeof(s_vad_commands) / sizeof(struct cli_command))
static const struct cli_command s_vad_commands[] =
{
    {"vad_test", "vad_test {8000|16000|32000|48000 xxx.pcm}", cli_vad_test_cmd},
};

int cli_vad_init(void)
{
    return cli_register_commands(s_vad_commands, VAD_CMD_CNT);
}

