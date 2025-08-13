## Project：player

## Life Cycle：2024-01-15 ~~ 2025-01-15

## Application：player

## Special Macro Configuration Description:
1、CONFIG_AUDIO_DAC          			// CONFIG AUDIO DAC ENABLE
2、CONFIG_ASDF       					// CONFIG AUDIO Software Development Framework
3、CONFIG_ASDF_ONBOARD_SPEAKER_STREAM   // CONFIG onboard speaker stream
4、CONFIG_WEBCLIENT					    // CONFIG webclient
5、CONFIG_PLAYER					    // CONFIG player
6、CONFIG_CODEC_AAC					    // CONFIG player support aac decoder
7、CONFIG_CODEC_MP3					    // CONFIG player support mp3 decoder
8、CONFIG_CODEC_WAV					    // CONFIG player support wav decoder
9、CONFIG_SOURCE_FILE					// CONFIG player support file stream
10、CONFIG_SOURCE_NET					// CONFIG player support webclient stream
11、CONFIG_SOURCE_HLS					// CONFIG player support hls stream
12、CONFIG_SINK_DEVICE					// CONFIG player support onboard speaker
13、CONFIG_VFS					        // CONFIG player support virtual file system
14、CONFIG_LITTLEFS					    // CONFIG player support littlefs

## Complie Command:
1、make bk7258 PROJECT=media/player

## CPU:
1、BK7258：CPU0 + CPU1

## Media: AUDIO
1、psram range used for media: 0x60000000 - 0x60AFFFFF
psram_based_addr: 0x60000000