#include "os/os.h"

#if (CONFIG_SYS_CPU1)
#include "lvgl.h"
#include "os/mem.h"
#include <components/bk_lcd.h>
#include <soc/mapping.h>
#include <components/media_types.h>
#include "modules/jpeg_decode_sw.h"
#include "driver/psram.h"
#include "app_ipc_command.h"
#include "bk_posix.h"

static s32 _dec_img(frame_buffer_t *jpeg_frame, lv_img_dsc_t *img_dst)
{
    s32 ret = BK_FAIL;
    sw_jpeg_dec_res_t result;
    int flag = 0;

    do{
        ret = bk_jpeg_get_img_info(jpeg_frame->length, jpeg_frame->frame, &result);
        if (ret != BK_OK)
        {
            bk_printf("[%s][%d] get img info fail:%d\r\n", __FUNCTION__, __LINE__, ret);
            ret = BK_FAIL;
            break;
        }

        img_dst->header.w = result.pixel_x;
        img_dst->header.h = result.pixel_y;
        img_dst->data_size = img_dst->header.w*img_dst->header.h*2;
        if(img_dst->data == NULL)
        {
            img_dst->data = psram_malloc(img_dst->data_size);
            if(!img_dst->data)
            {
                bk_printf("[%s][%d] malloc psram size %d fail\r\n", __FUNCTION__, __LINE__, img_dst->data_size);
                ret = BK_ERR_NO_MEM;
                break;
            }

            flag = 1;
        }

        ret = bk_jpeg_dec_sw_start(JPEGDEC_BY_FRAME, jpeg_frame->frame, (uint8_t *)img_dst->data, jpeg_frame->length, img_dst->data_size, (sw_jpeg_dec_res_t *)&result);
        if (ret != BK_OK)
        {
            bk_printf("[%s][%d] sw decoder error\r\n", __FUNCTION__, __LINE__);
            if(flag)
            {
                psram_free((void *)img_dst->data);
                img_dst->data = NULL;
            }
            break;
        }

        img_dst->header.always_zero = 0;
        img_dst->header.cf = LV_IMG_CF_TRUE_COLOR;
    }while(0);

    return ret;
}

bk_err_t _read_file_to_mem(char *filename, uint32* paddr)
{
    uint8 *sram_addr = NULL;
    uint32 once_read_len = 1024*2;
    int fd = -1;
    int read_len = 0;
    bk_err_t ret = BK_FAIL;

    do{
        fd = open(filename, O_RDONLY);
        if(fd < 0)
        {
            bk_printf("[%s][%d] open fail:%s\r\n", __FUNCTION__, __LINE__, filename);
            ret = BK_FAIL;
            break;
        }

        sram_addr = os_malloc(once_read_len);
        if (sram_addr == NULL) {
            bk_printf("[%s][%d] malloc fail\r\n", __FUNCTION__, __LINE__);
            ret = BK_FAIL;
            break;
        }

        while(1)
        {
            read_len = read(fd, sram_addr, once_read_len);
            if(read_len < 0)
            {
                bk_printf("[%s][%d] read file fail.\r\n", __FUNCTION__, __LINE__);
                ret= BK_FAIL;
                break;
            }
            
            if (read_len == 0)
            {
                //bk_printf("[%s][%d] read file complete.\r\n", __FUNCTION__, __LINE__);
                ret = BK_OK;
                break;
            }
            
            if(once_read_len != read_len)
            {
                if (read_len % 4)
                {
                    read_len = (read_len / 4 + 1) * 4;
                }
                bk_psram_word_memcpy(paddr, sram_addr, read_len);
            }
            else
            {
                bk_psram_word_memcpy(paddr, sram_addr, once_read_len);
                paddr += (once_read_len/4);
            }
        }
    }while(0);

    if(sram_addr)
    {
        os_free(sram_addr);
    }

    if(fd > 0)
    {
        close(fd);
    }

    return ret;
}

