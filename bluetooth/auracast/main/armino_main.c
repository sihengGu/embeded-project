#include "bk_private/bk_init.h"
#include <components/system.h>
#include <os/os.h>
#include <components/shell_task.h>
#include "components/bluetooth/bk_dm_ble.h"
#include <components/ate.h>
#include "driver/pwr_clk.h"

#include "cli.h"
#include "bluetooth_app.h"

extern void user_app_main(void);
extern void rtos_set_user_app_entry(beken_thread_function_t entry);

#ifdef CONFIG_CACHE_CUSTOM_SRAM_MAPPING
const unsigned int g_sram_addr_map[4] =
{
    0x38000000,
    0x30020000,
    0x38020000,
    0x30000000
};
#endif


void user_app_main(void)
{
}

int main(void)
{
#if (CONFIG_SYS_CPU0)
	rtos_set_user_app_entry((beken_thread_function_t)user_app_main);
	//bk_set_printf_sync(true);
	// shell_set_log_level(BK_LOG_WARN);
#endif

    bk_init();

#if CONFIG_SYS_CPU0

    bk_pm_module_vote_cpu_freq(PM_DEV_ID_DISP, PM_CPU_FRQ_480M);

    if (!ate_is_enabled())
    {
        if (!ate_is_enabled())
        {
            bluetooth_app_init();
        }
    }
#endif
    return 0;
}
