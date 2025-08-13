// Copyright 2020-2021 Beken
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

#pragma once


#define FR_TAG "fr"

#define FR_LOGI(...) BK_RAW_LOGI(FR_TAG, ##__VA_ARGS__)
#define FR_LOGW(...) BK_RAW_LOGI(FR_TAG, ##__VA_ARGS__)
#define FR_LOGE(...) BK_RAW_LOGI(FR_TAG, ##__VA_ARGS__)
#define FR_LOGD(...) BK_RAW_LOGD(FR_TAG, ##__VA_ARGS__)


/* For Debug */
#define VERIFY_TIMER  0
#define VERIFY_ADCREAD (!VERIFY_TIMER)



#define MSGID_OFFSET
#define SIZE_OFFSET
#define DATA_OFFSET

#define S_MSG_DATA_OFFSET       (0x5)
#define S_MSG_DATA2_OFFSET      (0x2)

#define FACE_ALL_DIRECTION_OKAY   0x1F

#define FACE_ENROLL_TIMEOUT   (10) // s  // For each Direcction
#define FACE_VERIFY_TIMEOUT   (10) // s

#define USER_NAME_SIZE 32

enum {
    FR_VERIFY = 1,
    FR_ENROLL,
    FR_ENROLL_ING,
    FR_MAX,
};


enum {
    FR_RECV_DATA          = 1,
    FR_VERIFY_TIMER,
    FR_VERIFY_CHANGE_PARAM,

    FR_VERIFY_DONE,
    FR_ENROLL_NEXT,
    FR_ENROLL_DONE,

    FR_ADCREAD_READ,
    FR_ADCREAD_CHANGE_PARAM,
};


typedef struct fr_message {
    uint32_t msg;
    uint32_t cnt;
} fr_msg_t;


typedef struct fr_enroll_msg{
    uint8_t admin;
    uint8_t user_name[32];
    uint8_t s_face_dir;
    uint8_t timeout; //unit second default 10s
} enroll_msg_t;

typedef struct fr_verify_msg{
    uint8_t pd_rightaway;   // 解锁成功后是否立刻断电, 1:yes 0:no
    uint8_t timeout;        // 解锁超过时间, 单位:s
}verify_msg_t;

typedef struct {
    uint8_t image_counts; // 需要抓拍的数量
    uint8_t start_number; // 抓拍图片的起始编号
}snap_image_data_t;

typedef struct {
    uint8_t image_number; // 待传输图片的编号
}saved_image_data_t;

typedef struct {
    uint8_t upload_image_offset[4];  // 待上传图片的偏移量
    uint8_t upload_image_size[4];    // 此次上传图片的大小,最大4K
}upload_image_data_t;


typedef struct {
    uint8_t user_id_heb;
    uint8_t user_id_leb;
}deluser_data_t;   // 待删除用户ID

typedef struct {
    uint8_t user_id_heb;
    uint8_t user_id_leb;
}userinfo_data_t;   // 已注册用户ID

typedef struct {
    uint8_t pic_width[2]; // capture picture width, int -> [b1, b2]
    uint8_t pic_height[2]; // capture picture height, int -> [b1, b2]
    uint8_t capture_type; // capture type -> IR:0x0 RGB:0x1
    uint8_t compress_ratio; // output picture compress ratio
    // quality 30%: 0x6; quality 50%: 0x8; quality 80%:0xb
    uint8_t is_cutout_face; // output picture is cutout face partion or not
} capture_pictype_data_t;




#define SYNCWORD_0   0XEF
#define SYNCWORD_1   0XAA

#define MsgID_REPLY  0x00
#define MsgID_NOTE   0x01
#define MsgID_IMAGE  0x02

#define MsgID_RESET       0x10
#define MsgID_GETSTATUS   0x11
#define MsgID_VERIFY      0x12
#define MsgID_ENROLL      0x13

#define MsgID_CAPTURE         0x14
#define MsgID_SNAPIMAGE       0x16
#define MsgID_GETSAVEDIMAGE   0x17
#define MsgID_UOLOADIMAGE     0x18


