set(incs .
    include)

set(srcs
    voice_call_main.c
    )

if (CONFIG_SYS_CPU0)

    list(APPEND srcs
		src/dual_device_voice_transmission_udp.c
		src/dual_device_voice_transmission_tcp.c
    )

endif()#if (CONFIG_SYS_CPU0)

if (CONFIG_OVERRIDE_FLASH_PARTITION)
    list(APPEND srcs
        vendor_flash.c
    )
endif()

armino_component_register(SRCS "${srcs}" INCLUDE_DIRS "${incs}" PRIV_REQUIRES bk_init lwip_intf_v2_1 avdk)