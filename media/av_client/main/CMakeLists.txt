set(incs . include)
set(srcs av_client_main.c)

if (CONFIG_INTEGRATION_DOORBELL)
if (CONFIG_SYS_CPU0)
list(APPEND srcs
	src/av_client_comm.c
	src/av_client_transmission.c
	src/av_client_udp_service.c
	src/av_client_tcp_service.c
	src/av_client_devices.c

)
endif()
endif()

set(priv_req bk_init bt lwip_intf_v2_1 wifi_transfer avdk)

list(APPEND priv_req cs2p2p)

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