bk_err_t _read_filelen(char *filename)
{
    int ret = BK_FAIL;
    struct stat statbuf;
    
    do{
        if(!filename)
        {
            bk_printf("[%s][%d]param is null.\r\n", __FUNCTION__, __LINE__);
            ret = BK_ERR_PARAM;
            break;
        }
        
        ret = stat(filename, &statbuf);
        if(BK_OK != ret)
        {
            bk_printf("[%s][%d] sta fail:%s\r\n", __FUNCTION__, __LINE__, filename);
            break;
        }

        ret = statbuf.st_size;
        bk_printf("[%s][%d] %s size:%d\r\n", __FUNCTION__, __LINE__, filename, ret);
    }while(0);

    return ret;
}

static frame_buffer_t *_read_file(char *file_name)
{
    frame_buffer_t *jpeg_frame = NULL;
    int file_len = 0;
    int ret = 0;

    do{
        file_len = _read_filelen(file_name);
        if(file_len <= 0)
        {
            bk_printf("[%s][%d] %s don't exit in fatfs\r\n", __FUNCTION__, __LINE__, file_name);
            break;
        }

        jpeg_frame = os_malloc(sizeof(frame_buffer_t));
        if(!jpeg_frame)
        {
            bk_printf("[%s][%d] malloc fail\r\n", __FUNCTION__, __LINE__);
            break;
        }

        memset(jpeg_frame, 0, sizeof(frame_buffer_t));
        jpeg_frame->frame = psram_malloc(file_len);
        jpeg_frame->length = file_len;
        if(!jpeg_frame->frame)
        {
            os_free(jpeg_frame);
            jpeg_frame = NULL;
            bk_printf("[%s][%d] psram malloc fail\r\n", __FUNCTION__, __LINE__);
            break;
        }

        ret = _read_file_to_mem((char *)file_name, (uint32 *)jpeg_frame->frame);
        if(BK_OK != ret)
        {
            psram_free(jpeg_frame->frame);
            jpeg_frame->frame = NULL;

            os_free(jpeg_frame);
            jpeg_frame = NULL;
        }
    }while(0);

    return jpeg_frame;
}

static s32 _dec_img_file(char *file_name, lv_img_dsc_t *img_dst)
{
    int ret = BK_FAIL;
    frame_buffer_t *jpeg_frame = NULL;

    do{
        jpeg_frame = _read_file(file_name);
        if (jpeg_frame == NULL)
        {
            ret = BK_FAIL;
            break;
        }
        
        ret = _dec_img(jpeg_frame, img_dst);
        if(BK_OK == ret)
        {
            bk_printf("[%s][%d] decode success, width:%d, height:%d, size:%d\r\n", 
                            __FUNCTION__, __LINE__,
                            img_dst->header.w, img_dst->header.h, img_dst->data_size);
        }
    }while(0);

    if (jpeg_frame)
    {
        if(jpeg_frame->frame)
        {
            psram_free(jpeg_frame->frame);
            jpeg_frame->frame = NULL;
        }
        
        os_free(jpeg_frame);
        jpeg_frame = NULL;
    }

    return ret;
}

/**
 * @brief load jpg file from sd card, and store data in img_dst
 * @param[in] filename: only filename
 * @param[in] img_dst: if the data of img_dst is NULL, will use memory of psram_malloc, so when you don't use, should free this ram
 * @retval  BK_OK:success
 * @retval  <0: decode fail or file don't exit in sd
 */
s32 jpg_img_load(char *filename, lv_img_dsc_t *img_dst)
{
    int ret = BK_FAIL;
    
    do{
        if(!filename || !img_dst)
        {
            ret = BK_ERR_NULL_PARAM;
            break;
        }

        bk_jpeg_dec_sw_init(NULL, 0);
        jd_set_format(JD_FORMAT_RGB565);
        ret = _dec_img_file(filename, img_dst);
        jd_set_format(JD_FORMAT_VYUY);
        bk_jpeg_dec_sw_deinit();
    }while(0);

    return ret;
}

void jpg_img_unload(lv_img_dsc_t *img_dst)
{
    psram_free((void *)img_dst->data);
    img_dst->data = NULL;
}
#endif

