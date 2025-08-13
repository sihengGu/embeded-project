a2dp.sbc is the sbc format music.
a2dp.pcm is the pcm format music decoded by a2dp.sbc.

test step:
(1)Copy the a2dp.sbc to sdcard.
(2)Send AT command "fatfstest M 1" to mount sdcard.
(3)Send AT command "sbc_decoder_test a2dp.sbc a2dp.pcm" to excute decoder test case, The case will output result to a2dp.pcm.
