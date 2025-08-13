mic.pcm is the mic data to be processed.
ref.pcm is the reference data.
out_compare.pcm is the demo output data  that does not contain echoes.

test step:
(1) Copy the mic.pcm and ref.pcm to sdcard.
(2) Send AT command "fatfstest M 1" to mount sdcard.
(3) Send AT command "aec_test" to excute test case. The case will output result to out.pcm in sdcard.
