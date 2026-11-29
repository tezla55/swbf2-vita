
#pragma once

struct VoGenCue { const char* name; const char* stream; float interval, intervalDev, probability, gain, minDist, maxDist; bool pos3d; int first, count; };
struct ExpSoundDef { const char* name; int firstLayer, layerCount; };
