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


#include <os/os.h>
#include "cli.h"
#include <driver/uart.h>
#include <driver/adc.h>

#include "uart_statis.h"
#include "bk_misc.h"
#include "facial_recognition.h"
#include "facial_const.h"

#include "bk_saradc.h"

#include "adc_statis.h"
#include "sys_driver.h"
#include <components/bk_lcd.h>
#include <components/bk_display_service.h>
#include <components/bk_camera_service.h>
#include "doorbell_devices.h"

#if (CONFIG_FACIAL_ALERT)
extern uint8_t g_audio_enable;
extern uint8_t g_audio_state;
extern void fr_audio_check_switch_on(void);
extern void fr_audio_check_switch_off(void);
#endif
extern bk_err_t rtos_delay_milliseconds( uint32_t num_ms );

static fr_verify_timer_t  s_verify_timer = {0};
static fr_adcread_timer_t s_adcread_timer = {0};



char user0_name[] = "number2";
char user1_name[] = "number1";


typedef struct {
    uint8_t admin;
    uint8_t user_name_len;
    uint8_t cur_enroll_name[USER_NAME_SIZE];

}curr_enroll_user_info_t;

curr_enroll_user_info_t g_cur_enroll_user;


#define MAX_RECV_BUF  512
#define MAX_SEND_BUF  512

#define PER_PACKET_MAX_BYTES_SIZE   256
uint8_t fr_recv_buf[MAX_RECV_BUF];
uint8_t fr_send_buf[MAX_SEND_BUF];

int32_t fr_comm_port = UART_ID_2;


static beken_thread_t  s_fr_task_handle = NULL;
static beken_queue_t s_fr_msg_queue = NULL;
//static uint32_t fr_msg;

#define FR_QUEUE_LEN                             (5)
#define FR_TASK_PRIO                             4
#define FR_TASK_STACK_SIZE                       2048 // 1024

static int8_t key_flag = 0;

extern void uart_write_byte_for_fr(uint8_t *data, uint8_t cnt);
extern bk_err_t uart_write_byte(uint8_t id, uint8_t data);


typedef struct
{
    uint8_t cur_enroll_result;   //  valid , MR_SUCCESS
    uint8_t cur_direction;       // 当前的录入方向
    uint8_t user_id_heb;
    uint8_t user_id_leb;
    uint8_t face_direction;    /// 低五位分别代表上/下/左/右/正向的录入状态
    uint8_t cur_status;        /// 当前是否在录入状态
}s_cur_user_enroll_state_t;

s_cur_user_enroll_state_t g_enroll_data;
s_note_data_face g_note_data_face;

__volatile__ static uint8_t g_Mstatus = 0xFF;

uint16_t g_mx_all_userid = 0;

#define ENROLL_DIRECTION_TOTAL   5
uint8_t g_direction_idx = 0;
uint8_t g_dir_cur_ok = 0;
uint8_t g_verify_ok = 0;
uint8_t g_enroll_ing = 0;
uint8_t g_enroll_done = 0;
uint8_t g_enroll_start = 0;
uint8_t g_enroll_repeat = 0;
uint8_t g_cur_status = 0;

uint8_t g_const_cmd = 0;

__volatile__ static uint8_t g_direction_order[5] = {1,2,4,8,16};

void fr_camera_open(void)
{
    uvc_config_t uvc_config = MEDIA_UVC_DEFAULT_CONFIG();

    bk_camera_uvc_power_on(NULL);

    bk_camera_uvc_open(&uvc_config);
}

void fr_lcd_open(void)
{
    bk_lcd_config_t lcd_config;

    lcd_config.id = LCD_PANEL_ST7701SN; // width*height //GET_PPI(PPI_480X272);

    bk_display_open(&lcd_config);
}


#define AON_GPIO36_ADDR (0x44000490)
#define SYSTEM_REG0x34_ADDR (0x440100D0)

#define AON_GPIO35_ADDR (0x4400048C)  
#define SYSTEM_REG0x34_ADDR (0x440100D0)


extern void delay_us(UINT32 us);

uint32_t fr_verify_key(void)
{
    FR_LOGD("fr_verify_key begin\r\n");
    uint32_t val = 0;
    uint32_t reg_val;

    reg_val = REG_READ(SYSTEM_REG0x34_ADDR);
    reg_val &= ~(0x1<<4|0x1<<3);
    REG_WRITE(SYSTEM_REG0x34_ADDR, reg_val);
    REG_WRITE(AON_GPIO36_ADDR, 0x33C);
    delay_us(5);
    reg_val = REG_READ(AON_GPIO36_ADDR);
    val = reg_val & 0x1;
    FR_LOGD("verify_key_test_end val = 0x%x, %x\r\n",reg_val, val);
    return val;
}
uint32_t fr_enroll_key(void)
{
    FR_LOGD("fr_enroll_key begin\r\n");
    uint32_t val = 0;
    uint32_t reg_val;

    reg_val = REG_READ(SYSTEM_REG0x34_ADDR);
    reg_val &= ~(0x1<<4|0x1<<3);
    REG_WRITE(SYSTEM_REG0x34_ADDR, reg_val);
    REG_WRITE(AON_GPIO35_ADDR, 0x33C);
    delay_us(5);
    reg_val = REG_READ(AON_GPIO35_ADDR);
    val = reg_val & 0x1;
    FR_LOGD("enroll_key_test_end val = 0x%x, %x\r\n",reg_val, val);
    return val;
}

void fr_dump_data(uint8_t *data, int32_t cnt)
{
    uint32_t i;
    FR_LOGD("dump %d bytes:",cnt);

    for(i = 0; i < cnt; i++)
    {
       // uart_write_byte(port,data[i]);
         FR_LOGD("%02x ", data[i]);
    }
    FR_LOGD("\r\n");
}

int32_t fr_send_msg(fr_msg_t *fr_msg)
{
    bk_err_t ret = BK_FAIL;
    fr_msg_t fr_msg_send;

    if (s_fr_msg_queue)
    {
        fr_msg_send.msg = fr_msg->msg;
        fr_msg_send.cnt = fr_msg->cnt;

        ret = rtos_push_to_queue(&s_fr_msg_queue, &fr_msg_send, BEKEN_NO_WAIT);
        if (kNoErr != ret)
            FR_LOGE("fr send msg failed ret:%x,m_t:%x, 0x%x \r\n", ret, fr_msg_send.msg,fr_msg_send.cnt);
    }
    return (int32_t)ret;
}

int32_t fr_send_msg_1(uint32_t msg)
{
    int32_t cnt = 0;
    fr_msg_t fr_msg_send;

    bk_err_t ret = BK_FAIL;

    if (s_fr_msg_queue)
    {
        fr_msg_send.msg = msg;
        fr_msg_send.cnt = cnt;

        ret = rtos_push_to_queue(&s_fr_msg_queue, &fr_msg_send, BEKEN_NO_WAIT);
        if (kNoErr != ret)
            FR_LOGE("fr send msg 1 failed ret:%x,m_t:%x, 0x%x \r\n", ret, fr_msg_send.msg,fr_msg_send.cnt);
    }
    return (int32_t)ret;
}


void uart_fr_rx_isr(uart_id_t id, void *param)
{
    int32_t ret = -1;
    int32_t cnt = 0;
    uint8_t rx_data;
    fr_msg_t fr_msg_send;
    FR_LOGD("uart_fr_rx_isr\n");
    while(1)  /* read all data from rx-FIFO. */
    {
        ret = uart_read_byte_ex(fr_comm_port, &rx_data);
        if (ret == -1)
        {
            break;
        }
        fr_recv_buf[cnt] = rx_data;
        cnt++;
        if(cnt >= PER_PACKET_MAX_BYTES_SIZE)
        {
            break;
        }
    }
    FR_LOGD("0x%x, 0x%x\n", fr_recv_buf[0], fr_recv_buf[1]);
    if (!(fr_recv_buf[0] == 0xef && fr_recv_buf[1] == 0xaa))
    {
        FR_LOGE("Error msg from aiwa\n");
        return;
    }
    
    fr_msg_send.msg = FR_RECV_DATA;
    fr_msg_send.cnt = cnt;

    FR_LOGD("rx %d \r\n",fr_msg_send.cnt);
    fr_send_msg(&fr_msg_send);
    return;
}

