#pragma once

#include "drawing.h"
#include <functional>

typedef std::function<void(const Drawing &drawing, const char *rawJson, size_t length)> DrawingCallback;
typedef std::function<void(const Drawing &drawing)> SelectCallback;

void net_init(DrawingCallback onDrawingReceived, SelectCallback onDrawingSelected);
void net_poll(void);
bool net_is_connected(void);
const char *net_get_ip(void);
