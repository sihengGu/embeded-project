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


#include <os/mem.h>
#include <os/str.h>
#include <os/os.h>
#include "sys_driver.h"
#include "sbc_driver.h"
#include <driver/sbc.h>
#include <driver/sbc_types.h>
#include "ff.h"
#include "diskio.h"
#include "cli.h"


static void cli_sbc_decoder_help(void)
{
    os_printf("sbc_decoder_test {xxx.sbc xxx.pcm} \n");
}

void cli_sbc_decoder_test_cmd(char *pcWriteBuffer, int xWriteBufferLen, int argc, char **argv)
{
    char sbc_file_name[50];
    char pcm_file_name[50];

    FIL file_sbc;
    FIL file_pcm;
    FRESULT fr;
    uint32 uiTemp = 0;
    uint8_t sbc_info[4];
    //uint8_t sbc_pcm_length = 0;
    //uint8_t sbc_sample_rate_index = 0;
    uint8_t sbc_blocks, sbc_subbands, sbc_bitpool, sbc_channel_mode, sbc_channel_number;
    sbcdecodercontext_t sbc_decoder;
    uint8_t *sbc_data_buffer = NULL;
    uint32_t frame_length = 0;

    if (argc != 3)
    {
        cli_sbc_decoder_help();
        return;
    }

    sprintf(sbc_file_name, "1:/%s", argv[1]);
    fr = f_open(&file_sbc, sbc_file_name, FA_READ);
    if (fr != FR_OK)
    {
        os_printf("open %s fail \n", sbc_file_name);
        return;
    }

    sprintf(pcm_file_name, "1:/%s", argv[2]);
    fr = f_open(&file_pcm, pcm_file_name, FA_CREATE_ALWAYS | FA_WRITE);
    if (fr != FR_OK)
    {
        os_printf("open %s fail \n", pcm_file_name);
        return;
    }

    os_printf("sbc_decoder_test start \n");
    bk_sbc_decoder_init(&sbc_decoder);

    fr = f_read(&file_sbc, (void *)sbc_info, 4, &uiTemp);
    if (fr == FR_OK)
    {
        if (sbc_info[0] == SBC_SYNCWORD)
        {
            sbc_blocks = (((sbc_info[1] >> 4) & 0x03) + 1) << 2;
            sbc_subbands = ((sbc_info[1] & 0x01) + 1) << 2;
            sbc_bitpool = sbc_info[2];
            sbc_channel_mode = (sbc_info[1] >> 2) & 0x03;
            //sbc_sample_rate_index = (sbc_info[1] >> 6) & 0x03;
        }
        else if (sbc_info[0] == MSBC_SYNCWORD)
        {
            sbc_blocks = 15;
            if (sbc_info[1] || sbc_info[2])
            {
                //sbc_sample_rate_index = (sbc_info[1] >> 6) & 0x03;
                sbc_channel_mode = (sbc_info[1] >> 2) & 0x03;
                sbc_subbands = ((sbc_info[1] & 0x01) + 1) << 2;
                sbc_bitpool = sbc_info[2];
            }
            else
            {
                //sbc_sample_rate_index = 0;
                sbc_channel_mode = 0;
                sbc_subbands = 8;
                sbc_bitpool = 26;
            }
        }
        else
        {
            os_printf("Not find syncword, valid sbc file \n");
            return;
        }

        sbc_channel_number = (sbc_channel_mode == SBC_CHANNEL_MODE_MONO) ? 1 : 2;
        //sbc_pcm_length = sbc_blocks * sbc_subbands;

        frame_length = 4 + ((4 * sbc_subbands * sbc_channel_number) >> 3);
        if (sbc_channel_mode < 2)
        {
            frame_length += ((uint32_t)sbc_blocks * (uint32_t)sbc_channel_number * (uint32_t)sbc_bitpool + 7) >> 3;
        }
        else
        {
            frame_length += ((sbc_channel_mode == SBC_CHANNEL_MODE_JOINT_STEREO) * sbc_subbands + sbc_blocks * ((uint32_t)sbc_bitpool) + 7) >> 3;
        }
        f_lseek(&file_sbc, 0);
    }
    else
    {
        os_printf("read sbc info fail \n");
        return;
    }

    sbc_data_buffer = os_malloc(frame_length);
    if (sbc_data_buffer == NULL)
    {
        os_printf("sbc data buffer malloc fail \n");
        return;
    }

    while (1)
    {
        /* read data from file */
        fr = f_read(&file_sbc, (void *)sbc_data_buffer, frame_length, &uiTemp);
        if (fr != FR_OK)
        {
            os_printf("write %s fail \n", sbc_file_name);
        }

        if (uiTemp < frame_length)
        {
            os_printf("the %s is empty \n", sbc_file_name);
            break;
        }

        bk_sbc_decoder_frame_decode(&sbc_decoder, sbc_data_buffer, frame_length);
        fr = f_write(&file_pcm, (void *)sbc_decoder.pcm_sample, sbc_decoder.pcm_length * 2 * sbc_decoder.channel_number, &uiTemp);
        if (fr != FR_OK)
        {
            os_printf("write output data %s fail \n", pcm_file_name);
            break;
        }

        /* avoid to trigger watchdog */
        rtos_delay_milliseconds(4);
    }

    fr = f_close(&file_pcm);
    if (fr != FR_OK)
    {
        os_printf("close out file %s fail \n", pcm_file_name);
        return;
    }
    fr = f_close(&file_sbc);
    if (fr != FR_OK)
    {
        os_printf("close out file %s fail \n", sbc_file_name);
        return;
    }
    os_printf("decoder test complete \n");

    os_printf("test finish \n");
}


#define SBC_DEC_CMD_CNT (sizeof(s_sbc_dec_commands) / sizeof(struct cli_command))
static const struct cli_command s_sbc_dec_commands[] =
{
    {"sbc_decoder_test", "sbc_decoder_test {xxx.sbc xxx.pcm}", cli_sbc_decoder_test_cmd},
};

int cli_sbc_decode_init(void)
{
    return cli_register_commands(s_sbc_dec_commands, SBC_DEC_CMD_CNT);
}

