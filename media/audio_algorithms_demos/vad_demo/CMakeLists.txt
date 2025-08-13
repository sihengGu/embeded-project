if (CONFIG_VAD_TEST)
set(srcs
	vad_demo.c
	)
endif()

armino_component_register(SRCS "${srcs}" INCLUDE_DIRS "${incs}" PRIV_REQUIRES bk_common avdk)