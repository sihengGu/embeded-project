set(incs .
    )
set(srcs
    armino_main.c
	bluetooth/bluetooth_app.c
    )

if (CONFIG_OVERRIDE_FLASH_PARTITION)
    list(APPEND srcs
        vendor_flash.c
    )
endif()

if (CONFIG_SYS_CPU0)

if (CONFIG_BLE_LE_AUDIO)
	list(APPEND srcs
		bluetooth/ble/dm_gatt_cli.c
		bluetooth/ble/dm_gatt_connection.c
		bluetooth/ble/dm_gatts.c
		bluetooth/ble/dm_gatt.c
		bluetooth/ble/dm_gap_utils.c
		bluetooth/ble/bta_auracast.c
		bluetooth/audio/bta_audio.c
		bluetooth/audio/bta_resample.c
		bluetooth/audio/bta_dac.c
		bluetooth/audio/bta_encode.c
		bluetooth/audio/bta_decode.c
		bluetooth/audio/bta_dac.c
	)
endif()

if (CONFIG_BT)
	list(APPEND srcs
		bluetooth/bt/bta_a2dp_sink.c
		bluetooth/bt/bta_avrcp_ct.c
		bluetooth/bt/a2dp_sink_demo_cli.c
		bluetooth/storage/bluetooth_storage.c
		bluetooth/bta_manager.c
		bluetooth/bta_event.c
		bluetooth/bta_cli.c
	)
endif()

endif()

list(APPEND incs
		bluetooth
		bluetooth/storage
		bluetooth/audio
		bluetooth/ble
		bluetooth/bt

    )

armino_component_register(
	SRCS "${srcs}"
	INCLUDE_DIRS "${incs}"
	PRIV_REQUIRES bk_init bk_cli aac_decoder avdk avdk_utils
)
