// MLX90640 acquisition, shared frame buffer and colour palettes.
#pragma once
#include <Arduino.h>
#include "config.h"
#include "imaging.h"

struct ThermalFrame {
  float t[MLX_PIXELS];   // degrees C, row-major, 32 wide x 24 high, flips applied
  float tmin, tmax, tcenter;
  float lo, hi;          // colour range in use (smoothed auto range, or the held range)
  uint32_t seq;          // increments on every new frame
  uint32_t ms;           // millis() when read
  float fps;             // measured full-frame rate
};


enum class SensorState { Starting, NotFound, Running, Error };

void thermalBegin();                   // probes I2C, starts the read task
SensorState thermalState();
const char* thermalStateText();
int thermalSda();
int thermalScl();
bool thermalCopy(ThermalFrame& out, uint32_t afterSeq);  // false if no newer frame
uint32_t thermalSeq();
void thermalApplyRate();              // push settings.rateIdx to the sensor
void thermalI2cScan(Print& out);
void thermalPrintPerf(Print& out);   // frame timing and read errors

DenoiseTuning thermalTuning();                     // what is in use now (auto or manual)
float thermalNoiseTemporal();   // live: mean frame-to-frame change per pixel, C
float thermalNoiseSpeckle();    // live: mean neighbour difference, C
