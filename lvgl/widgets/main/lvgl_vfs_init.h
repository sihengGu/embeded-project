#ifndef __LVGL_VFS_INIT_H__
#define __LVGL_VFS_INIT_H__

#define FT_LITTLEFS         1
#define FT_FATFS            2
#define FLASH_USE_TYPE      FT_FATFS


void lvgl_vfs_init(void);
void lvgl_load_img(void);


#endif

