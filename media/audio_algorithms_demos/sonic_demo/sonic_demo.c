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
#include <modules/sonic.h>
#include "ff.h"
#include "diskio.h"
#include "cli.h"


#define FARME_LEN 1024*2

static int sampleRate = 0;
static int numChannels = 0;
static float speed = 2.0f;

static void cli_sonic_test_help(void)
{
    os_printf("sonic_test {8000|16000|32000|48000 1 xxx.pcm xxx.pcm speed}\n");
}

void cli_sonic_test_cmd(char *pcWriteBuffer, int xWriteBufferLen, int argc, char **argv)
{
    char in_file_name[50];
    char out_file_name[50];
    FIL file_in;
    FIL file_out;
    int16_t *in_addr = NULL;
    int16_t *out_addr = NULL;
    FRESULT fr;
    uint32 uiTemp = 0;
    uint32_t total_size = 0;
    bool file_empty_flag = false;
    sonicStream stream;
    int samplesWritten = 0;

    if (argc != 6)
    {
        cli_sonic_test_help();
        return;
    }

    sampleRate = os_strtoul(argv[1], NULL, 10);
    numChannels = os_strtoul(argv[2], NULL, 10);
    sprintf(in_file_name, "1:/%s", argv[3]);
    fr = f_open(&file_in, in_file_name, FA_OPEN_EXISTING | FA_READ);
    if (fr != FR_OK)
    {
        os_printf("open %s fail\n", in_file_name);
        return;
    }

    sprintf(out_file_name, "1:/%s", argv[4]);
    fr = f_open(&file_out, out_file_name, FA_CREATE_ALWAYS | FA_WRITE);
    if (fr != FR_OK)
    {
        os_printf("open %s fail\n", out_file_name);
        return;
    }
    speed = strtof(argv[5], NULL);

    in_addr = (int16_t *)os_malloc(FARME_LEN);
    out_addr = (int16_t *)os_malloc(FARME_LEN);
    if (in_addr != NULL && out_addr != NULL)
    {
        os_printf("malloc ok\n");
    }
    else
    {
        os_printf("malloc fail\n");
        return;
    }
    os_memset(in_addr, 0, FARME_LEN);
    os_memset(out_addr, 0, FARME_LEN);

    /* init audio resample */
    stream = sonicCreateStream(sampleRate, numChannels);
    sonicSetSpeed(stream, speed);
    sonicSetPitch(stream, 1.0f);
    sonicSetRate(stream, 1.0f);
    sonicSetVolume(stream, 1.0f);
    sonicSetQuality(stream, 0);

    total_size = f_size(&file_in);
    os_printf("total_size = %d\n", total_size);
    while (!file_empty_flag)
    {
        fr = f_read(&file_in, in_addr, FARME_LEN, &uiTemp);
        if (fr != FR_OK)
        {
            os_printf("read in data fail\n");
            break;
        }

        if (uiTemp == 0 || uiTemp < FARME_LEN)
        {
            file_empty_flag = true;
        }

        int res = sonicWriteShortToStream(stream, in_addr, FARME_LEN / numChannels / 2);
        if (res != 1)
        {
            os_printf("sonicWriteShortToStream fail, res:%d\n", res);
            break;
        }

        do
        {
            samplesWritten = sonicReadShortFromStream(stream, out_addr, FARME_LEN / numChannels / 2);
            if (samplesWritten > 0)
            {
                fr = f_write(&file_out, (void *)out_addr, samplesWritten * 2 * numChannels, &uiTemp);
                if (fr != FR_OK)
                {
                    os_printf("write output data %s fail\n", out_file_name);
                    break;
                }
            }
        }
        while (samplesWritten > 0);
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

    sonicDestroyStream(stream);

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

    os_printf("sonic test complete\n");

    os_printf("test finish\n");
}

#define SONIC_CMD_CNT (sizeof(s_sonic_commands) / sizeof(struct cli_command))
static const struct cli_command s_sonic_commands[] =
{
    {"sonic_test", "sonic_test {8000|16000|32000|48000 1 xxx.pcm xxx.pcm speed}", cli_sonic_test_cmd},
};

int cli_sonic_init(void)
{
    return cli_register_commands(s_sonic_commands, SONIC_CMD_CNT);
}

