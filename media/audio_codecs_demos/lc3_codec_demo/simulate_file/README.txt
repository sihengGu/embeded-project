dual_44100_16bit.mp3 is the music encoded by mp3.
dual_44100_16bit.pcm is the pcm data obtained by dual_44100_16bit.mp3 after decoding.
dual_44100_16bit_encoder_out.lc3 is the lc3 format data obtained by dual_44100_16bit.pcm after lc3 encoding.
dual_44100_16bit_decoder_out.pcm is the pcm format data obtained by dual_44100_16bit_encoder_out.lc3 after lc3 decoding.


test step:
(1)Copy the dual_44100_16bit.pcm.pcm to sdcard.
(2)Send AT command "fatfstest M 1" to mount sdcard.
(3)Send AT command "lc3_encoder_test dual_44100_16bit.pcm dual_44100_16bit_encoder_out.lc3" to excute encoder test case, The case will output result to dual_44100_16bit.lc3.
(4)Send AT command "lc3_decoder_test dual_44100_16bit_encoder_out.lc3 dual_44100_16bit_decoder_out.pcm" to excute decoder test case, The case will output result to dual_44100_16bit_decoder_out.pcm.
