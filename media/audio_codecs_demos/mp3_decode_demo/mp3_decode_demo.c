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

#include "cli.h"

#include <os/os.h>
#include <os/mem.h>
#include <os/str.h>
#include <stdio.h>
#include "sys_driver.h"
#include <modules/mp3dec.h>
#include "ff.h"
#include "diskio.h"


#define PCM_SIZE_MAX        (MAX_NSAMP * MAX_NCHAN * MAX_NGRAN)


HMP3Decoder hMP3Decoder;
MP3FrameInfo mp3FrameInfo;
unsigned char *readBuf;
int bytesLeft = 0;
short *output;
FIL mp3file;
FIL pcmfile;
static char mp3_file_name[50];
static char pcm_file_name[50];

static void cli_mp3_decoder_help(void)
{
    os_printf("mp3_decoder_test {xx.mp3 xx.pcm} \n");
}

static void mp3_decode(void)
{
    bk_err_t ret = BK_OK;

    FRESULT fr;
    uint32 uiTemp = 0;
    uint32 uiTemp2 = 0;
    int offset = 0;
    unsigned char *readptr = readBuf;

    while (1)
    {
        if (bytesLeft < MAINBUF_SIZE)
        {
            os_memmove(readBuf, readptr, bytesLeft);
            //os_printf("mp3file bytesLeft = %d\n", bytesLeft);
            fr = f_read(&mp3file, (void *)(readBuf + bytesLeft), MAINBUF_SIZE - bytesLeft, &uiTemp);
            if (fr != FR_OK)
            {
                os_printf("read %s fail\n", mp3_file_name);
                return;
            }

            if ((uiTemp == 0) && (bytesLeft == 0))
            {
                os_printf("uiTemp = 0 and bytesLeft = 0\n");
                return;
            }

            bytesLeft = bytesLeft + uiTemp;
            readptr = readBuf;
        }

        offset = MP3FindSyncWord(readptr, bytesLeft);
        //os_printf("MP3FindSyncWord offset = %d\n", offset);

        if (offset < 0)
        {
            os_printf("MP3FindSyncWord not find\n");
            bytesLeft = 0;
        }
        else
        {
            readptr += offset;
            bytesLeft -= offset;

            ret = MP3Decode(hMP3Decoder, &readptr, &bytesLeft, output, 0);
            if (ret != ERR_MP3_NONE)
            {
                os_printf("MP3Decode failed, code is %d\n", ret);
                return;
            }

            fr = f_write(&pcmfile, (void *)output, mp3FrameInfo.outputSamps * 2, &uiTemp2);
            if (fr != FR_OK)
            {
                os_printf("write pcm file fail\n");
                return;
            }

            /* avoid to trigger watchdog */
            rtos_delay_milliseconds(10);

            MP3GetLastFrameInfo(hMP3Decoder, &mp3FrameInfo);
            //os_printf("Bitrate: %d kb/s, Samprate: %d\n", (mp3FrameInfo.bitrate) / 1000, mp3FrameInfo.samprate);
            //os_printf("Channel: %d, Version: %d, Layer: %d\n", mp3FrameInfo.nChans, mp3FrameInfo.version, mp3FrameInfo.layer);
            //os_printf("OutputSamps: %d\n", mp3FrameInfo.outputSamps);
        }
    }
}

void cli_mp3_decoder_test_cmd(char *pcWriteBuffer, int xWriteBufferLen, int argc, char **argv)
{
    FRESULT fr;
    uint32 uiTemp = 0;
    char tag_header[10];
    int tag_size = 0;

    readBuf = os_malloc(MAINBUF_SIZE);
    if (readBuf == NULL)
    {
        os_printf("readBuf malloc fail\n");
        return;
    }

    output = os_malloc(PCM_SIZE_MAX * 2);
    if (output == NULL)
    {
        os_free(readBuf);
        os_printf("outBuf malloc failed\n");
        return;
    }

    if (argc != 3)
    {
        cli_mp3_decoder_help();
        return;
    }

    os_printf("start audio mp3 decode test\n");

    hMP3Decoder = MP3InitDecoder();
    if (hMP3Decoder == 0)
    {
        os_free(readBuf);
        os_free(output);
        os_printf("hMP3Decoder malloc fail\n");
        return;
    }

    os_printf("MP3InitDecoder init ok\n");

    /*open file to read mp3 data */
    sprintf(mp3_file_name, "%d:/%s", DISK_NUMBER_SDIO_SD, argv[1]);
    fr = f_open(&mp3file, mp3_file_name, FA_OPEN_EXISTING | FA_READ);
    if (fr != FR_OK)
    {
        MP3FreeDecoder(hMP3Decoder);
        os_free(readBuf);
        os_free(output);
        os_printf("open %s fail\n", mp3_file_name);
        return;
    }
    os_printf("mp3 file open ok\n");

    sprintf(pcm_file_name, "%d:/%s", DISK_NUMBER_SDIO_SD, argv[2]);
    fr = f_open(&pcmfile, pcm_file_name, FA_CREATE_ALWAYS | FA_WRITE);
    if (fr != FR_OK)
    {
        os_printf("open %s fail\n", pcm_file_name);
        return;
    }
    os_printf("pcm file open ok\n");

    fr = f_read(&mp3file, (void *)tag_header, 10, &uiTemp);
    if (fr != FR_OK)
    {
        os_printf("read %s fail\n", mp3_file_name);
        return;
    }
    os_printf("mp3file read ok\n");

    if (os_memcmp(tag_header, "ID3", 3) == 0)
    {
        tag_size = ((tag_header[6] & 0x7F) << 21) | ((tag_header[7] & 0x7F) << 14) | ((tag_header[8] & 0x7F) << 7) | (tag_header[9] & 0x7F);
        os_printf("tag_size = %d\n", tag_size);
        f_lseek(&mp3file, tag_size + 10);
        os_printf("tag_header has found\n");
    }
    else
    {
        os_printf("tag_header not found\n");
        f_lseek(&mp3file, 0);
    }

    mp3_decode();

    fr = f_close(&pcmfile);
    if (fr != FR_OK)
    {
        os_printf("close %s fail\n", pcm_file_name);
        return;
    }

    os_printf("stop decode\n");

    MP3FreeDecoder(hMP3Decoder);
    os_free(readBuf);
    os_free(output);

    /* close mp3 file */
    fr = f_close(&mp3file);
    if (fr != FR_OK)
    {
        os_printf("close %s fail\n", mp3_file_name);
        return;
    }

    os_printf("decode mp3 to pcm complete\n");
}


#define MP3_DEC_CMD_CNT (sizeof(s_mp3_dec_commands) / sizeof(struct cli_command))
static const struct cli_command s_mp3_dec_commands[] =
{
    {"mp3_decoder_test", "mp3_decoder_test {xx.mp3 xx.pcm}", cli_mp3_decoder_test_cmd},
};

int cli_mp3_decode_init(void)
{
    return cli_register_commands(s_mp3_dec_commands, MP3_DEC_CMD_CNT);
}

