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
#include <os/os.h>
#include <stdio.h>
#include <stdlib.h>
#include <modules/lc3_codec.h>
#include "ff.h"
#include "diskio.h"
#include "cli.h"



#define LC3_CODEC_BUFFER_SIZE            (9064)


static void cli_lc3_codec_help(void)
{
    os_printf("lc3_encoder_test {xxx.pcm xxx.lc3} \n");
    os_printf("lc3_decoder_test {xxx.lc3 xxx.pcm} \n");
}

void cli_lc3_encoder_test_cmd(char *pcWriteBuffer, int xWriteBufferLen, int argc, char **argv)
{
    char pcm_file_name[50];
    char out_encoder_file_name[50];

    FIL file_pcm;
    FIL file_encoder_out;
    uint8_t *pcm_data = NULL;
    uint8_t *out_encode_data = NULL;
    FRESULT fr;
    uint32 uiTemp = 0;
    uint32_t encoder_size = 0;
    uint32_t i = 0;
    lc3_enc_info_t lc3_enc_info = {0};

    os_memset(&lc3_enc_info, 0, sizeof(lc3_enc_info));

    if (argc != 3)
    {
        cli_lc3_codec_help();
        return;
    }

    sprintf(pcm_file_name, "1:/%s", argv[1]);
    fr = f_open(&file_pcm, pcm_file_name, FA_READ);
    if (fr != FR_OK)
    {
        os_printf("open %s fail \n", pcm_file_name);
        return;
    }

    sprintf(out_encoder_file_name, "1:/%s", argv[2]);
    fr = f_open(&file_encoder_out, out_encoder_file_name, FA_CREATE_ALWAYS | FA_WRITE);
    if (fr != FR_OK)
    {
        os_printf("open %s fail \n", out_encoder_file_name);
        return;
    }

    encoder_size = f_size(&file_pcm);
    os_printf("encoder_size = %d \n", encoder_size);


    lc3_enc_info.channel = 1;
    lc3_enc_info.frame_us = 10000;
    lc3_enc_info.frame_bytes = 100;
    lc3_enc_info.enc_srate_hz = 48000;
    lc3_enc_info.pcm_sbytes = 2;
    lc3_enc_info.frame_cnt = 1;

    lc3_enc_info.frame_samples = (lc3_enc_info.enc_srate_hz * lc3_enc_info.frame_us * lc3_enc_info.channel) / 1000000UL;
    lc3_enc_info.bitrate = (lc3_enc_info.frame_bytes * 8 * 1000000UL) / 10000;

    os_printf("channel: %d, interval: %d, samples: %d, per oct: %d, bitrate: %d, Hz: %d, pcm bytes: %d, cnt: %d\n",
              lc3_enc_info.channel,
              lc3_enc_info.frame_us,
              lc3_enc_info.frame_samples,
              lc3_enc_info.frame_bytes,
              lc3_enc_info.bitrate,
              lc3_enc_info.enc_srate_hz,
              lc3_enc_info.pcm_sbytes,
              lc3_enc_info.frame_cnt);

    uint8_t *work_buffer = os_malloc(LC3_CODEC_BUFFER_SIZE);
    if (work_buffer == NULL)
    {
        os_printf("malloc work_buffer fail \n");
        return;
    }

    lc3_encoder_init(&lc3_enc_info, (uint8_t *)work_buffer);

    pcm_data = os_malloc(lc3_enc_info.frame_samples * lc3_enc_info.pcm_sbytes);
    if (pcm_data == NULL)
    {
        os_printf("malloc pcm_data fail \n");
        return;
    }

    out_encode_data = os_malloc(lc3_enc_info.frame_bytes * lc3_enc_info.channel);
    if (out_encode_data == NULL)
    {
        os_printf("malloc out_encode_data fail \n");
        return;
    }

    for (i = 0; i < encoder_size / (lc3_enc_info.frame_samples * lc3_enc_info.pcm_sbytes); i++)
    {
        fr = f_read(&file_pcm, pcm_data, lc3_enc_info.frame_samples * lc3_enc_info.pcm_sbytes, &uiTemp);
        if (fr != FR_OK)
        {
            os_printf("read pcm file fail \n");
            break;
        }

        //GPIO_UP(32);
        lc3_encoder_proc(&lc3_enc_info, (uint8_t *)pcm_data, out_encode_data);
        //GPIO_DOWN(32);

        /* avoid to trigger watchdog */
        rtos_delay_milliseconds(10);

        fr = f_write(&file_encoder_out, (void *)out_encode_data, lc3_enc_info.frame_bytes * lc3_enc_info.channel, &uiTemp);
        if (fr != FR_OK)
        {
            os_printf("write output data %s fail \n", out_encoder_file_name);
            break;
        }
    }

    os_free(pcm_data);
    os_free(out_encode_data);
    os_free(work_buffer);

    fr = f_close(&file_encoder_out);
    if (fr != FR_OK)
    {
        os_printf("close out file %s fail \n", out_encoder_file_name);
        return;
    }
    fr = f_close(&file_pcm);
    if (fr != FR_OK)
    {
        os_printf("close out file %s fail \n", pcm_file_name);
        return;
    }
    os_printf("encoder test complete \n");

    os_printf("test finish \n");
}

