set(incs .
		include
	)

set(srcs
		app_main.c
		audio_play.c
	)

set(priv_req bk_init bk_cli avdk_libs avdk)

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
