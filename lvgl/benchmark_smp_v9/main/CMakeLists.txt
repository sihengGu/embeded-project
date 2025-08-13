set(incs .)
set(srcs
    app_main.c
    )

if (CONFIG_LV_USE_DEMO_BENCHMARK)
list(APPEND srcs
	lv_demo_benchmark.c
	lv_demo_widgets.c
	assets/img_benchmark_cogwheel_alpha256.c
	assets/img_benchmark_cogwheel_argb.c
	assets/img_benchmark_cogwheel_indexed16.c
	assets/img_benchmark_cogwheel_rgb.c
	assets/img_transform_avatar_15.c
	assets/lv_font_benchmark_montserrat_12_compr_az.c.c
	assets/lv_font_benchmark_montserrat_16_compr_az.c.c
	assets/lv_font_benchmark_montserrat_28_compr_az.c.c
	assets/img_clothes.c
	assets/img_demo_widgets_avatar.c
	assets/img_demo_widgets_needle.c
	assets/img_lvgl_logo.c
)
endif()

if (CONFIG_OVERRIDE_FLASH_PARTITION)
    list(APPEND srcs
        vendor_flash.c
    )
endif()

armino_component_register(
	SRCS "${srcs}"
	INCLUDE_DIRS "${incs}" 
	PRIV_REQUIRES bk_init bk_cli lvgl avdk
)
