set(incs . include)

set(srcs app_main.c)

if (CONFIG_FACIAL_RECOGN)
if (CONFIG_SYS_CPU0)
list(APPEND srcs
	src/fr_aud.c
	src/facial_recognition.c
	src/facial_recognition_pcm.c
)
endif()
endif()

if (CONFIG_AIWA_SEPARATE_H264)
if (CONFIG_SYS_CPU1)
list(APPEND srcs
    src/mjpeg_h264_composite_separate_dbg.c
)
endif()
endif()

if (CONFIG_OVERRIDE_FLASH_PARTITION)
	list(APPEND srcs
		vendor_flash.c
	)
endif()

armino_component_register(
	SRCS "${srcs}"
	INCLUDE_DIRS "${incs}"
	PRIV_REQUIRES bk_init doorbell_service avdk
)
