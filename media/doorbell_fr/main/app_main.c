#include "bk_private/bk_init.h"
#include <components/system.h>
#include <os/os.h>
#include <components/shell_task.h>

#include "doorbell_comm.h"
#include "doorbell_service.h"
#include <avdk_system.h>
#include <components/bk_uvc_camera.h>
extern void user_app_main(void);
extern void rtos_set_user_app_entry(beken_thread_function_t entry);

void user_app_main(void)
{
#if CONFIG_INTEGRATION_DOORBELL
	doorbell_core_init();
#endif
}

int main(void)
{
#if (CONFIG_SYS_CPU0)
	rtos_set_user_app_entry((beken_thread_function_t)user_app_main);
	// bk_set_printf_sync(true);
	// shell_set_log_level(BK_LOG_WARN);
#endif
	bk_init();
    avdk_system_init();
	doorbell_service_init();
#if (CONFIG_SYS_CPU1 && CONFIG_AIWA_SEPARATE_H264)
	extern void uvc_separate_h264_register(void);
	uvc_separate_h264_register();
#endif

#if (CONFIG_FACIAL_RECOGN && CONFIG_SYS_CPU0)
    extern void fr_service_init(void);
    fr_service_init();
#endif
	return 0;
}