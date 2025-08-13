if (CONFIG_NS_TEST)
set(srcs
	ns_demo.c
	)
endif()

armino_component_register(SRCS "${srcs}" INCLUDE_DIRS "${incs}" PRIV_REQUIRES bk_common avdk)