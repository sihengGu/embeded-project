set(incs .
    include)

set(srcs rlk_server_main.c)

if (CONFIG_SYS_CPU0)
list(APPEND srcs
	src/rlk_multimedia_server.c
	src/rlk_control_server.c
	src/rlk_cli_server.c
	src/rlk_server_multimedia_devices.c
	src/rlk_server_multimedia_transmission.c
)
endif()

set(priv_req bk_init cs2p2p avdk)

if (CONFIG_OVERRIDE_FLASH_PARTITION)
	list(APPEND srcs
		vendor_flash.c
	)
endif()

armino_component_register(
	SRCS "${srcs}"
	INCLUDE_DIRS "${incs}"
	PRIV_REQUIRES "${priv_req}" wifi_transfer
)