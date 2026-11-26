#ifndef __MESSAGE_H__
#define __MESSAGE_H__

#include <cstdint>

typedef struct {
    int32_t wifi_status;
} wifi_message;

typedef struct {
    int32_t gui_status;
} gui_message;

typedef struct {
    int32_t type;
    typedef union {
        wifi_message wifi_msg;
        gui_message gui_msg;
    } msg;    
} message;

#endif