#define MsgID_DELUSER     0x20
#define MsgID_DELALL      0x21
#define MsgID_GETUSERINFO 0x22

#define MsgID_CAPTURE_PIC_TYPE      0x9A
#define MsgID_MX_GET_ALL_USERID     0x9B

/* msg face direction */
#define FACE_DIRECTION_UP        0x10  // (1 << 4) // face up
#define FACE_DIRECTION_DOWN      0x08  // (1 << 3) // face down
#define FACE_DIRECTION_LEFT      0x04  // (1 << 2) // face left
#define FACE_DIRECTION_RIGHT     0x02  // (1 << 1) // face right
#define FACE_DIRECTION_MIDDLE    0x01  // (1 << 0) // face middle
#define FACE_DIRECTION_UNDEFINE  0x00  //          // face undefine


typedef struct {
    uint8_t status;
}s_msg_reply_getstatus_data;

typedef struct {
    uint16_t usercnts;   // 已注册用户数量
}s_msg_reply_mx_get_all_userid_data;

typedef struct {
    uint8_t image_size[4];    ///image_size[0]为最高8位
}s_msg_reply_get_saved_image_data;

typedef struct {
    uint8_t user_id_heb;
    uint8_t user_id_leb;
    uint8_t user_name[32];
    uint8_t admin;
    uint8_t unlockStatus;   //解锁过程中睁闭眼状态
}s_msg_reply_verify_data;

typedef struct {
    uint8_t user_id_heb;
    uint8_t user_id_leb;
    uint8_t face_direction;    /// 低五位分别代表上/下/左/右/正向的录入状态
}s_msg_reply_enroll_data;

typedef struct {
    uint8_t user_id_heb;
    uint8_t user_id_leb;
    uint8_t user_name[USER_NAME_SIZE];
    uint8_t admin;
}s_msg_reply_user_info_data;

typedef struct {
    uint8_t nid; // Note ID
    uint8_t data[0];
}s_msg_note_data;



typedef struct {
    uint8_t image_size[4]; // image size, int -> [s1 s2 s3 s4]
} s_msg_reply_capture_data;


//#define FACE_STATE_NORMAL 0
//#define FACE_STATE_NOFACE 1
//#define FACE_STATE_TOOUP  2
//#define FACE_STATE_TOODOWN 3
//#define FACE_STATE_TOOLEFT 4
//#define FACE_STATE_TOORIGHT 5
//#define FACE_STATE_FAR 6
//#define FACE_STATE_CLOSE 7
//#define FACE_STATE_EYEBROW_OCCLUSION 8
//#define FACE_STATE_EYE_OCCLUSION 9
//#define FACE_STATE_DIRECTION_ERROR 10
//#define FACE_STATE_EYE_CLOSE_STATUS_OPEN_EYE 12
//#define FACE_STATE_EYE_CLOSE_STATUE 13
//#define FACE_STATE_EYE_CLOSE_STATUS_UNKOWN_STATUS 14

typedef struct {
    uint8_t mid;     // the command(message) id to reply (the request message ID)
    uint8_t result;  // command handling result: success or failed ->s_msg_result
    uint8_t data[0];
} s_msg_reply_data;

/* message result code */
typedef enum _s_msg_result
{
    MR_SUCCESS               = 0, // success
    MR_REJECTED              = 1, // module rejected this command
    MR_ABORTED               = 2, // algo aborted
    MR_FAILED4_CAMERA        = 4, // camera open failed
    MR_FAILED4_UNKNOWNREASON = 5, // UNKNOWN_ERROR
    MR_FAILED4_INVALIDPARAM  = 6, // invalid param
    MR_FAILED4_NOMEMORY      = 7, // no enough memory
    MR_FAILED4_UNKNOWNUSER   = 8, // Unknown user
    MR_FAILED4_MAXUSER       = 9, // exceed maximum user number
    MR_FAILED4_FACEENROLLED  = 10, // this face has been enrolled
    MR_FAILED4_LIVENESSCHECK = 12, // liveness check failed
    MR_FAILED4_TIMEOUT       = 13, // exceed the time limit
    MR_FAILED4_AUTHORIZATION = 14, // authorization failed
    MR_FAILED4_CAMERAFOV     = 15, // camera fov test failed
    MR_FAILED4_CAMERAQUA     = 16, // camera quality test failed
    MR_FAILED4_CAMERASTRU    = 17, // camera structure test failed
    MR_FAILED4_BOOT_TIMEOUT  = 18, // boot up timeout
    MR_FAILED4_READ_FILE     = 19, // read file failed
    MR_FAILED4_WRITE_FILE    = 20, // write file failed
    MR_FAILED4_NO_ENCRYPT    = 21, // encrypt must be set
} s_msg_result_t;
/* message result code end */