void cli_lc3_decoder_test_cmd(char *pcWriteBuffer, int xWriteBufferLen, int argc, char **argv)
{
    char lc3_file_name[50];
    char out_decoder_file_name[50];

    FIL file_lc3;
    FIL file_decoder_out;
    uint8_t *lc3_data = NULL;
    uint8_t *out_decode_data = NULL;
    FRESULT fr;
    uint32 uiTemp = 0;
    uint32_t decoder_size = 0;
    uint32_t i = 0;
    lc3_dec_info_t lc3_dec_info = {0};

    os_memset(&lc3_dec_info, 0, sizeof(lc3_dec_info));

    if (argc != 3)
    {
        cli_lc3_codec_help();
        return;
    }

    sprintf(lc3_file_name, "1:/%s", argv[1]);
    fr = f_open(&file_lc3, lc3_file_name, FA_READ);
    if (fr != FR_OK)
    {
        os_printf("open %s fail \n", lc3_file_name);
        return;
    }

    sprintf(out_decoder_file_name, "1:/%s", argv[2]);
    fr = f_open(&file_decoder_out, out_decoder_file_name, FA_CREATE_ALWAYS | FA_WRITE);
    if (fr != FR_OK)
    {
        os_printf("open %s fail \n", out_decoder_file_name);
        return;
    }

    decoder_size = f_size(&file_lc3);
    os_printf("decoder_size = %d \n", decoder_size);

    lc3_dec_info.channel = 1;
    lc3_dec_info.frame_us = 10000;
    lc3_dec_info.frame_bytes = 100;
    lc3_dec_info.dec_srate_hz = 48000;
    lc3_dec_info.pcm_sbytes = 2;
    lc3_dec_info.frame_cnt = 1;

    lc3_dec_info.frame_samples = (lc3_dec_info.dec_srate_hz * lc3_dec_info.frame_us * lc3_dec_info.channel) / 1000000UL;
    lc3_dec_info.bitrate = (lc3_dec_info.frame_bytes * 8 * 1000000UL) / 10000;

    os_printf("channel: %d, interval: %d, samples: %d, per oct: %d, bitrate: %d, Hz: %d, pcm bytes: %d, cnt: %d\n",
              lc3_dec_info.channel,
              lc3_dec_info.frame_us,
              lc3_dec_info.frame_samples,
              lc3_dec_info.frame_bytes,
              lc3_dec_info.bitrate,
              lc3_dec_info.dec_srate_hz,
              lc3_dec_info.pcm_sbytes,
              lc3_dec_info.frame_cnt);

    uint8_t *work_buffer = os_malloc(LC3_CODEC_BUFFER_SIZE);
    if (work_buffer == NULL)
    {
        os_printf("malloc work_buffer fail \n");
        return;
    }

    lc3_decoder_init(&lc3_dec_info, (uint8_t *)work_buffer);

    lc3_data = os_malloc(lc3_dec_info.frame_bytes * lc3_dec_info.channel);
    if (lc3_data == NULL)
    {
        os_printf("malloc lc3_data fail \n");
        return;
    }

    out_decode_data = os_malloc(lc3_dec_info.frame_samples * lc3_dec_info.pcm_sbytes);
    if (out_decode_data == NULL)
    {
        os_printf("malloc out_decode_data fail \n");
        return;
    }

    for (i = 0; i < decoder_size / lc3_dec_info.frame_bytes; i++)
    {
        fr = f_read(&file_lc3, lc3_data, lc3_dec_info.frame_bytes * lc3_dec_info.channel, &uiTemp);
        if (fr != FR_OK)
        {
            os_printf("read lc3 file fail \n");
            break;
        }

        //GPIO_UP(32);
        lc3_decoder_proc(&lc3_dec_info, (uint8_t *)lc3_data, out_decode_data);
        //GPIO_DOWN(32);

        /* avoid to trigger watchdog */
        rtos_delay_milliseconds(10);

        fr = f_write(&file_decoder_out, (void *)out_decode_data, lc3_dec_info.frame_samples * lc3_dec_info.pcm_sbytes, &uiTemp);
        if (fr != FR_OK)
        {
            os_printf("write output data %s fail \n", out_decoder_file_name);
            break;
        }
    }

    os_free(lc3_data);
    os_free(out_decode_data);
    os_free(work_buffer);

    fr = f_close(&file_decoder_out);
    if (fr != FR_OK)
    {
        os_printf("close out file %s fail \n", out_decoder_file_name);
        return;
    }
    fr = f_close(&file_lc3);
    if (fr != FR_OK)
    {
        os_printf("close out file %s fail \n", lc3_file_name);
        return;
    }
    os_printf("decoder test complete \n");

    os_printf("test finish \n");
}

#define LC3_CODEC_CMD_CNT (sizeof(s_lc3_codec_commands) / sizeof(struct cli_command))
static const struct cli_command s_lc3_codec_commands[] =
{
    {"lc3_encoder_test", "lc3_encoder_test {xxx.pcm xxx.lc3}", cli_lc3_encoder_test_cmd},
    {"lc3_decoder_test", "lc3_decoder_test {xxx.lc3 xxx.pcm}", cli_lc3_decoder_test_cmd},
};

int cli_lc3_codec_init(void)
{
    return cli_register_commands(s_lc3_codec_commands, LC3_CODEC_CMD_CNT);
}

