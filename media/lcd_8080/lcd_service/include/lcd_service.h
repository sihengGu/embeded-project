#ifndef __LCD_SERVICE_H__
#define __LCD_SERVICE_H__



typedef struct
{
    uint32_t cmd;
    uint32_t param;
} app_ipc_msg_t;



typedef enum
{
    LCD_OPEN_CMD,
    LCD_REQ_CMD,
    LCD_CLOSE_CMD,

} lcd_example_ipc_cmd_t;

void lcd_open_handle(app_ipc_msg_t *msg);

void lcd_close_handle(app_ipc_msg_t *msg);

bk_err_t lcd_example_open_handle(bk_lcd_config_t *lcd_config);

void lcd_example_close_handle(void);

#endif

