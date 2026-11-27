// LCD rendering for the T-Display-S3.
#pragma once
#include <Arduino.h>

void displayBegin();
void displaySplash(const char* line1, const char* line2);
void displayTask(void*);   // renders new frames and the side panel; run on core 1
void displayInvalidatePalette();
void displayRange(float& lo, float& hi);   // colour range currently in use