extern void fr_construct_enroll_msg(uint8_t *data, int16_t *len, enroll_msg_t *enroll_msg);
extern void fr_construct_verify_msg(uint8_t *data, int16_t *len, verify_msg_t *msg);
extern void fr_send_data(uint8_t *buf, uint8_t len);
extern void fr_send_noData_msg(uint8_t msg_id);

#if (CONFIG_FACIAL_RECOGN && CONFIG_FACIAL_ALERT)
extern void fr_cli_aud_intf_play_const_data_cmd(TONE_FEEDBACK tone, uint8_t ss);
#else
void fr_cli_aud_intf_play_const_data_cmd(TONE_FEEDBACK tone, uint8_t ss){};
#endif

static void fr_enroll_print(void)
{
    switch (g_direction_idx)
    {
        case 0:
            FR_LOGI("Enroll Direction : Face Middle\n");
            break;
        case 1:
            FR_LOGI("Enroll Direction : Face Right\n");
            break;
        case 2:
            FR_LOGI("Enroll Direction : Face Left\n");
            break;
        case 3:
            FR_LOGI("Enroll Direction : Face down\n");
            break;
        case 4:
            FR_LOGI("Enroll Direction : Face Up\n");
            break;
        default:
            FR_LOGI("Enroll Direction : Face Undefine\n");
            break;
    }
}

static void fr_enroll_okay_print(void)
{
    switch (g_direction_idx)
    {
        case 0:
            FR_LOGI("Enroll Direction : Face Middle Okay\n");
            break;
        case 1:
            FR_LOGI("Enroll Direction : Face Right Okay\n");
            break;
        case 2:
            FR_LOGI("Enroll Direction : Face Left Okay\n");
            break;
        case 3:
            FR_LOGI("Enroll Direction : Face down Okay\n");
            break;
        case 4:
            FR_LOGI("Enroll Direction : Face Up Okay\n");
            break;
        default:
            FR_LOGI("Enroll Direction : Face Undefine\n");
            break;
    }
}

static void fr_enroll_play_alert(void)
{
    switch (g_direction_idx)
    {
        case 0:
            fr_cli_aud_intf_play_const_data_cmd(ENROLL_FACE_MID, 1);
            FR_LOGI("Enroll Direction : Face Middle\n");
            break;
        case 1:
            fr_cli_aud_intf_play_const_data_cmd(ENROLL_FACE_RIGHT, 1);
            FR_LOGI("Enroll Direction : Face Right\n");
            break;
        case 2:
            fr_cli_aud_intf_play_const_data_cmd(ENROLL_FACE_LEFT, 1);
            FR_LOGI("Enroll Direction : Face Left\n");
            break;
        case 3:
            fr_cli_aud_intf_play_const_data_cmd(ENROLL_FACE_DOWN, 1);
            FR_LOGI("Enroll Direction : Face down\n");
            break;
        case 4:
            fr_cli_aud_intf_play_const_data_cmd(ENROLL_FACE_UP, 1);
            FR_LOGI("Enroll Direction : Face Up\n");
            break;
        default:
            FR_LOGI("\nEnroll Direction : Face Undefine\n");
            break;
    }
}


static void fr_enter_enroll(void)
{
#if (CONFIG_FACIAL_ALERT)

    fr_send_noData_msg(MsgID_RESET);


    key_flag = 1;

    g_cur_status    = FR_ENROLL_ING;
    g_enroll_start = 1;
    g_enroll_ing   = 1;
    g_enroll_done  = 0;

    g_direction_idx = 0;

    int16_t msg_len = 0;
    enroll_msg_t msg;
    os_memset(&msg, 0, sizeof(msg));
    fr_enroll_play_alert();

    rtos_delay_milliseconds(1000);
#else

    fr_send_noData_msg(MsgID_RESET);

    key_flag = 1;

    g_cur_status    = FR_ENROLL_ING;
    g_enroll_start = 1;
    g_enroll_ing   = 1;
    g_enroll_done  = 0;

    g_direction_idx = 0; /// Enroll direction index

    int16_t msg_len = 0;
    enroll_msg_t msg;
    os_memset(&msg, 0, sizeof(msg));
    fr_enroll_print();

#endif
    msg.admin      = 1;
    msg.timeout    = FACE_ENROLL_TIMEOUT;
    msg.s_face_dir = g_direction_order[g_direction_idx];

    g_enroll_data.cur_status = 1;
    g_enroll_data.cur_direction = msg.s_face_dir;

    os_memcpy(msg.user_name, user0_name, sizeof(user0_name));
  //os_memcpy(msg.user_name, g_cur_enroll_user.cur_enroll_name, g_cur_enroll_user.user_name_len);
    os_memset(fr_send_buf, 0x00, sizeof(fr_send_buf));
    fr_construct_enroll_msg(fr_send_buf, &msg_len, &msg);
    FR_LOGD("enroll msg_len = %d\r\n", msg_len);
    fr_send_data(fr_send_buf, msg_len);
}

static void fr_enter_enrolling(void)
{
#if (CONFIG_FACIAL_ALERT)

    int16_t msg_len = 0;
    enroll_msg_t msg;
    os_memset(&msg, 0, sizeof(msg));

    fr_enroll_play_alert();
#else

    int16_t msg_len = 0;
    enroll_msg_t msg;
    os_memset(&msg, 0, sizeof(msg));
    fr_enroll_print();
#endif
    msg.admin = 1;
    msg.timeout = FACE_ENROLL_TIMEOUT;
    msg.s_face_dir = g_direction_order[g_direction_idx];
    g_enroll_data.cur_direction = msg.s_face_dir;
//  os_memcpy(msg.user_name, user0_name, sizeof(user0_name));
    os_memcpy(msg.user_name, g_cur_enroll_user.cur_enroll_name, g_cur_enroll_user.user_name_len);
    os_memset(fr_send_buf, 0x00, sizeof(fr_send_buf));
    fr_construct_enroll_msg(fr_send_buf, &msg_len, &msg);
    FR_LOGD("msg_len = %d\r\n", msg_len);
    fr_send_data(fr_send_buf, msg_len);
}

static void fr_enter_verify(void)
{
    fr_send_noData_msg(MsgID_GETSTATUS);
    FR_LOGD("g_Mstatus : %d, g_enroll_data.cur_status : %d\n", g_Mstatus, g_enroll_data.cur_status);
    if ((MS_STANDBY == g_Mstatus || 0xFF == g_Mstatus) && g_enroll_data.cur_status == 0)
    {
    #if (CONFIG_FACIAL_ALERT)
        if (g_const_cmd == 1) {
            fr_cli_aud_intf_play_const_data_cmd(VERIFY_OKAY, 0);
            g_const_cmd = 0;
        }
    #endif
        key_flag = 1;
        g_cur_status = FR_VERIFY;
        int16_t verify_msg_len = 0;
        verify_msg_t verify_msg;
        os_memset(&verify_msg, 0, sizeof(verify_msg));
        verify_msg.pd_rightaway = 0;
        verify_msg.timeout      = FACE_VERIFY_TIMEOUT;
        os_memset(fr_send_buf, 0x0, sizeof(fr_send_buf));
        fr_construct_verify_msg(fr_send_buf, &verify_msg_len, &verify_msg);
        FR_LOGD("verify msg_len = %d\r\n", verify_msg_len);
        fr_send_data(fr_send_buf, verify_msg_len);
    }
}


