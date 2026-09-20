#pragma once

#include <Arduino.h>
#include "drawing.h"
#include <functional>

typedef std::function<void(const Drawing &drawing, const char *rawJson, size_t length)> DrawingCallback;
typedef std::function<void(const Drawing &drawing)> SelectCallback;

void net_init(DrawingCallback onDrawingReceived, SelectCallback onDrawingSelected);
void net_poll(void);
// Net status / setup check
bool net_is_setup_done(void);
void net_set_password(const String &new_pass);
void net_reset_setup(void);
