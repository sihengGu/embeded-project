if (CONFIG_AAC_DECODE_TEST)
set(srcs
	aac_decode_demo.c
	)
endif()

armino_component_register(SRCS "${srcs}" PRIV_REQUIRES bk_common avdk_libs avdk)