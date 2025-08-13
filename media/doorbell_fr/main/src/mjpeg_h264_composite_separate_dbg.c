#include <os/os.h>
#include <os/mem.h>

#include "facial_recognition.h"

#include <components/media_types.h>

#include <components/bk_uvc_camera.h>

#include <components/frame_buffer.h>

#include <driver/h264_types.h>

#if (CONFIG_AIWA_SEPARATE_H264)
static uvc_separate_config_t uvc_separate_packet_cb;
static bk_uvc_callback_t s_uvc_callback = {0};
frame_buffer_t *curr_frame_buffer_h264;

typedef struct {
    uint32_t l_app7;
    uint32_t l_app8;
    uint32_t l_app9;
}dualstream_h264_len_t;
dualstream_h264_len_t g_dual_h264 = {0,0,0};

static uint32_t uvc_frame_id = 0;
static uint32_t g_h264_len   = 0;
static uint32_t g_h264_seq   = 0;
static uint32_t g_h264_app8_offset = 0;

#define MJPEG_APP0_MARKER 0xFFE0
#define MJPEG_APP7_MARKER 0xFFE7
#define MJPEG_APP8_MARKER 0xFFE8
#define MJPEG_APP9_MARKER 0xFFE9

#define MJPEG_SOI_OFFSET         (0x2)  // SOI Descriptor 0xFF 0xD8
#define MJPEG_APP0_OFFSET_TOTAL  (0x12) // APP0_Descriptor+APP0_Data (0xFF 0xE0 + ...)

#define APPN_HEADER_LEN  (14)

//------------------------------------------------------------------------------------------------------------------------------//

/**
* @brief Extract H264 frame from MJPEG frame
*
* @param frame_mjpeg MJPEG frame buffer
* @param frame_h264 H264 frame buffer
*
* @return
* H264 frame length
*/

uint32_t extract_h264_frame_dbg(uint8_t *frame_mjpeg, uint8_t *frame_h264, uint32_t *appn_off)
{
    uint32_t h264_frame_len = 0;
    uint32_t app0_offset = 2;
    uint16_t app0_data_len = frame_mjpeg[app0_offset + 2] << 8 | frame_mjpeg[app0_offset + 3];
    uint32_t appn_offset = app0_offset + 2 + app0_data_len;
    *appn_off = appn_offset;

    uint16_t APPn_marker = frame_mjpeg[appn_offset] << 8 | frame_mjpeg[appn_offset + 1];
    if ((APPn_marker == MJPEG_APP7_MARKER))
    {
    //  uint32_t appn_data_len = frame_mjpeg[appn_offset + 2] << 8 | frame_mjpeg[appn_offset + 3];
        uint32_t appn_video_len = (frame_mjpeg[appn_offset + 12] << 8 | frame_mjpeg[appn_offset + 13]) - 2;
        h264_frame_len = appn_video_len;
    }
    return h264_frame_len;
}

