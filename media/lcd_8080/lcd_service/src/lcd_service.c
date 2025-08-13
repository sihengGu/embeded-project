#include <os/os.h>
#include "bk_private/bk_init.h"
#include <components/system.h>
#include <driver/pwr_clk.h>
#include <avdk_system.h>
#include <components/avdk_ipc.h>
#include <components/bk_lcd.h>
#include "cli.h"
#include "media_utils.h"
#include <components/bk_display_service.h>
#include "lcd_service.h"



#define LOGI(...) BK_LOGI(TAG, ##__VA_ARGS__)
#define LOGW(...) BK_LOGW(TAG, ##__VA_ARGS__)
#define LOGE(...) BK_LOGE(TAG, ##__VA_ARGS__)
#define LOGD(...) BK_LOGD(TAG, ##__VA_ARGS__)
#define TAG "lcd_example"

#if (CONFIG_SYS_CPU1)
#include <components/frame_buffer.h>


#define COLOR_RGB565_WHITE 0xFF
#define COLOR_RGB565_BLACK 0x0
#define COLOR_RGB565_RED   0xF800


typedef struct
{
    beken_thread_t thread;
    beken_semaphore_t sem;
    bool running;
} lcd_task_t;

lcd_task_t lcd_example;

static void lcd_example_task_entry(beken_thread_arg_t data)
{
    rtos_set_semaphore(&lcd_example.sem);
    bk_err_t ret = BK_FAIL;
    bk_lcd_config_t *lcd_config = (bk_lcd_config_t *)data;
    const bk_lcd_panel_t *panel = get_lcd_device_by_id(lcd_config->id);
    LOGI("%s panel: %s\n", __func__, panel->name);
    int temp = 0;
    frame_buffer_t *frame_buffer_1 = NULL;

    while (lcd_example.running)
    {
        if (frame_buffer_1 == NULL)
        {
            frame_buffer_1 = frame_buffer_display_malloc(panel->width * panel->height * 2);
            if (frame_buffer_1 == NULL)
            {
                LOGI("%s frame buffer malloc NULL \n", __func__);
                continue;
            }
            frame_buffer_1->fmt = PIXEL_FMT_RGB565;
            frame_buffer_1->width = panel->width;
            frame_buffer_1->height = panel->height;
            frame_buffer_1->length = panel->width * panel->height * 2;
            temp++;
    
            if (temp % 2)
            {
                os_memset(frame_buffer_1->frame, COLOR_RGB565_WHITE, frame_buffer_1->length);
            }
            else
            {
                frame_buffer_t *buffer_temp = frame_buffer_1;
                for (int i = 0; i < frame_buffer_1->length; i+=2)
                {
                    os_memset(buffer_temp->frame + i, COLOR_RGB565_RED, 1);
                    os_memset(buffer_temp->frame + i + 1, (COLOR_RGB565_RED >> 8), 1);
                }
            }
             ret =  bk_display_frame_send(frame_buffer_1, NULL);
            if (ret != BK_OK)
            {
                LOGI("%s lcd_display_frame_request fail \n", __func__);
                frame_buffer_display_free(frame_buffer_1);
            }
            frame_buffer_1 = NULL;
        }
        rtos_delay_milliseconds(500);
    }

    lcd_example.thread = NULL;
    rtos_set_semaphore(&lcd_example.sem);
    rtos_delete_thread(NULL);
}

static bk_err_t lcd_task_main(bk_lcd_config_t *lcd_config)
{
    bk_err_t ret = BK_FAIL;
    rtos_init_semaphore(&lcd_example.sem, 1);

    ret = rtos_create_thread(&lcd_example.thread,
                             BEKEN_DEFAULT_WORKER_PRIORITY,
                             "lcd_example_thread",
                             (beken_thread_function_t)lcd_example_task_entry,
                             2 * 1024,
                             (beken_thread_arg_t)lcd_config);
    if (BK_OK != ret)
    {
        LOGE("%s lcd_example_thread creat failed\n", __func__);
        rtos_deinit_semaphore(&lcd_example.sem);
        lcd_example.sem = NULL;
        return ret;
    }

    rtos_get_semaphore(&lcd_example.sem, BEKEN_NEVER_TIMEOUT);

    lcd_example.running = true;
    return ret;
}
static bk_err_t lcd_task_stop(void)
{
    LOGI("%s \n", __func__);

    bk_err_t ret = BK_OK;
    if (lcd_example.running == false)
    {
        LOGI("%s already stop\n", __func__);
        return ret;
    }

    GLOBAL_INT_DECLARATION();
    GLOBAL_INT_DISABLE();
    lcd_example.running = false;
    GLOBAL_INT_RESTORE();
    ret = rtos_get_semaphore(&lcd_example.sem, BEKEN_NEVER_TIMEOUT);
    if (BK_OK != ret)
    {
        LOGE("%s lcd example_sem get failed\n", __func__);
    }

    LOGI("%s complete\n", __func__);

    return ret;
}

bk_err_t lcd_example_open_handle(bk_lcd_config_t *lcd_config)
{
    int ret = BK_FAIL;

     ret = bk_display_open(lcd_config);
    if(ret != BK_OK)
    {
        return ret;
    }
    lcd_task_main(lcd_config);

    return ret;
}

void lcd_example_close_handle(void)
{
    if (lcd_example.running == false)
    {
        LOGI("%s already closed \r\n", __func__);
        return;
    }
    LOGI("%s \r\n", __func__);

    lcd_display_close();
    lcd_task_stop();
}

#endif