#if 0
/* message reply data definitions */
typedef struct {
    uint8_t user_id_heb;
    uint8_t user_id_leb;
    uint8_t user_name[USER_NAME_SIZE];
    uint8_t admin;
} s_user_info_data;

typedef struct {
    s_user_info_data user_info;
    uint8_t unlock_status;         /* s_unlock_status */
} s_msg_reply_verify_data;

#endif


typedef enum
{
    MS_STANDBY = 0, // 模块处于空闲状态,等待主控命令
    MS_BUSY,        // 模块处于工作状态
    MS_ERROR,       // 模块出错,不能正常工作
    MS_INVALID,     // 模块未进行初始化
}Module_status;


typedef enum 
{
    NID_READY = 0,
    NID_FACE_STATE,
    NID_UNKNOWNERROR,
    NID_OTA_DONE,
    NID_EYE_STATE
}NOTE_NID;



typedef enum
{
    FACE_STATE_NORMAL   = 0,
    FACE_STATE_NOFACE   = 1,
    FACE_STATE_TOOUP    = 2,
    FACE_STATE_TOODOWN  = 3,
    FACE_STATE_TOOLEFT  = 4,
    FACE_STATE_TOORIGHT = 5,
    FACE_STATE_FAR   = 6,
    FACE_STATE_CLOSE = 7,
    FACE_STATE_EYEBROW_OCCLUSION = 8,
    FACE_STATE_EYE_OCCLUSION     = 9,
    FACE_STATE_FACE_OCCLUSION    = 10,
    FACE_STATE_DIRECTION_ERROR   = 11,
    FACE_STATE_EYE_CLOSE_STATUS_OPEN_EYE = 12,
    FACE_STATE_EYE_CLOSE_STATUE = 13,
    FACE_STATE_EYE_CLOSE_STATUS_UNKOWN_STATUS = 14,
    FACE_STATE_MAX
}NOTE_DATA_FACE_STATE;


typedef enum {
    UNLOCK_NORMAL          = 200,   // 0xC8
    UNLOCK_WITH_EYES_CLOSE = 204,   // 0xCC
} s_unlock_status;


typedef struct {
    int16_t state;
    int16_t left;
    int16_t top;
    int16_t right;
    int16_t bottom;
    int16_t yaw;
    int16_t pitch;
    int16_t roll;
}s_note_data_face;

#define FR_VERIFY_INTERVAL_INIT              (10)//(10)   // s
#define FR_VERIFY_INTERVAL_CHANGE            (30)//(10)   // s   

#define FR_ADCREAD_INTERVAL_INIT             (100)   // ms
#define FR_ADCREAD_INTERVAL_ING_INIT         (15000)   // ms

typedef struct {
	uint16_t detect_interval;
	uint32_t detect_cnt;
	beken_timer_t detect_timer;
}fr_verify_timer_t;


typedef struct {
	uint16_t detect_interval;
	uint32_t detect_cnt;
	beken_timer_t detect_timer;
}fr_adcread_timer_t;


typedef enum
{
    VERIFY_OKAY = 1,
    VERIFY_TIMEOUT,
    VERIFY_NOUSER,

    ENROLL_FACE_MID,
    ENROLL_FACE_RIGHT,
    ENROLL_FACE_LEFT,
    ENROLL_FACE_DOWN,
    ENROLL_FACE_UP,
    ENROLL_DONE,


}TONE_FEEDBACK;



