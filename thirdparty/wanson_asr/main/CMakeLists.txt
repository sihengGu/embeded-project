set(incs .
		include
	)

set(srcs
		app_main.c
	)

if (CONFIG_WANSON_ASR)
if (CONFIG_ASDF_WORK_CPU1 AND CONFIG_ASDF_RAW_STREAM AND CONFIG_ASDF_ONBOARD_MIC_STREAM AND CONFIG_SOC_BK7236XX)
	list(APPEND srcs
		wanson_asr.c
	)
endif()
endif()

set(priv_req bk_init bk_cli avdk_libs wanson avdk)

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
