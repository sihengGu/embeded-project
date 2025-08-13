if (CONFIG_FLAC_CODEC_TEST)
set(incs .
	)

set(srcs
	flac_decode_demo.c
	#flac_encode_demo.c
	)
endif()

armino_component_register(SRCS "${srcs}" INCLUDE_DIRS "${incs}" PRIV_REQUIRES bk_common avdk)
