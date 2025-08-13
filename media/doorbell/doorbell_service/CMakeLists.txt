set(incs
    include
    include/net
	include/service
)
set(srcs "")

if (CONFIG_INTEGRATION_DOORBELL)

if (CONFIG_SYS_CPU0)
list(APPEND srcs
	src/doorbell_core.c
	
	
	src/net/doorbell_boarding.c
	src/net/doorbell_sdp.c
	src/net/doorbell_network.c
	src/net/doorbell_transmission.c
	src/net/doorbell_udp_service.c
	src/net/doorbell_tcp_service.c
	src/net/doorbell_devices.c
	src/net/doorbell_cmd.c
	
	
)
endif()
endif()

if (CONFIG_INTEGRATION_DOORBELL_CS2)
list(APPEND srcs
	src/net/doorbell_cs2_service.c
)
endif()

if (CONFIG_SOC_SMP)
list(APPEND srcs
	src/doorbell_smp_service.c
	src/doorbell_cli.c
)
else()
list(APPEND srcs
	src/doorbell_amp_service.c
	src/doorbell_cli.c
)
endif()

set(priv_req bk_common)

list(APPEND priv_req unity include avdk_utils bk_image_codec wifi_transfer bt lwip_intf_v2_1 cs2p2p bk_uvc bk_dvp bk_lcd bk_draw_blend avdk)
armino_component_register(SRCS "${srcs}" INCLUDE_DIRS "${incs}" PRIV_REQUIRES "${priv_req}")