void parse_fr_msg_reply(uint8_t * reply_id, uint16_t size)
{
    uint8_t id_reply = *reply_id;       __maybe_unused_var(id_reply);
    uint8_t result   = *(reply_id + 1);   __maybe_unused_var(result);

    FR_LOGD("parse_fr_msg_reply, %d\r\n", id_reply);

////uint8_t * reply_data = (reply_id + S_MSG_DATA2_OFFSET);

    switch (id_reply)
    {
        case MsgID_RESET :
            break;
        case MsgID_CAPTURE :
            {
                uint32_t capture_size = 0; __maybe_unused_var(capture_size);
                s_msg_reply_capture_data capture_image;
                os_memcpy(&capture_image, (reply_id + S_MSG_DATA2_OFFSET), sizeof(s_msg_reply_capture_data));
                capture_size = ((capture_image.image_size[0]&0xFF)<<24) | ((capture_image.image_size[1]&0xFF)<<16) |
                                ((capture_image.image_size[2]&0xFF)<<8) | ((capture_image.image_size[3]&0xFF));
                FR_LOGI("MsgID_CAPTURE 0x%x, capture_size : %d\r\n", result, capture_size);
                break;
            }
        case MsgID_SNAPIMAGE :
            break;
        case MsgID_UOLOADIMAGE :
            {
                uint32_t upload_size = (size - 2); __maybe_unused_var(upload_size);
                uint8_t * upload_data = (uint8_t *)os_malloc(upload_size);
                os_memcpy(upload_data, (reply_id + S_MSG_DATA2_OFFSET), upload_size);
                FR_LOGD("MsgID_UOLOADIMAGE 0x%x, upload_size : %d\r\n", result, upload_size);
                break;
            }
        case MsgID_GETSAVEDIMAGE :
            {
                uint32_t image_size = 0; __maybe_unused_var(image_size);
                s_msg_reply_get_saved_image_data saved_image;
                os_memcpy(&saved_image, (reply_id + S_MSG_DATA2_OFFSET), sizeof(s_msg_reply_get_saved_image_data));
                image_size = ((saved_image.image_size[0]&0xFF)<<24) | ((saved_image.image_size[1]&0xFF)<<16) |
                                ((saved_image.image_size[2]&0xFF)<<8) | ((saved_image.image_size[3]&0xFF));
                FR_LOGD("MsgID_GETSAVEDIMAGE 0x%x, image_size : %d\r\n", result, image_size);
                break;
            }
        case MsgID_GETSTATUS :
            {
                s_msg_reply_getstatus_data status_data;
                os_memcpy(&status_data, (reply_id + S_MSG_DATA2_OFFSET), sizeof(s_msg_reply_getstatus_data));
                g_Mstatus = status_data.status;
                FR_LOGD("MsgID_GETSTATUS 0x%x, status : %d\r\n", result, g_Mstatus);
                break;
            }
        case MsgID_ENROLL :
            {
                FR_LOGI("MsgID_ENROLL 0x%x, %d\r\n", result, g_direction_idx);
                if (MR_SUCCESS == result)
                {
                    fr_enroll_okay_print();

                    if(g_direction_idx < 4) {
                        g_dir_cur_ok = 1;
                        g_direction_idx++;
                        rtos_delay_milliseconds(800);
                    }
                    else if (g_direction_idx >= 4) {
                        FR_LOGI("Enroll Done!\n");
                        FR_LOGD("Current Direction 0x%x\n", g_enroll_data.cur_direction);
                        g_cur_enroll_user.user_name_len = 0;
                        g_enroll_data.cur_status = 0;
                        os_memset(g_cur_enroll_user.cur_enroll_name, 0x00, USER_NAME_SIZE);
                        fr_send_noData_msg(MsgID_RESET);

                        g_enroll_done  = 1;
                    #if (CONFIG_FACIAL_ALERT)

                        rtos_delay_milliseconds(800);
                        fr_cli_aud_intf_play_const_data_cmd(ENROLL_DONE, 1);
                    #else
                        fr_send_msg_1(FR_ENROLL_DONE);
                    #endif
                        break;
                    }
                }
                else if (MR_FAILED4_TIMEOUT == result) {
                    //g_enroll_repeat++;
                    //FR_LOGI("Enroll Direction %d Timeout!, Repeat : %d\n", g_direction_idx, g_enroll_repeat);
                    //if (g_enroll_repeat > 2)
                    {
                        g_enroll_repeat = 0;
                    ////g_enroll_done = 1;
                        g_enroll_data.cur_status = 0;
                        g_cur_enroll_user.user_name_len = 0;
                        os_memset(g_cur_enroll_user.cur_enroll_name, 0x00, USER_NAME_SIZE);
                        fr_send_msg_1(FR_ENROLL_DONE);
                        break;
                    }
                }
                else if (MR_FAILED4_MAXUSER == result)
                {
                        FR_LOGI("Enroll maxuser!\n");
                        fr_send_msg_1(FR_ENROLL_DONE);
                        break;
                }
                else {
                    FR_LOGI("Enroll Fail %d\n", result);
                    fr_send_msg_1(FR_ENROLL_DONE);
                    break;
                }
            #if 1 //(!CONFIG_FACIAL_ALERT)
                fr_send_msg_1(FR_ENROLL_NEXT);
            #endif
                break;
            }
        case MsgID_VERIFY :
            {
                uint16_t user_id;
                s_msg_reply_verify_data verify_data;
                os_memcpy(&verify_data, (reply_id+S_MSG_DATA2_OFFSET), (size-2));
                user_id = ((verify_data.user_id_heb & 0xFF)<<8) | (verify_data.user_id_leb & 0xFF);
                FR_LOGD("MsgID_VERIFY 0x%x, %d\r\n", result, user_id);
                switch (result)
                {
                    case MR_SUCCESS:
                        g_verify_ok = 1;
                    #if (CONFIG_FACIAL_ALERT)
                        fr_cli_aud_intf_play_const_data_cmd(VERIFY_OKAY, 1);
                    #else
                        FR_LOGI("Verify Successful\n");
                        fr_send_msg_1(FR_VERIFY_DONE);
                    #endif
                        break;
                    case MR_FAILED4_UNKNOWNUSER:
                        fr_send_msg_1(FR_VERIFY_DONE);
                        FR_LOGI("Verify Fail, UnknownUser\n");
                        break;
                    case MR_FAILED4_TIMEOUT:
                        g_verify_ok = 1;
                    #if (CONFIG_FACIAL_ALERT)
                        //fr_cli_aud_intf_play_const_data_cmd(VERIFY_TIMEOUT, 1);
                    //#else
                        fr_send_msg_1(FR_VERIFY_DONE);
                    #endif
                        FR_LOGI("Verify Fail, Timeout\n");
                        break;
                    default:
                        break;
                }
                break;
            }
        case MsgID_GETUSERINFO :
            {
                uint16_t usr_id = 0;
            //  uint16_t usr_admin = 0;
                s_msg_reply_user_info_data usr_data;
                os_memcpy(&usr_data, (reply_id+S_MSG_DATA2_OFFSET), (size-2));
                usr_id = ((usr_data.user_id_heb&0xFF)<<8) | (usr_data.user_id_leb&0xFF);
            //  usr_admin = usr_data.admin;
                for (uint8_t i = 0; i < (size - 5); i++)
                {
                    if(usr_data.user_name[i] == 0x00)
                        break;
                    FR_LOGD("%c", usr_data.user_name[i]);
                }
                FR_LOGD("\n user_id : %d\n", usr_id);
                break;
            }
        case MsgID_MX_GET_ALL_USERID :
            {
                s_msg_reply_mx_get_all_userid_data userid_cnt;
                os_memcpy(&userid_cnt, reply_id, sizeof(s_msg_reply_mx_get_all_userid_data));
                g_mx_all_userid = userid_cnt.usercnts;
                FR_LOGI("MsgID_MX_GET_ALL_USERID 0x%x, %d\r\n", result, g_mx_all_userid);
                break;
            }
        default :
            break;
    }
}


