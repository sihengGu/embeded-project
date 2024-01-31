
set(incs .
    )
set(srcs
    armino_main.c
    )

if (CONFIG_OVERRIDE_FLASH_PARTITION)
    list(APPEND srcs
        vnd_flash.c
        )
endif()


armino_component_register(SRCS "${srcs}" INCLUDE_DIRS "${incs}")