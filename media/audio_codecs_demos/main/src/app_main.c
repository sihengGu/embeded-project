#include "bk_private/bk_init.h"
#include <components/system.h>
#include <os/os.h>
#include <components/shell_task.h>

#include <avdk_system.h>

extern void user_app_main(void);
extern void rtos_set_user_app_entry(beken_thread_function_t entry);

void user_app_main(void)
{

}

int main(void)
{
#if (CONFIG_SYS_CPU0)
    rtos_set_user_app_entry((beken_thread_function_t)user_app_main);
#endif
    bk_init();
    avdk_system_init();

#if (CONFIG_SYS_CPU0)
    extern int cli_mp3_decode_init(void);
    cli_mp3_decode_init();
#endif

    return 0;
}