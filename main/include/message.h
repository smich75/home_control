#ifndef __MESSAGE_H__
#define __MESSAGE_H__

#include <cstdint>

enum MESSAGE_ID   {WIFI_MSG_ID=0, GUI_MSG_ID};

typedef struct {
    uint32_t status;
} wifi_message;

typedef struct {
    uint32_t status;
} gui_message;

typedef struct {
    uint32_t id;
    uint32_t type;
    union {
        wifi_message wifi_msg;
        gui_message gui_msg;
    };    
} message;

#endif
