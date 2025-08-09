#pragma once
#include <stdint.h>

enum
{
    LEA_DEBUG_LEVEL_ERROR,
    LEA_DEBUG_LEVEL_WARNING,
    LEA_DEBUG_LEVEL_INFO,
    LEA_DEBUG_LEVEL_DEBUG,
    LEA_DEBUG_LEVEL_VERBOSE,
};


#define LEA_DEBUG_LEVEL LEA_DEBUG_LEVEL_INFO

#define lea_loge(format, ...) do{if(LEA_DEBUG_LEVEL >= LEA_DEBUG_LEVEL_ERROR)   BK_LOGE("app_lea", "%s:" format "\n", __func__, ##__VA_ARGS__);} while(0)
#define lea_logw(format, ...) do{if(LEA_DEBUG_LEVEL >= LEA_DEBUG_LEVEL_WARNING) BK_LOGW("app_lea", "%s:" format "\n", __func__, ##__VA_ARGS__);} while(0)
#define lea_logi(format, ...) do{if(LEA_DEBUG_LEVEL >= LEA_DEBUG_LEVEL_INFO)    BK_LOGI("app_lea", "%s:" format "\n", __func__, ##__VA_ARGS__);} while(0)
#define lea_logd(format, ...) do{if(LEA_DEBUG_LEVEL >= LEA_DEBUG_LEVEL_DEBUG)   BK_LOGI("app_lea", "%s:" format "\n", __func__, ##__VA_ARGS__);} while(0)
#define lea_logv(format, ...) do{if(LEA_DEBUG_LEVEL >= LEA_DEBUG_LEVEL_VERBOSE) BK_LOGI("app_lea", "%s:" format "\n", __func__, ##__VA_ARGS__);} while(0)
#define lea_assert(x) do{if(!(x)) BK_LOGE("app_lea", "%s: assert line %d !!!\n", __func__, __LINE__);} while(0)

#define lea_assert_ext(x, format, ...) do{if(!(x)) BK_LOGE("app_lea", "%s: assert line %d !!! " format "\n", __func__, __LINE__, ##__VA_ARGS__);} while(0)


int32_t bt_le_audio_demo_main(void);

