set(incs .
		include
	)

set(srcs
		app_main.c
	)

set(priv_req bk_init bk_cli avdk_libs avdk bk_player bk_vfs)

if (CONFIG_OVERRIDE_FLASH_PARTITION)
	list(APPEND srcs
		vendor_flash.c
	)
endif()

armino_component_register(
	SRCS "${srcs}"
	INCLUDE_DIRS "${incs}"
	PRIV_REQUIRES "${priv_req}"
)
