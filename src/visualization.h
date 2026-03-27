#pragma once

#include <Arduino.h>
#include "cta_api.h"

void visualization_init();

/** Build one frame: train LEDs + smoothing + idle animation when `idle_when_empty`. */
void visualization_render(uint32_t now_ms, const CtaTrain* trains, size_t train_count, bool idle_when_empty);