/* 
*  Separate H264 from data[]......
*  &data[0] : Data Source
*  length   : the lenght of data[]
*  head     : the valid data for jpeg at the data[] head
*  tail     : the valif data for jpeg at the data[] tail
*  return   : the valid data length for jpeg //the function consumed data or remain data???
*/
void uvc_camera_process_dualstream_h264_dbg(uint8_t *data, uint32_t l_data, uvc_separate_info_t *sepatate_info)
{
    uint32_t data_len    = l_data;
    uint32_t l_appn_head = APPN_HEADER_LEN;

    if (data[0] == 0xFF && data[1] == 0xD8 && g_h264_len == 0)
    {
        uint32_t appn_offset = 0;
        if (data[2] != 0xFF || data[3] != 0xE0)
            FR_LOGE("0x%x, 0x%x, %d\r\n", data[2], data[3], __LINE__);

        g_h264_len = extract_h264_frame_dbg(&data[0], NULL, &appn_offset);
        FR_LOGD("g_h264_len : %d\n", g_h264_len);

        if (g_h264_len == 0) {
            sepatate_info->data_len = data_len;
            sepatate_info->data_off = data;
            return;
        }
        else {
			if (g_h264_len <= (data_len - appn_offset - l_appn_head))
			{
				os_memcpy(curr_frame_buffer_h264->frame, &data[appn_offset+l_appn_head],(g_h264_len));
				curr_frame_buffer_h264->length = g_h264_len;
				os_memmove(&data[0], &data[appn_offset+l_appn_head+g_h264_len], (data_len-appn_offset-l_appn_head-g_h264_len));
				data_len -= (l_appn_head + g_h264_len);
				g_h264_len = 0;
			} else if (g_h264_len <= 65523) {
				os_memcpy(curr_frame_buffer_h264->frame, &data[appn_offset+l_appn_head], (data_len-appn_offset-l_appn_head));
				curr_frame_buffer_h264->length = (data_len-appn_offset-l_appn_head);
				g_h264_len -= (data_len - appn_offset -l_appn_head);
				data_len = appn_offset;
			}
			if (curr_frame_buffer_h264->frame[4] == 0x27) {
				curr_frame_buffer_h264->h264_type |= 1 << H264_NAL_I_FRAME;
			}
			else {
				curr_frame_buffer_h264->h264_type |= 1 << H264_NAL_P_FRAME;
			}
			sepatate_info->data_len = data_len;
			sepatate_info->data_off = data;
			return;
		}
    }

    {
        uint16_t APP8_marker = (data[0] << 8 | data[1]);
        if (g_h264_len == 0 && ((APP8_marker == MJPEG_APP8_MARKER)||(g_h264_app8_offset != 0)))
        {
            g_h264_len = ((data[g_h264_app8_offset]<<8)|(data[g_h264_app8_offset+1])) -  2;   // APP8 video data length
            FR_LOGD("APP8, %d %d, %d\n", __LINE__, g_h264_app8_offset, g_h264_len);
            data_len -= (g_h264_app8_offset + 2); // Update data length for this time.
            g_h264_app8_offset = 0;
        }
    }
appn:
    if (g_h264_len != 0 && g_h264_len > data_len)
    {
        if (g_h264_app8_offset == 0)
            os_memcpy(curr_frame_buffer_h264->frame+curr_frame_buffer_h264->length, &data[0], data_len);
        else {
            os_memcpy(curr_frame_buffer_h264->frame+curr_frame_buffer_h264->length, &data[g_h264_app8_offset], data_len);
            g_h264_app8_offset = 0;
        }
        curr_frame_buffer_h264->length += (data_len);
        g_h264_len -= (data_len);
        data_len = 0;
        sepatate_info->data_len = 0;
        sepatate_info->data_off = NULL;
        return;
    }
    else if (g_h264_len != 0 && g_h264_len <= (data_len))
    {
        if (g_h264_app8_offset == 0)
            os_memcpy((uint8_t *)(curr_frame_buffer_h264->frame + curr_frame_buffer_h264->length), &data[0], g_h264_len);
        else {
            os_memcpy(curr_frame_buffer_h264->frame+curr_frame_buffer_h264->length, &data[g_h264_app8_offset], g_h264_len);
            g_h264_app8_offset = 0;
        }
        curr_frame_buffer_h264->length += g_h264_len;
        data_len -= (g_h264_len);

        if (data_len == 0)
        {
            sepatate_info->data_len = 0;
            sepatate_info->data_off = NULL;
            g_h264_len = 0;
            return;
        }
        if (data_len > 2)
        {
            if (MJPEG_APP8_MARKER == ((data[g_h264_len]<<8)|data[g_h264_len+1]))
            {
                FR_LOGD("%x, %x, %x, %x\n", data[g_h264_len], data[g_h264_len+1], data[g_h264_len+2], data[g_h264_len+3]);
                uint32_t tmp = g_h264_len;
                g_h264_len = 0;
                if (data_len >= l_appn_head) {
                    g_h264_len = ((data[tmp+12]<<8)|(data[tmp+13])) -  2;   // APP8 video data length
                    BK_ASSERT(g_h264_len<=65523);
                    data_len -= l_appn_head;
                    g_h264_app8_offset = tmp + l_appn_head;
                    FR_LOGD("g_h264_app8_len : %d, %d, %d, %d\n", g_h264_len, data_len, l_data, g_h264_app8_offset);
                    goto appn;
                }
                else {
                    g_h264_app8_offset = (12 - data_len);
                    sepatate_info->data_len = 0;
                    sepatate_info->data_off = NULL;
                    return;
                }
            }
        }

        if (data[l_data-data_len]!=0xff && data[l_data-data_len+1]!=0xdb) {
            FR_LOGI("Error Separate %d, %d, %x %x %x %x\n", curr_frame_buffer_h264->length, data_len,
				data[l_data-data_len],data[l_data-data_len+1],data[l_data-data_len+2],data[l_data-data_len]+3);
        }
        sepatate_info->data_len = data_len;
        sepatate_info->data_off = (uint8_t *)&data[l_data-data_len];
        g_h264_len = 0;
        return;
    }
    else if (g_h264_len == 0)
    {
        sepatate_info->data_len = data_len;
        sepatate_info->data_off = data;
        return;
    }
}



