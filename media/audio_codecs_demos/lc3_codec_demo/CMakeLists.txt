if (CONFIG_LC3_CODEC_TEST)
set(srcs
	lc3_codec_demo.c
	)
endif()

armino_component_register(SRCS "${srcs}" INCLUDE_DIRS "${incs}" PRIV_REQUIRES bk_common avdk)