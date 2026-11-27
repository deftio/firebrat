// LCD rendering for the T-Display-S3.
#pragma once
#include <Arduino.h>

void displayBegin();
void displaySplash(const char* line1, const char* line2);
void displayTask(void*);   // renders new frames and the side panel; run on core 1
void displayInvalidatePalette();
uint32_t displayDrawUs();   // LCD: render time (interpolation + panel), microseconds, smoothed
uint32_t displayPushUs();   // LCD: time to send the frame to the panel
