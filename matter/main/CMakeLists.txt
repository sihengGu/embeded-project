
set(incs .
    )
set(srcs
    armino_main.c
    )

if (CONFIG_OVERRIDE_FLASH_PARTITION)
    list(APPEND srcs
        vendor_flash.c
        )
endif()


armino_component_register(SRCS "${srcs}" INCLUDE_DIRS "${incs}")

if("$ENV{ARMINO_SOC}" STREQUAL "bk7236" OR "$ENV{ARMINO_SOC}" STREQUAL "bk7258")
    armino_build_set_property(LINK_OPTIONS "--specs=nosys.specs --specs=nano.specs" APPEND)
endif()