void parse_fr_msg_note(uint8_t * nid, uint16_t size)
{
    uint8_t n_id = *nid;
    FR_LOGD("parse_fr_msg_note, %d\r\n", n_id);
    switch (n_id)
    {
        case NID_READY :
            #if 1
            switch(g_cur_status)
            {
                case FR_VERIFY:
                    fr_enter_verify();
                    break;
                case FR_ENROLL:
                    FR_LOGI("%s, %d\n", __func__, __LINE__);
                    fr_send_msg_1(FR_ADCREAD_READ); ///
                    break;
                case FR_ENROLL_ING:
                    {
                        if (g_direction_idx >= 4) {
                            FR_LOGI("Enroll Done!\n");
                            FR_LOGD("Current Direction 0x%x\n", g_enroll_data.cur_direction);
                            g_cur_enroll_user.user_name_len = 0;
                            g_enroll_data.cur_status = 0;
                            os_memset(g_cur_enroll_user.cur_enroll_name, 0x00, USER_NAME_SIZE);
                            fr_send_msg_1(FR_ENROLL_DONE);
                            break;
                        }
                     //#if (!CONFIG_FACIAL_ALERT)
                        fr_enter_enrolling();
                    //#endif
                        break;
                    }
                default:
                    break;
            }
            FR_LOGI("NID_READY. %d\n", g_cur_status) ;
            #endif
            break;
        case NID_FACE_STATE :
            {
                os_memcpy(&g_note_data_face, (nid+1), sizeof(s_note_data_face));
                ////FR_LOGI("face state : %d\n", g_note_data_face.state);
                if (FACE_STATE_NORMAL != g_note_data_face.state)
                {
                    switch (g_note_data_face.state)
                    {
                        case FACE_STATE_NOFACE :
                            FR_LOGI("FACE_STATE_NOFACE\n");
                            break;
                        case FACE_STATE_TOODOWN :
                            FR_LOGI("FACE_STATE_TOODOWN\n");
                            break;
                        case FACE_STATE_TOOLEFT :
                            FR_LOGI("FACE_STATE_TOOLEFT\n");
                            break;
                        case FACE_STATE_TOORIGHT :
                            FR_LOGI("FACE_STATE_TOORIGHT\n");
                            break;
                        case FACE_STATE_FAR :
                            FR_LOGI("FACE_STATE_FAR\n");
                            break;
                        case FACE_STATE_CLOSE :
                            FR_LOGI("FACE_STATE_CLOSE\n");
                            break;
                        case FACE_STATE_EYEBROW_OCCLUSION :
                            FR_LOGI("FACE_STATE_EYEBROW_OCCLUSION\n");
                            break;
                        case FACE_STATE_EYE_OCCLUSION :
                            FR_LOGI("FACE_STATE_EYE_OCCLUSION\n");
                            break;
                        case FACE_STATE_DIRECTION_ERROR :
                            FR_LOGI("FACE_STATE_DIRECTION_ERROR\n");
                            break;
                        case FACE_STATE_EYE_CLOSE_STATUS_OPEN_EYE :
                            FR_LOGI("FACE_STATE_EYE_CLOSE_STATUS_OPEN_EYE\n");
                            break;
                        case FACE_STATE_EYE_CLOSE_STATUE :
                            FR_LOGI("FACE_STATE_EYE_CLOSE_STATUE\n");
                            break;
                        case FACE_STATE_EYE_CLOSE_STATUS_UNKOWN_STATUS :
                            FR_LOGI("FACE_STATE_EYE_CLOSE_STATUS_UNKOWN_STATUS\n");
                            break;
                        default :
                            break;
                    }
                }
                else {
                    FR_LOGD("Direction 0x%x okay\n", g_enroll_data.cur_direction);
                }
                break;
            }
        case NID_UNKNOWNERROR :
            break;
        case NID_OTA_DONE :
            break;
        case NID_EYE_STATE :
            break;

        default :
            break;
    }

}

void parse_fr_msg_image(uint8_t * reply_id, uint16_t size)
{
    uint32_t upload_size = (size); __maybe_unused_var(upload_size);
    uint8_t * upload_data = (uint8_t *)os_malloc(upload_size);
    os_memcpy(upload_data, reply_id, upload_size);
    FR_LOGD("MsgID_UOLOADIMAGE upload_size : %d\r\n", upload_size);
}


void parse_fr_msg(uint8_t *data, int32_t len)
{
    FR_LOGD("%s\n", __func__);
    uint32_t i;
    uint8_t start_flag  = 0; __maybe_unused_var(start_flag);
    uint8_t start_index = 0; __maybe_unused_var(start_index);

    uint8_t msg_id;
    uint16_t size = 0;

    if(len < 6)
    {
        FR_LOGE("len should be greater 6 bytes %d\r\n",len);
        return ;
    }

    /* find syncwork */
    for(i = 0; i < len; i++)
    {
        if((data[i] == SYNCWORD_0) && (data[i+1] == SYNCWORD_1))
        {
            start_flag = 1;
            start_index = i;
            break;
        }
    }

    msg_id = data[start_index+2]; //
    size   = ((data[start_index+3]&0xFF)<<8) | (data[start_index+4]);
    FR_LOGD("LY msg_id : %d, size : %d\r\n", msg_id, size);

    switch (msg_id)
    {
        case MsgID_REPLY :
            {
                parse_fr_msg_reply(&data[start_index+5], size);
                break;
            }
        case MsgID_NOTE :
            {
                parse_fr_msg_note(&data[start_index+5], size);
                break;
            }
        case MsgID_IMAGE :
            {
                parse_fr_msg_image(&data[start_index+5], size);
                break;
            }
        default :
            break;
    }
}


//** verify timer **//
static void fr_verify_timer_handler(void *data)
{
    FR_LOGI("%s\n", __func__);
    int32_t cnt = 0;
    fr_msg_t fr_msg_send;

    fr_msg_send.msg = FR_VERIFY_TIMER;
    fr_msg_send.cnt = cnt;

    if (g_enroll_ing == 1) // || g_const_cmd == 1)
    {
        s_verify_timer.detect_interval = FR_VERIFY_INTERVAL_CHANGE;
        fr_msg_send.msg = FR_VERIFY_CHANGE_PARAM;
    }
    else if ((g_enroll_ing == 0) && (s_verify_timer.detect_interval != FR_VERIFY_INTERVAL_INIT))
    {
        s_verify_timer.detect_interval = FR_VERIFY_INTERVAL_INIT;
        fr_msg_send.msg = FR_VERIFY_CHANGE_PARAM;
    }
    else
    {
        s_verify_timer.detect_interval = FR_VERIFY_INTERVAL_INIT;
        fr_msg_send.msg = FR_VERIFY_TIMER;
    }

    FR_LOGI("fr_verify_timer_handler : %d, %d\n", g_enroll_ing, s_verify_timer.detect_interval);

    fr_send_msg(&fr_msg_send);
  //fr_send_msg(FR_VERIFY_TIMER);
}

static void fr_verify_change_configuration(void)
{
	bk_err_t err;

	if (1) //(s_adcread_timer.detect_interval != interval) 
    {
		if (s_verify_timer.detect_timer.function) {
			err = rtos_deinit_timer(&s_verify_timer.detect_timer);
			BK_ASSERT(kNoErr == err);
		}

		err = rtos_init_timer(&s_verify_timer.detect_timer,
							  s_verify_timer.detect_interval * 1000,
							  fr_verify_timer_handler,
							  (void *)0);
		BK_ASSERT(kNoErr == err);

		err = rtos_start_timer(&s_verify_timer.detect_timer);

		BK_ASSERT(kNoErr == err);
	}
}

static void fr_verify_timer_init(void)
{
    int32_t err;

    s_verify_timer.detect_interval = FR_VERIFY_INTERVAL_INIT;
    s_verify_timer.detect_cnt = 0;
    FR_LOGI("fr_verify_timer_init\n");

    {
        fr_msg_t fr_msg_send;
        fr_msg_send.msg = FR_VERIFY_TIMER;
        fr_msg_send.cnt = 0;
        fr_send_msg(&fr_msg_send);
    }

    err = rtos_init_timer(&s_verify_timer.detect_timer,
                    s_verify_timer.detect_interval * 1000,
                    fr_verify_timer_handler,
                    (void *)0);

    BK_ASSERT(kNoErr == err);
    err = rtos_start_timer(&s_verify_timer.detect_timer);

    BK_ASSERT(kNoErr == err);
}


