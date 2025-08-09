set(incs .
    include)

set(srcs rlk_client_main.c)

if (CONFIG_SYS_CPU0)
list(APPEND srcs
	src/rlk_multimedia_client.c
	src/rlk_control_client.c
	src/rlk_ps_client.c
	src/rlk_cli_client.c
	src/rlk_cli_multimedia_devices.c
	src/rlk_cli_multimedia_transmission.c
)
endif()

set(priv_req bk_init cs2p2p avdk wifi_transfer)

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
