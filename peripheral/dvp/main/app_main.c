#include "bk_private/bk_init.h"
#include <components/system.h>
#include <os/os.h>
#include <components/shell_task.h>

#include <avdk_system.h>
#include <components/media_types.h>
#include <components/bk_camera_service.h>
#include <modules/jpeg_decode_sw.h>
#include <modules/tjpgd.h>
#if (CONFIG_SYS_CPU0)

extern void user_app_main(void);
extern void rtos_set_user_app_entry(beken_thread_function_t entry);
extern void media_read_frame_callback(frame_buffer_t *frame);
sw_jpeg_dec_res_t result;

static void media_read_frame_info_callback(frame_buffer_t *frame)
{
	os_printf("##MJPEG: frame_id:%d, length:%d, frame_addr:%p \r\n", frame->sequence,
		frame->length, frame->frame);
	bk_jpeg_get_img_info(frame->length, frame->frame, &result);
	os_printf("##DECODE:pixel_x:%d, pixel_y:%d\n\r", result.pixel_x,result.pixel_y);
	os_printf("rotate_angle:%d(0:0 1:90 2:180 3:270)\n\r",jd_get_rotate());
	os_printf("byte_order:%d(0:little endian 1:big endian)\n\r",jd_get_byte_order());
	switch(jd_get_format())
	{
		case JD_FORMAT_RGB888:
			os_printf("out_fmt:RGB888\r\n\n");
			break;

		case JD_FORMAT_RGB565:
			os_printf("out_fmt:RGB565\r\n\n");
			break;

		case JD_FORMAT_Grayscale:
			os_printf("out_fmt:Grayscale\r\n\n");
			break;

		case JD_FORMAT_YUYV:
			os_printf("out_fmt:YUYV\r\n\n");
			break;

		case JD_FORMAT_VYUY:
			os_printf("out_fmt:VYUY\r\n\n");
			break;

		case JD_FORMAT_VUYY:
			os_printf("out_fmt:VUYY\r\n\n");
			break;

		default:
			break;
	}
}

void dvp_debug_init(void)
{
	bk_err_t ret = BK_FAIL;
	bk_jpeg_dec_sw_init(NULL, 0);

    const dvp_sensor_config_t *sensor = bk_dvp_srvc_detect();

    if (sensor == NULL)
    {
        os_printf("%s sensor not found\n", __func__);
    }
    else
    {
        bk_dvp_config_t dvp_config;
        dvp_config.width = 640;
        dvp_config.height = 480;
        dvp_config.fps = FPS30;
        dvp_config.id = sensor->id;
        dvp_config.img_fomat = IMAGE_YUV | IMAGE_MJPEG;
        ret = bk_dvp_srvc_open(&dvp_config);
    }

    if (ret != BK_OK)
    {
        bk_camera_uvc_power_off();
        os_printf("%s open failed....\n", __func__);
    }
}

void user_app_main(void)
{
	
}
#endif

int main(void)
{
#if (CONFIG_SYS_CPU0)
	rtos_set_user_app_entry((beken_thread_function_t)user_app_main);
#endif
	bk_init();
    avdk_system_init();
#if (CONFIG_SYS_CPU0)
	dvp_debug_init();
#endif
	return 0;
}