static void fr_adcread_timer_handler(void *data)
{
    //os_printf("fr_adcread_timer_handler\n");
    int32_t cnt = 0;
    fr_msg_t fr_msg_send;

    fr_msg_send.msg = FR_ADCREAD_READ;
    fr_msg_send.cnt = cnt;

    if (g_cur_status == FR_VERIFY || g_cur_status == FR_ENROLL_ING)
        return ;
    if (g_enroll_ing == 1) // || g_const_cmd == 1)
    {
        s_adcread_timer.detect_interval = FR_ADCREAD_INTERVAL_ING_INIT;
        fr_msg_send.msg = FR_ADCREAD_CHANGE_PARAM;
    }
    else if ((g_enroll_ing == 0) && (s_adcread_timer.detect_interval != FR_ADCREAD_INTERVAL_INIT))
    {
        s_adcread_timer.detect_interval = FR_ADCREAD_INTERVAL_INIT;
        fr_msg_send.msg = FR_ADCREAD_CHANGE_PARAM;
    }
    else
    {
        s_adcread_timer.detect_interval = FR_ADCREAD_INTERVAL_INIT;
        fr_msg_send.msg = FR_ADCREAD_READ;
    }
    fr_send_msg(&fr_msg_send);
}

static void fr_adcread_change_configuration(void)
{
	bk_err_t err;

	if (1) //(s_adcread_timer.detect_interval != interval) 
    {

		if (s_adcread_timer.detect_timer.function) {
			err = rtos_deinit_timer(&s_adcread_timer.detect_timer);
			BK_ASSERT(kNoErr == err);
		}

		err = rtos_init_timer(&s_adcread_timer.detect_timer,
							  s_adcread_timer.detect_interval,
							  fr_adcread_timer_handler,
							  (void *)0);
		BK_ASSERT(kNoErr == err);

		err = rtos_start_timer(&s_adcread_timer.detect_timer);

		BK_ASSERT(kNoErr == err);
	}
}



static void fr_adcread_change_config(void)
{
	fr_adcread_change_configuration();
}

static void fr_adcread_timer_init(void)
{
    int32_t err;

    s_adcread_timer.detect_interval = FR_ADCREAD_INTERVAL_INIT;
    s_adcread_timer.detect_cnt = 0;
    FR_LOGI("fr_adcread_timer_init\n");

    {
        fr_msg_t fr_msg_send;
        fr_msg_send.msg = FR_ADCREAD_READ;
        fr_msg_send.cnt = 0;
        fr_send_msg(&fr_msg_send);
    }

    err = rtos_init_timer(&s_adcread_timer.detect_timer,
                    s_adcread_timer.detect_interval,
                    fr_adcread_timer_handler,
                    (void *)0);

    BK_ASSERT(kNoErr == err);
    err = rtos_start_timer(&s_adcread_timer.detect_timer);

    BK_ASSERT(kNoErr == err);
}


static void fr_main(beken_thread_arg_t data)
{
    int32_t err;

    uint32_t verify_key = 0xFF; __maybe_unused_var(verify_key);
    uint32_t enroll_key = 0xFF; __maybe_unused_var(enroll_key);

    fr_msg_t fr_msg_recv;

#if (VERIFY_TIMER)
    fr_verify_timer_init();
#endif
    fr_adcread_timer_init();

    while (1) {
        err = rtos_pop_from_queue(&s_fr_msg_queue, &fr_msg_recv, BEKEN_WAIT_FOREVER);
        FR_LOGD("FR RECV DATA 0x%x,0x%x\r\n", fr_msg_recv.msg, fr_msg_recv.cnt);

        if (kNoErr == err) {
            switch (fr_msg_recv.msg) {
            case FR_RECV_DATA :
                {
                    FR_LOGD("RECV DATA 0x%x,0x%x\r\n", fr_msg_recv.msg,fr_msg_recv.cnt);
                    fr_dump_data(fr_recv_buf, fr_msg_recv.cnt);
                    parse_fr_msg(fr_recv_buf, fr_msg_recv.cnt);
                    break;
                }
            case FR_VERIFY_TIMER :
                {
                #if (VERIFY_TIMER)
                    FR_LOGD("FR_VERIFY_TIMER : %d\n", g_const_cmd);

                    fr_send_noData_msg(MsgID_GETSTATUS);
                    FR_LOGI("g_Mstatus : %d, g_enroll_data.cur_status : %d\n", g_Mstatus, g_enroll_data.cur_status);
                    if ((MS_STANDBY == g_Mstatus || 0xFF == g_Mstatus) && g_enroll_data.cur_status == 0)
                    {
                    #if (CONFIG_FACIAL_ALERT)
                        if (g_const_cmd == 1) {
                            fr_cli_aud_intf_play_const_data_cmd(VERIFY_OKAY, 0);
                            g_const_cmd = 0;
                        }
                    #endif
                        g_cur_status = FR_VERIFY;

                        FR_LOGD("FR_VERIFY_TIMER %d, g_cur_status : %d\n", __LINE__, g_cur_status);
                        verify_msg_t verify_msg;
                        int16_t verify_msg_len = 0;
                        os_memset(&verify_msg, 0, sizeof(verify_msg));
                        verify_msg.pd_rightaway = 0;
                        verify_msg.timeout      = FACE_VERIFY_TIMEOUT;
                        os_memset(fr_send_buf, 0x0, sizeof(fr_send_buf));
                        fr_construct_verify_msg(fr_send_buf, &verify_msg_len, &verify_msg);
                        FR_LOGD("verify msg_len = %d\r\n", verify_msg_len);
                        fr_send_data(fr_send_buf, verify_msg_len);
                    }
                #endif
                    break;
                }
            case FR_ADCREAD_READ :
                {
                    verify_key = fr_verify_key();
                    enroll_key = fr_enroll_key(); 
                    FR_LOGD("verify_key : %d, enroll_key : %d, key_flag : %d\n", verify_key, enroll_key, key_flag);
                    if (enroll_key == 0 && key_flag == 0)
                    {
                    #if (CONFIG_FACIAL_ALERT)
                        fr_audio_check_switch_off();
                    #endif

                        fr_enter_enroll();
                    }
                #if (VERIFY_ADCREAD)
                    else if (verify_key == 0 && key_flag == 0)
                    {
                    #if (CONFIG_FACIAL_ALERT)
                        fr_audio_check_switch_off();
                    #endif

                        fr_enter_verify();
                    }
                #endif
                    break;
                }
            case FR_VERIFY_DONE:
                {
                    key_flag = 0;
                    g_verify_ok = 0;
                    g_cur_status = FR_MAX;
                #if (CONFIG_FACIAL_ALERT)
                    if (g_const_cmd == 1)
                    {
                        fr_cli_aud_intf_play_const_data_cmd(0,0);
                    }
                #endif
                    fr_send_noData_msg(MsgID_RESET);
                #if (CONFIG_FACIAL_ALERT)
                    fr_audio_check_switch_on();
                #endif
                    break;
                }
            case FR_ENROLL_NEXT:
                {
                    FR_LOGI("FR_ENROLL_NEXT %d\n", g_direction_idx);
                    g_enroll_ing  = 1;
                    g_enroll_done = 0;
                    fr_enter_enrolling();
                    break;
                }
            case FR_ENROLL_DONE:
                {
                    key_flag = 0;
                    g_cur_status = FR_MAX;
                    g_enroll_done  = 0;
                    g_enroll_ing   = 0;
                    g_enroll_start = 0;
                    g_direction_idx = 0;
                #if (CONFIG_FACIAL_ALERT)
                    if (g_const_cmd == 1)
                    {
                        fr_cli_aud_intf_play_const_data_cmd(ENROLL_DONE, 0);
                    }
                #endif
                    fr_send_noData_msg(MsgID_RESET);
                #if (CONFIG_FACIAL_ALERT)
                    fr_audio_check_switch_on();
                #endif
                    break;
                }
    		case FR_VERIFY_CHANGE_PARAM:
                fr_verify_change_configuration();
                FR_LOGI("FR_VERIFY_CHANGE_PARAM\n");
				break;
			case FR_ADCREAD_CHANGE_PARAM:
                fr_adcread_change_configuration();
                FR_LOGI("FR_ADCREAD_CHANGE_PARAM\n");
				break;
            default:
                break;
            }
        }
    }
}




