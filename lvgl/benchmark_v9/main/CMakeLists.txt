set(incs .
		../../benchmark_smp_v9/main/.)

set(srcs
	benchmark_main.c
)

if (CONFIG_LV_USE_DEMO_BENCHMARK)
list(APPEND srcs
	../../benchmark_smp_v9/main/lv_demo_benchmark.c
	../../benchmark_smp_v9/main/lv_demo_widgets.c
	../../benchmark_smp_v9/main/assets/img_benchmark_cogwheel_alpha256.c
	../../benchmark_smp_v9/main/assets/img_benchmark_cogwheel_argb.c
	../../benchmark_smp_v9/main/assets/img_benchmark_cogwheel_indexed16.c
	../../benchmark_smp_v9/main/assets/img_benchmark_cogwheel_rgb.c
	../../benchmark_smp_v9/main/assets/img_transform_avatar_15.c
	../../benchmark_smp_v9/main/assets/lv_font_benchmark_montserrat_12_compr_az.c.c
	../../benchmark_smp_v9/main/assets/lv_font_benchmark_montserrat_16_compr_az.c.c
	../../benchmark_smp_v9/main/assets/lv_font_benchmark_montserrat_28_compr_az.c.c
	../../benchmark_smp_v9/main/assets/img_clothes.c
	../../benchmark_smp_v9/main/assets/img_demo_widgets_avatar.c
	../../benchmark_smp_v9/main/assets/img_demo_widgets_needle.c
	../../benchmark_smp_v9/main/assets/img_lvgl_logo.c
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
	PRIV_REQUIRES bk_init bk_cli lvgl avdk avdk_utils
)
