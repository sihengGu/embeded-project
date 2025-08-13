dual_44100_16bit.mp3 is the mp3 format music.
dual_44100_16bit.pcm is the pcm format music decoded by dual_44100_16bit.mp3.

test step:
(1)Copy the dual_44100_16bit.mp3 to sdcard.
(2)Send AT command "fatfstest M 1" to mount sdcard.
(3)Send AT command "mp3_decode_test dual_44100_16bit.mp3 dual_44100_16bit.pcm" to excute encoder test case, The case will output result to dual_44100_16bit.pcm.
