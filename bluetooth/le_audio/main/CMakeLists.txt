set(incs .
    )
set(srcs
    armino_main.c
    )

set(priv_req_list )
if (CONFIG_OVERRIDE_FLASH_PARTITION)
    list(APPEND srcs
        vendor_flash.c
    )
endif()

if(CONFIG_SYS_CPU0)
list(APPEND srcs
	le_audio_demo/le_audio_main.c
	le_audio_demo/ring_buffer_node.c
)
endif()

list(APPEND incs 
	lc3_codec
	le_audio_demo
)

list(APPEND incs
    storage
    )

armino_component_register(
	SRCS "${srcs}"
	INCLUDE_DIRS "${incs}"
	PRIV_REQUIRES bk_init bk_cli bk_bluetooth avdk
)
