#include "os/os.h"
#if (CONFIG_SOC_BK7258)
#if (CONFIG_SYS_CPU1)
#include "bk_posix.h"
#include "driver/flash.h"
#include "driver/flash_partition.h"
#include "lvgl_vfs_init.h"
#include "lvgl.h"
#include "img_utility.h"

void lvgl_vfs_init(void)
{
#if (FLASH_USE_TYPE == FT_LITTLEFS)
    struct bk_little_fs_partition partition;
    char *fs_name = NULL;
    int ret;
    bk_logic_partition_t *part = bk_flash_partition_get_info(BK_PARTITION_USR_CONFIG);

    fs_name = "littlefs";
    partition.part_type = LFS_FLASH;
    partition.part_flash.start_addr = part->partition_start_addr;
    partition.part_flash.size = part->partition_length;

    bk_flash_set_protect_type(FLASH_PROTECT_NONE);
    partition.mount_path = "/";
    ret = mount("SOURCE_NONE", partition.mount_path, fs_name, 0, &partition);
    if(ret < 0)
    {
        bk_printf("[%s][%d] mount fail:%d\r\n", __FUNCTION__, __LINE__, ret);
        return ;
    }
    else
    {
        bk_printf("[%s][%d] mount success:%d\r\n", __FUNCTION__, __LINE__, ret);
    }

#elif (FLASH_USE_TYPE == FT_FATFS)
    struct bk_fatfs_partition partition;
    char *fs_name = NULL;
    int ret  = 0;

    fs_name = "fatfs";
    partition.part_type = FATFS_DEVICE;
    partition.part_dev.device_name = FATFS_DEV_FLASH;
    partition.mount_path = "/";

    ret = mount("SOURCE_NONE", partition.mount_path, fs_name, 0, &partition);
    if(ret < 0)
        bk_printf("fatfs mount fail:%d\r\n", ret);
    else
        bk_printf("fatfs mount success:%d\r\n", ret);
#endif
    return ;
}

lv_img_dsc_t img_clothes = {0};
lv_img_dsc_t img_demo_widgets_avatar = {0};
lv_img_dsc_t img_lvgl_logo = {0};

void lvgl_load_img(void)
{
    jpg_img_load("/clothes.jpg", &img_clothes);
    jpg_img_load("/avatar.jpg", &img_demo_widgets_avatar);
    jpg_img_load("/lvgl_logo.jpg", &img_lvgl_logo);
}
#endif
#else
#include "lvgl.h"

lv_img_dsc_t img_clothes = {0};
lv_img_dsc_t img_demo_widgets_avatar = {0};
lv_img_dsc_t img_lvgl_logo = {0};
void lvgl_vfs_init(void)
{
}

void lvgl_load_img(void)
{
}
#endif