int32_t fr_init(uint32_t init)
{
    int32_t ret;

    FR_LOGD("%s\r\n", __func__);

    if ((!s_fr_task_handle) && (!s_fr_msg_queue)) {

        ret = rtos_init_queue(&s_fr_msg_queue,
                "fr_q",
                sizeof(fr_msg_t),
                FR_QUEUE_LEN);
        if (BK_OK != ret) {
            FR_LOGE("ceate Q failed(%d)\r\n", ret);
            return ret;
        }

        ret = rtos_create_thread(&s_fr_task_handle,
            FR_TASK_PRIO,
            "facial_recognition",
            (beken_thread_function_t)fr_main,
            FR_TASK_STACK_SIZE,
            (beken_thread_arg_t)init);

        if (BK_OK != ret) {
            rtos_deinit_queue(&s_fr_msg_queue);
            s_fr_msg_queue = NULL;
            FR_LOGE("create fr task failed(%d)\r\n", ret);
            return ret;
        }
    }

    return BK_OK;
}



void fr_construct_enroll_msg(uint8_t *data, int16_t *len, enroll_msg_t *enroll_msg)
{
    uint32_t i;
    uint8_t paritycheck = 0;
    uint8_t paritycheck_len;
    
    uint16_t enroll_msg_len = sizeof(enroll_msg_t);
    uint8_t msg_total_len ;

    paritycheck_len = enroll_msg_len + 4; // exclude syncword(2Bytes) & include ParityCheck(1Byte)
    msg_total_len   = enroll_msg_len + 6;
//  FR_LOGI("construct enroll msg data len=%d\r\n", enroll_msg_len);

    data[0] = SYNCWORD_0;
    data[1] = SYNCWORD_1;
    data[2] = MsgID_ENROLL;
    data[3] = (enroll_msg_len&0xFF00)>>8;
    data[4] = enroll_msg_len&0xFF;

    os_memcpy(&data[5], (uint8_t*)enroll_msg, enroll_msg_len);

    for(i=0; i< paritycheck_len; i++ )
    {
        paritycheck ^= data[2+i];
    }
    data[5+enroll_msg_len] = paritycheck;

    *len = msg_total_len;
    FR_LOGD("\n\n\nconstruct enroll msg: len=%d %d \r\n",*len, enroll_msg_len);
    FR_LOGD("dir %d %d \r\n", g_direction_idx, g_direction_order[g_direction_idx]);

    fr_dump_data(data, msg_total_len);
}


void fr_construct_verify_msg(uint8_t *data, int16_t *len, verify_msg_t *msg)
{
    uint32_t i;
    uint8_t paritycheck = 0;
    uint8_t paritycheck_len;

    uint16_t msg_data_len =  sizeof(verify_msg_t);
    uint8_t msg_total_len ;

    paritycheck_len = msg_data_len + 4; // exclude syncword(2Bytes) & include ParityCheck(1Byte)
    msg_total_len = msg_data_len + 6;
//  FR_LOGI("construct verify msg data len=%d\r\n",msg_data_len);

    data[0] = SYNCWORD_0;
    data[1] = SYNCWORD_1;
    data[2] = MsgID_VERIFY;
    data[3] = (msg_data_len&0xFF00)>>8;
    data[4] = msg_data_len&0xFF;
    os_memcpy(&data[5], (uint8_t*)msg, msg_data_len);

    for(i=0; i< paritycheck_len; i++ )
    {
        paritycheck ^= data[2+i];
    }
    data[5+msg_data_len] = paritycheck;

    *len = msg_total_len;
    FR_LOGD("construct verify msg: len=%d %d \r\n",*len,msg_data_len);

    fr_dump_data(data, msg_total_len);
}

void fr_construct_snapimage_msg(uint8_t *data, int16_t *len, snap_image_data_t *msg)
{
    uint32_t i;
    uint8_t paritycheck = 0;
    uint8_t paritycheck_len;

    uint16_t msg_data_len = sizeof(snap_image_data_t);
    uint8_t msg_total_len ;

    paritycheck_len = msg_data_len + 4; // exclude syncword(2Bytes) & include ParityCheck(1Byte)
    msg_total_len = msg_data_len + 6;
   // FR_LOGI("construct verify msg data len=%d\r\n",msg_data_len);

    data[0] = SYNCWORD_0;
    data[1] = SYNCWORD_1;
    data[2] = MsgID_SNAPIMAGE;
    data[3] = (msg_data_len&0xFF00)>>8;
    data[4] = msg_data_len&0xFF;
    os_memcpy(&data[5],(uint8_t*)msg,msg_data_len);
    for(i=0; i< paritycheck_len; i++ )
    {
        paritycheck ^= data[2+i];
    }
    data[5+msg_data_len] = paritycheck;

    *len = msg_total_len;
    FR_LOGD("construct_snapimage_msg: len=%d %d \r\n",*len, msg_data_len);

    fr_dump_data(data, msg_total_len);
}

void fr_construct_savedimage_msg(uint8_t *data, int16_t *len, saved_image_data_t *msg)
{
    uint32_t i;
    uint8_t paritycheck = 0;
    uint8_t paritycheck_len;

    uint16_t msg_data_len = sizeof(saved_image_data_t);
    uint8_t msg_total_len ;

    paritycheck_len = msg_data_len + 4; // exclude syncword(2Bytes) & include ParityCheck(1Byte)
    msg_total_len = msg_data_len + 6;
//  FR_LOGI("construct verify msg data len=%d\r\n",msg_data_len);

    data[0] = SYNCWORD_0;
    data[1] = SYNCWORD_1;
    data[2] = MsgID_GETSAVEDIMAGE;
    data[3] = (msg_data_len&0xFF00)>>8;
    data[4] = msg_data_len&0xFF;
    os_memcpy(&data[5],(uint8_t*)msg,msg_data_len);
    for(i=0; i< paritycheck_len; i++ )
    {
        paritycheck ^= data[2+i];
    }
    data[5+msg_data_len] = paritycheck;

    *len = msg_total_len;
    FR_LOGD("construct_savedimage_msg: len=%d %d \r\n",*len, msg_data_len);

    fr_dump_data(data, msg_total_len);
}

void fr_construct_uploadimage_msg(uint8_t *data, int16_t *len, upload_image_data_t *msg)
{
    uint32_t i;
    uint8_t paritycheck = 0;
    uint8_t paritycheck_len;

    uint16_t msg_data_len = sizeof(upload_image_data_t);
    uint8_t msg_total_len ;

    paritycheck_len = msg_data_len + 4; // exclude syncword(2Bytes) & include ParityCheck(1Byte)
    msg_total_len = msg_data_len + 6;

    data[0] = SYNCWORD_0;
    data[1] = SYNCWORD_1;
    data[2] = MsgID_UOLOADIMAGE;
    data[3] = (msg_data_len&0xFF00)>>8;
    data[4] = msg_data_len&0xFF;
    os_memcpy(&data[5], (uint8_t*)msg, msg_data_len);

    for(i = 0; i < paritycheck_len; i++ )
    {
        paritycheck ^= data[2+i];
    }
    data[5+msg_data_len] = paritycheck;

    *len = msg_total_len;
    FR_LOGD("construct_uploadimage_msg: len=%d %d \r\n", *len, msg_data_len);

    fr_dump_data(data, msg_total_len);
}

