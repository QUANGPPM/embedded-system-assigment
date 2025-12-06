#ifndef BSP_BUTTON_H
#define BSP_BUTTON_H

typedef enum {
    BUTTON_EVENT_NONE = 0,
    BUTTON_EVENT_SHORT_PRESS,
    BUTTON_EVENT_LONG_PRESS
} button_event_t;

void bsp_button_init(void);

// Hàm này cần được gọi liên tục (Polling)
button_event_t bsp_button_check(void);

#endif