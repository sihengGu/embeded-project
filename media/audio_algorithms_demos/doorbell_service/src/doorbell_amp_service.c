#include "bk_private/bk_init.h"
#include <components/system.h>
#include <os/os.h>
#include <components/shell_task.h>
#include "cli.h"

#include <components/bk_camera_service.h>
#include <components/bk_display_service.h>
#include "doorbell_service.h"
#include "doorbell_devices.h"

#include <driver/pwr_clk.h>

#define LOGI(...) BK_LOGI(TAG, ##__VA_ARGS__)
#define LOGW(...) BK_LOGW(TAG, ##__VA_ARGS__)
#define LOGE(...) BK_LOGE(TAG, ##__VA_ARGS__)
#define LOGD(...) BK_LOGD(TAG, ##__VA_ARGS__)

#define TAG "db-service"

extern void doorbell_cli_init(void);


void doorbell_service_init(void)
{
    doorbell_cli_init();
}