void fr_construct_delall_msg(uint8_t *data, int16_t *len)
{
    uint32_t i;
    uint8_t paritycheck = 0;
    uint8_t paritycheck_len;
    
    uint16_t msg_data_len = 0; // sizeof(verify_msg_t);
    uint8_t msg_total_len ;

    paritycheck_len = msg_data_len + 4; // exclude syncword(2Bytes) & include ParityCheck(1Byte)
    msg_total_len = msg_data_len + 6;

    data[0] = SYNCWORD_0;
    data[1] = SYNCWORD_1;
    data[2] = MsgID_DELALL;
    data[3] = 0;
    data[4] = 0;

    for(i=0; i< paritycheck_len; i++ )
    {
        paritycheck ^= data[2+i];
    }

    data[5+msg_data_len] = paritycheck;

    *len = msg_total_len;
    FR_LOGD("construct delall msg: len=%d %d \r\n", *len, msg_data_len);

    fr_dump_data(data, msg_total_len);
}
void fr_construct_data_msg(uint8_t MsgID, uint8_t *data, int16_t *len, void *msg)
{
    uint32_t i;
    uint8_t paritycheck = 0;
    uint8_t paritycheck_len;

    uint8_t msg_total_len = 0;
    uint16_t msg_data_len = 0;

    switch (MsgID)
    {
        case MsgID_DELUSER:
            msg_data_len = sizeof(deluser_data_t);
            //(deluser_data_t *)msg;
            break;
        case MsgID_CAPTURE_PIC_TYPE:
            msg_data_len = sizeof(capture_pictype_data_t);
            break;
        case MsgID_GETUSERINFO:
            msg_data_len = sizeof(userinfo_data_t);
            break;
        default:
            break;
    }

    paritycheck_len = msg_data_len + 4; // exclude syncword(2Bytes) & include ParityCheck(1Byte)
    msg_total_len = msg_data_len + 6;

    data[0] = SYNCWORD_0;
    data[1] = SYNCWORD_1;
    data[2] = MsgID;
    data[3] = (msg_data_len&0xFF00)>>8;
    data[4] = msg_data_len&0xFF;
    os_memcpy(&data[5], (uint8_t*)msg, msg_data_len);

    for(i = 0; i< paritycheck_len; i++)
    {
        paritycheck ^= data[2+i];
    }
    data[5+msg_data_len] = paritycheck;

    *len = msg_total_len;
    FR_LOGD("construct_msg: len=%d %d \r\n",*len, msg_data_len);

    fr_dump_data(data, msg_total_len);
}

void fr_send_noData_msg(uint8_t msg_id)
{
    uint8_t i;
    uint8_t data[6] = {0};
    uint8_t paritycheck = 0;
    uint8_t msg_total_len = sizeof(data);

    data[0] = SYNCWORD_0;
    data[1] = SYNCWORD_1;
    data[2] = msg_id;
    data[3] = 0;
    data[4] = 0;

    for(i = 0; i < (msg_total_len - 2); i++ ) // subtract SyncWord(2Bytes)
    {
        paritycheck ^= data[2+i];
    }
    data[5] = paritycheck;

    FR_LOGD("construct getStatus msg: id = 0x%x, len = %d\r\n", msg_id, msg_total_len);
    fr_dump_data(data, sizeof(data));
    fr_send_data(data, msg_total_len);
}

void fr_send_data(uint8_t *buf, uint8_t len)
{
    FR_LOGD("Send %d bytes:", len);
    for(uint32_t i = 0; i < len; i++)
    {
         FR_LOGD("%02x ", buf[i]);
    }
    FR_LOGD("\r\n");

    uart_write_byte_for_fr(buf,len);
    FR_LOGD("host fr send %d bytes data to module sync=0x%x  msgid=0x%x size=0x%x \r\n",len,buf[0]<<8|buf[1],buf[2],buf[3]<<8|buf[4]);
}

void fr_service_init(void)
{
    int32_t port = fr_comm_port;
    FR_LOGI("uart_facial_recog_test %d\r\n", bk_get_printf_port());

    {
        uart_config_t config = {0};
        os_memset(&config, 0, sizeof(uart_config_t));
        config.baud_rate = UART_BAUDRATE_115200;
        config.data_bits = UART_DATA_8_BITS;
        config.parity    = UART_PARITY_NONE;
        config.stop_bits = UART_STOP_BITS_1;
        config.flow_ctrl = UART_FLOWCTRL_DISABLE;
        config.src_clk   = UART_SCLK_XTAL_26M;

        bk_uart_init(port, &config);
        bk_uart_disable_sw_fifo(port);
        bk_uart_register_rx_isr(port, (uart_isr_t)uart_fr_rx_isr, NULL);
        bk_uart_enable_rx_interrupt(port);

        fr_init(100);
    }
    GPIO_UP(5);
}