bk_err_t uvc_init_packet_aiwa(uvc_config_t *config, uint8_t init, bk_uvc_callback_t *cb)
{
	int ret = BK_OK;

	if (init == 1)
	{
		if (config->img_format & IMAGE_H264)
		{
			curr_frame_buffer_h264 = frame_buffer_encode_malloc(CONFIG_H264_FRAME_SIZE);
		}

		if (curr_frame_buffer_h264 == NULL)
		{
			FR_LOGE("malloc h264 frame fail \r\n");
			ret = BK_UVC_NO_MEMORY;
		}

		curr_frame_buffer_h264->width  = config->width;
		curr_frame_buffer_h264->height = config->height;
		curr_frame_buffer_h264->fmt    = PIXEL_FMT_H264;
        curr_frame_buffer_h264->sequence = uvc_frame_id;

        if (s_uvc_callback.frame_complete == NULL)
        {
            os_memcpy(&s_uvc_callback, cb, sizeof(bk_uvc_callback_t));
        }
	}
	else
	{
		if (curr_frame_buffer_h264)
		{
			frame_buffer_encode_free(curr_frame_buffer_h264);
		}

		uvc_frame_id = 0;
	}

	return ret;
}

void uvc_eof_packet_aiwa(uvc_config_t *config)
{
    // frame_buffer complete
//	if (config->img_format & IMAGE_H264)
//	{
//		media_debug->isr_h264++;
//		media_debug->h264_length = curr_frame_buffer_h264->length;
//		media_debug->h264_kbps  += curr_frame_buffer_h264->length;
//	}

    g_h264_seq = curr_frame_buffer_h264->sequence = uvc_frame_id++;

    if (curr_frame_buffer_h264->frame[4] == 0x27) {
        curr_frame_buffer_h264->h264_type |= 1 << H264_NAL_I_FRAME;
    }
    else {
        curr_frame_buffer_h264->h264_type |= 1 << H264_NAL_P_FRAME;
    }

    frame_buffer_t *new_frame = frame_buffer_encode_malloc(CONFIG_H264_FRAME_SIZE);
    if (new_frame == NULL)
    {
        curr_frame_buffer_h264->length = 0;
    }
    else
    {
        new_frame->length       = 0;
        new_frame->width        = config->width;
        new_frame->height       = config->height;
        new_frame->fmt          = PIXEL_FMT_H264;
        new_frame->h264_type    = 0;
        s_uvc_callback.frame_complete(config->port, IMAGE_H264, curr_frame_buffer_h264, USB_UVC_DEVICE);
        curr_frame_buffer_h264 = new_frame;
    }

    FR_LOGD("H264 : len %d, seq %d\n", curr_frame_buffer_h264->length, curr_frame_buffer_h264->sequence);
}


void uvc_separate_h264_register(void)
{
    uvc_separate_packet_cb.id = UVC_PORT_1;
    uvc_separate_packet_cb.uvc_eof_packet_cb      = uvc_eof_packet_aiwa;
    uvc_separate_packet_cb.uvc_init_packet_cb     = uvc_init_packet_aiwa;
    uvc_separate_packet_cb.uvc_separate_packet_cb = uvc_camera_process_dualstream_h264_dbg;

    bk_uvc_register_separate_packet_callback(&uvc_separate_packet_cb);
}
#endif
