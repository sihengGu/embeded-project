set(srcs
	camera_main.c
)

if (CONFIG_LVGL)
list(APPEND srcs
	bg_img.c
)
endif()

if (CONFIG_OVERRIDE_FLASH_PARTITION)
    list(APPEND srcs
        vendor_flash.c
    )
endif()

armino_component_register(
	SRCS "${srcs}"
	INCLUDE_DIRS "${incs}" 
	PRIV_REQUIRES bk_init bk_cli bk_vfs lvgl bt lwip_intf_v2_1 wifi_transfer cs2p2p doorbell_service avdk avdk_utils bk_image_codec
)
