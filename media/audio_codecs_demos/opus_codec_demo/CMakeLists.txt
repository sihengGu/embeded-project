if (CONFIG_OPUS_CODEC_TEST)
set(srcs
	opus_codec_demo.c
	)
endif()

armino_component_register(SRCS "${srcs}" INCLUDE_DIRS "${incs}" PRIV_REQUIRES bk_common avdk)