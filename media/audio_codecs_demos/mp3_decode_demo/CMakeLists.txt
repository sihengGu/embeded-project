if (CONFIG_MP3_DECODE_TEST)

set(incs .
	include)

set(srcs
	mp3_decode_demo.c
	)

endif()

armino_component_register(SRCS "${srcs}" INCLUDE_DIRS "${incs}" PRIV_REQUIRES bk_common avdk_libs avdk)