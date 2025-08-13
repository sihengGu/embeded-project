set(incs
		include
)
set(srcs "")

if (CONFIG_SYS_CPU1)
list(APPEND srcs
	src/lcd_service.c
)
endif()

list(APPEND priv_req unity include avdk_utils bk_image_codec wifi_transfer bt lwip_intf_v2_1 cs2p2p bk_uvc bk_dvp bk_lcd bk_draw_blend avdk)
armino_component_register(SRCS "${srcs}" INCLUDE_DIRS "${incs}" PRIV_REQUIRES "${priv_req}")