void cli_fr_cmd(char *pcWriteBuffer, int32_t xWriteBufferLen, int32_t argc, char **argv)
{
    int32_t port = fr_comm_port;
    FR_LOGI("cli_fr_cmd %d\r\n", bk_get_printf_port());

    if (os_strcmp(argv[1], "start") == 0) 
    {
        uart_config_t config = {0};
        os_memset(&config, 0, sizeof(uart_config_t));
        config.baud_rate = UART_BAUDRATE_115200;
        config.data_bits = UART_DATA_8_BITS;
        config.parity    = UART_PARITY_NONE;
        config.stop_bits = UART_STOP_BITS_1;
        config.flow_ctrl = UART_FLOWCTRL_DISABLE;
        config.src_clk   = UART_SCLK_XTAL_26M;

        bk_uart_init(port, &config);
        bk_uart_disable_sw_fifo(port);
        bk_uart_register_rx_isr(port, (uart_isr_t)uart_fr_rx_isr, NULL);
        bk_uart_enable_rx_interrupt(port);

        fr_init(100);
    }

    if (os_strcmp(argv[1], "enroll") == 0) 
    {
    #if (CONFIG_FACIAL_ALERT)
        fr_audio_check_switch_off();
    #endif

    //  FR_LOGD("enroll argc : %d, argv[2] %s\n", argc, argv[2]);
        enroll_msg_t msg;
        int16_t msg_len= 0;
        uint8_t usr_name_len = 0;
        os_memset(&msg, 0, sizeof(msg));
        g_direction_idx = 0;
        msg.s_face_dir = g_direction_order[g_direction_idx];
        msg.timeout = FACE_ENROLL_TIMEOUT;

        g_enroll_data.cur_direction = msg.s_face_dir;

        if (argc > 2 && os_strlen(argv[2]) > 0 && os_strlen(argv[2]) <= USER_NAME_SIZE)
        {
            usr_name_len = os_strlen(argv[2]);
            os_memcpy(msg.user_name, argv[2], usr_name_len);
        }
        else
        {
            usr_name_len = sizeof(user0_name);
            os_memcpy(msg.user_name, user0_name, sizeof(user0_name));
        }

        if (argc > 3)
        {
            msg.admin = os_strtoul(argv[3], NULL, 10);
        }
        else
        {
            msg.admin = 1;
        }

        key_flag = 1;
        
        g_cur_status    = FR_ENROLL_ING;
        g_enroll_start = 1;
        g_enroll_ing   = 1;
        g_enroll_done  = 0;
        
        g_direction_idx = 0; /// Enroll direction index

        fr_send_noData_msg(MsgID_RESET);

        if (g_const_cmd == 1) {
            fr_cli_aud_intf_play_const_data_cmd(ENROLL_DONE, 0);
            g_const_cmd = 0;
        }

        fr_cli_aud_intf_play_const_data_cmd(ENROLL_FACE_MID, 1);

        g_cur_enroll_user.admin = msg.admin;
        g_cur_enroll_user.user_name_len = usr_name_len;
        os_memset(g_cur_enroll_user.cur_enroll_name, 0x00, USER_NAME_SIZE);
        os_memcpy(g_cur_enroll_user.cur_enroll_name, msg.user_name, g_cur_enroll_user.user_name_len);
        FR_LOGD("enroll user_name_len : %d, user_name : %s, admin : %d\n", g_cur_enroll_user.user_name_len,
            g_cur_enroll_user.cur_enroll_name, g_cur_enroll_user.admin);

        os_memset(fr_send_buf, 0x0, sizeof(fr_send_buf));
        fr_construct_enroll_msg(fr_send_buf,&msg_len,&msg);
        FR_LOGD("enroll msg_len = %d, %d\r\n", msg_len, g_enroll_data.cur_direction);
        fr_send_data(fr_send_buf,msg_len);
    }

    if (os_strcmp(argv[1], "verify") == 0) 
    {
    #if 0
        verify_msg_t verify_msg;
        int16_t verify_msg_len = 0;
        os_memset(&verify_msg, 0, sizeof(verify_msg));
        verify_msg.pd_rightaway = 1;
        verify_msg.timeout      = FACE_VERIFY_TIMEOUT;
        os_memset(fr_send_buf, 0x0, sizeof(fr_send_buf));
        fr_construct_verify_msg(fr_send_buf, &verify_msg_len, &verify_msg);
        FR_LOGD("verify msg_len = %d\r\n", verify_msg_len);
        fr_send_data(fr_send_buf, verify_msg_len);
    #else

    #if (CONFIG_FACIAL_ALERT)
        fr_audio_check_switch_off();
    #endif

        fr_enter_verify();
    #endif
    }

    if (os_strcmp(argv[1], "deluser") == 0) 
    {
        uint16_t del_id = 0;
        if (argc > 2)
            del_id = os_strtoul(argv[2], NULL, 10);
        else
            del_id = 0;
        FR_LOGD("Deluser ID : %d\n", del_id);
        deluser_data_t deluser_msg;
        int16_t deluser_msg_len = 0;
        os_memset(&deluser_msg, 0, sizeof(deluser_msg));
        deluser_msg.user_id_heb = (del_id&0xFF00)>>8;
        deluser_msg.user_id_leb = (del_id&0xFF);
        os_memset(fr_send_buf, 0x0, sizeof(fr_send_buf));
        fr_construct_data_msg(MsgID_DELUSER, fr_send_buf, &deluser_msg_len, &deluser_msg);
        FR_LOGD("deluser_msg_len = %d\r\n", deluser_msg_len);
        fr_send_data(fr_send_buf, deluser_msg_len);
    }
    if (os_strcmp(argv[1], "delall") == 0) 
    {
        int16_t delall_msg_len = 0;
        os_memset(fr_send_buf, 0x0, sizeof(fr_send_buf));
        fr_construct_delall_msg(fr_send_buf, &delall_msg_len);
        FR_LOGD("delall msg_len = %d\r\n", delall_msg_len);
        fr_send_data(fr_send_buf, delall_msg_len);
    }
    if (os_strcmp(argv[1], "getuserinfo") == 0) 
    {
        uint16_t usr_id = 0;
        if (argc > 2)
            usr_id = os_strtoul(argv[2], NULL, 10);
        else
            usr_id = 0;
        FR_LOGD("getuserinfo ID : %d\n", usr_id);
        userinfo_data_t user_msg;
        int16_t user_msg_len = 0;
        os_memset(&user_msg, 0, sizeof(user_msg));
        user_msg.user_id_heb = (usr_id&0xFF00)>>8;
        user_msg.user_id_leb = (usr_id&0xFF);
        os_memset(fr_send_buf, 0x0, sizeof(fr_send_buf));
        fr_construct_data_msg(MsgID_GETUSERINFO, fr_send_buf, &user_msg_len, &user_msg);
        FR_LOGD("user_msg_len = %d\r\n", user_msg_len);
        fr_send_data(fr_send_buf, user_msg_len);
    }

    if (os_strcmp(argv[1], "getstatus") == 0) 
    {
        fr_send_noData_msg(MsgID_GETSTATUS);
    }
    if (os_strcmp(argv[1], "mxgetalluserid") == 0) 
    {
        fr_send_noData_msg(MsgID_MX_GET_ALL_USERID);
    }
    if (os_strcmp(argv[1], "reset") == 0) 
    {
        g_const_cmd     = 0;
        g_direction_idx = 0;
        g_enroll_start  = 0;
        g_enroll_done   = 0;
        g_enroll_ing    = 0;
        g_verify_ok     = 0;
        g_cur_status    = FR_MAX;
        key_flag        = 0;
        fr_send_noData_msg(MsgID_RESET);
    }
    if (os_strcmp(argv[1], "capture") == 0) 
    {
        fr_send_noData_msg(MsgID_CAPTURE);
    }
    if (os_strcmp(argv[1], "captype") == 0)    // set the type for capture pictures
    {
        capture_pictype_data_t cap_msg;
        int16_t cap_msg_len = 0;
        os_memset(&cap_msg, 0, sizeof(cap_msg));

        if (argc == 6) {
            uint8_t wh    = os_strtoul(argv[2], NULL, 10);
            uint8_t t_cap = os_strtoul(argv[3], NULL, 10);
            uint8_t cr    = os_strtoul(argv[4], NULL, 10);
            uint8_t cut   = os_strtoul(argv[5], NULL, 10);

            switch (wh){
                case 1:
                    cap_msg.pic_width[0]   = 0x0;
                    cap_msg.pic_width[1]   = 0xA2;
                    cap_msg.pic_height[0]  = 0x0;
                    cap_msg.pic_height[1]  = 0x78;
                    break;
                case 2:
                    cap_msg.pic_width[0]   = 0x1;
                    cap_msg.pic_width[1]   = 0x40;
                    cap_msg.pic_height[0]  = 0x0;
                    cap_msg.pic_height[1]  = 0xF0;
                    break;
                case 3:
                    cap_msg.pic_width[0]   = 0x2;
                    cap_msg.pic_width[1]   = 0x80;
                    cap_msg.pic_height[0]  = 0x1;
                    cap_msg.pic_height[1]  = 0xE0;
                    break;
                default:
                    break;
            }
            cap_msg.pic_width[0]   = 0x0;
            cap_msg.pic_width[1]   = 0xA2;
            cap_msg.pic_height[0]  = 0x0;
            cap_msg.pic_height[1]  = 0x78;
            cap_msg.capture_type   = t_cap;
            cap_msg.compress_ratio = cr;
            cap_msg.is_cutout_face = cut;
        }

        if (argc < 3)
        {
            cap_msg.pic_width[0]   = 0x0;
            cap_msg.pic_width[1]   = 0xA2;
            cap_msg.pic_height[0]  = 0x0;
            cap_msg.pic_height[1]  = 0x78;
            cap_msg.capture_type   = 0x1;
            cap_msg.compress_ratio = 0xb;
            cap_msg.is_cutout_face = 0x1;
        }

        os_memset(fr_send_buf, 0x0, sizeof(fr_send_buf));
        fr_construct_data_msg(MsgID_CAPTURE_PIC_TYPE, fr_send_buf, &cap_msg_len, &cap_msg);
        FR_LOGD("cap_msg_len = %d\r\n", cap_msg_len);
        fr_send_data(fr_send_buf, cap_msg_len);
    }
    if (os_strcmp(argv[1], "snapimage") == 0) 
    {
        int16_t snap_image_msg_len = 0;
        snap_image_data_t snap_image_msg;
        os_memset(&snap_image_msg, 0, sizeof(snap_image_data_t));
        snap_image_msg.image_counts = 5;
        snap_image_msg.start_number = 1;
        os_memset(fr_send_buf, 0x0, sizeof(fr_send_buf));
        fr_construct_snapimage_msg(fr_send_buf, &snap_image_msg_len, &snap_image_msg);
        FR_LOGD("snap_image_msg_len = %d\r\n", snap_image_msg_len);
        fr_send_data(fr_send_buf, snap_image_msg_len);
    }
    if (os_strcmp(argv[1], "getsavedimage") == 0) 
    {
        int16_t saved_image_msg_len = 0;
        saved_image_data_t saved_image_msg;
        os_memset(&saved_image_msg, 0, sizeof(saved_image_data_t));
        saved_image_msg.image_number = 1;
        os_memset(fr_send_buf, 0x0, sizeof(fr_send_buf));
        fr_construct_savedimage_msg(fr_send_buf, &saved_image_msg_len, &saved_image_msg);
        FR_LOGD("saved_image_msg_len = %d\r\n", saved_image_msg_len);
        fr_send_data(fr_send_buf, saved_image_msg_len);
    }
    if (os_strcmp(argv[1], "uploadimage") == 0) 
    {
        int16_t uploadimage_msg_len = 0;
        upload_image_data_t upload_image_msg;
        os_memset(&upload_image_msg, 0, sizeof(upload_image_data_t));
        upload_image_msg.upload_image_offset[0] = 0;
        upload_image_msg.upload_image_offset[1] = 0;
        upload_image_msg.upload_image_offset[2] = 0;
        upload_image_msg.upload_image_offset[3] = 0;

        upload_image_msg.upload_image_size[0] = 0;
        upload_image_msg.upload_image_size[1] = 0;
        upload_image_msg.upload_image_size[2] = 0x0;
        upload_image_msg.upload_image_size[3] = 0xF0;

        os_memset(fr_send_buf, 0x0, sizeof(fr_send_buf));
        fr_construct_uploadimage_msg(fr_send_buf, &uploadimage_msg_len, &upload_image_msg);
        FR_LOGD("uploadimage_msg_len = %d\r\n", uploadimage_msg_len);
        fr_send_data(fr_send_buf, uploadimage_msg_len);
    }

}

