#include "bk_private/bk_init.h"
#include <components/system.h>
#include <os/os.h>
#include <components/shell_task.h>
#include "cli.h"
#include <driver/pwr_clk.h>
#include <avdk_system.h>

extern void user_app_main(void);
extern void rtos_set_user_app_entry(beken_thread_function_t entry);

void user_app_main(void)
{

}

#if CONFIG_PLAYER
#include "bk_player_api.h"
#include "os/str.h"
#include "cli.h"
#include "bk_vfs.h"
#include "bk_posix.h"

#define CMDS_COUNT  (sizeof(s_player_commands) / sizeof(struct cli_command))


static int player_mount_sd(char *mount_point);
static void scan_media_files(const char *path, int depth)
{
    char full_path[64];
    struct dirent *entry;
    char *ext_name;

    DIR *dir = opendir(path);
    if (dir == NULL)
    {
        printf("Error opening directory %s\n", path);
        return;
    }

    while ((entry = readdir(dir)) != NULL)
    {
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
        {
            continue;
        }

        snprintf(full_path, MAX_PATH_LEN, "%s/%s", path, entry->d_name);
        ext_name = entry->d_name + strlen(entry->d_name) - 4;
        if (entry->d_type == DT_DIR)
        {
            if (depth > 0)
            {
                scan_media_files(full_path, depth - 1);
            }
            else
            {
                printf("end:%s\n", full_path);
            }
        }
        else if (entry->d_type == DT_REG)
        {
            if ((strcasecmp(ext_name, ".mp3") == 0) ||
                (strcasecmp(ext_name, ".wav") == 0)  ||
                (strcasecmp(ext_name, ".m4a") == 0)  ||
                (strcasecmp(ext_name, ".amr") == 0)  ||
                (strcasecmp(ext_name + 1, ".ts") == 0)  ||
                (strcasecmp(ext_name, ".aac") == 0))
            {
                printf("=== %s====\r\n", full_path);
                bk_player_add_music(entry->d_name, full_path);
            }
        }
    }
    closedir(dir);
}


void cli_player_cmd(char *pcWriteBuffer, int xWriteBufferLen, int argc, char **argv)
{
    int ret = 0;

    if (os_strcmp(argv[1], "init") == 0)
    {
        bk_pm_module_vote_boot_cp1_ctrl(PM_BOOT_CP1_MODULE_NAME_AUDP_AUDIO, PM_POWER_MODULE_STATE_ON);
        ret = bk_player_init(NULL);
    }
    else if (os_strcmp(argv[1], "deinit") == 0)
    {
        bk_player_deinit();
        bk_pm_module_vote_boot_cp1_ctrl(PM_BOOT_CP1_MODULE_NAME_AUDP_AUDIO, PM_POWER_MODULE_STATE_OFF);
    }
    else if (os_strcmp(argv[1], "add") == 0)
    {
        ret = bk_player_add_music(argv[2], argv[3]);
    }
    else if (os_strcmp(argv[1], "rm") == 0)
    {
        ret = bk_player_rm_music_by_url(argv[2]);
    }
    else if (os_strcmp(argv[1], "clear") == 0)
    {
        ret = bk_player_clear_music_list();
    }
    else if (os_strcmp(argv[1], "dump") == 0)
    {
        ret = bk_player_dump_music_list();
    }
    else if (os_strcmp(argv[1], "mode") == 0)
    {
        int mode = os_strtoul(argv[2], NULL, 10);
        ret = bk_player_set_play_mode(mode);
    }
    else if (os_strcmp(argv[1], "gain") == 0)
    {
        if (argc > 2)
        {
            int value = os_strtoul(argv[2], NULL, 10);
            ret = bk_player_set_spk_gain(value);
        }
        else
        {
            ret = bk_player_get_spk_gain();
        }
    }
    else if (os_strcmp(argv[1], "play") == 0)
    {
        ret = bk_player_play();
    }
    else if (os_strcmp(argv[1], "play_position") == 0)
    {
        ret = bk_player_play_position(atoi(argv[2]));
    }
    else if (os_strcmp(argv[1], "total_time") == 0)
    {
        ret = bk_player_get_total_time();
    }
    else if (os_strcmp(argv[1], "stop") == 0)
    {
        ret = bk_player_stop();
    }
    else if (os_strcmp(argv[1], "pause") == 0)
    {
        ret = bk_player_pause();
    }
    else if (os_strcmp(argv[1], "resume") == 0)
    {
        ret = bk_player_resume();
    }
    else if (os_strcmp(argv[1], "prev") == 0)
    {
        ret = bk_player_prev();
    }
    else if (os_strcmp(argv[1], "next") == 0)
    {
        ret = bk_player_next();
    }
    else if (os_strcmp(argv[1], "jump") == 0)
    {
        if (argc > 2)
        {
            int id = os_strtoul(argv[2], NULL, 10);
            ret = bk_player_jumpto(id);
        }
    }
    else if (os_strcmp(argv[1], "seek") == 0)
    {
        ret = bk_player_seek(atoi(argv[2]));
    }
    else if (os_strcmp(argv[1], "sd_scan") == 0)
    {
        char path[] = "/sd";
        player_mount_sd(path);
        scan_media_files(path, 1);
    }

    bk_printf("play ret=%d\n", ret);
}

//extern void cli_m4a_decoder_test_cmd(char *pcWriteBuffer, int xWriteBufferLen, int argc, char **argv);

static const struct cli_command s_player_commands[] =
{
    {"player", "player", cli_player_cmd},
    //  {"aac_test", "aac_test", cli_m4a_decoder_test_cmd},
};

static int cli_player_init(void)
{
    return cli_register_commands(s_player_commands,  CMDS_COUNT);
}
#endif

#if CONFIG_VFS
#include "bk_posix.h"

static int player_mount_lfs(char *mount_point)
{
    struct bk_little_fs_partition partition;
    char *fs_name = NULL;

    int ret;

    fs_name = "littlefs";
    partition.part_type = LFS_FLASH;
    partition.part_flash.start_addr = 0x253000;
    partition.part_flash.size = 0x180000;
    partition.mount_path = mount_point;

    ret = mount("SOURCE_NONE", partition.mount_path, fs_name, 0, &partition);

    return ret;
}

static int player_mount_sd(char *mount_point)
{
    struct bk_fatfs_partition partition;
    char *fs_name = NULL;

    int ret;

    fs_name = "fatfs";
    partition.part_type = FATFS_DEVICE;
    partition.part_dev.device_name = FATFS_DEV_SDCARD;
    partition.mount_path = mount_point;

    ret = mount("SOURCE_NONE", partition.mount_path, fs_name, 0, &partition);
    os_printf("====mout sd:%x=====\r\n", ret);
    return ret;
}
#endif




int main(void)
{
#if (CONFIG_SYS_CPU0)
    rtos_set_user_app_entry((beken_thread_function_t)user_app_main);
    // bk_set_printf_sync(true);
    // shell_set_log_level(BK_LOG_WARN);
#endif
    bk_init();
    avdk_system_init();

#if (CONFIG_SYS_CPU0)

    //  char path[]="/";
    //  player_mount_lfs(path);

    //  bk_player_init(NULL);
    cli_player_init();
#endif
    return 0;
}
