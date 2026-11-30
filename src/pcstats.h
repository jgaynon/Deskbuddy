// PC stats (CPU, GPU, RAM) pushed from the PC script to POST /api/pc.
#pragma once

struct PcStats {
  bool hasData;
  char name[20];   // the PC's name
  float cpu;       // load %, NAN = unknown
  float cpuTemp;   // degrees C
  float gpu;
  float gpuTemp;
  float ram;       // % used
  unsigned long receivedMs;
};

constexpr unsigned long PC_STALE_MS = 90UL * 1000UL;   // no push for this long = PC off or asleep
constexpr unsigned long PC_SAMPLE_MS = 30UL * 1000UL;  // one history point per 30 s
constexpr int PC_HISTORY = 120;                        // = 1 hour

// Written by the web server, read by drawing: both run in loop(), so no locking.
extern PcStats pcStats;
extern uint8_t pcCpuHistory[PC_HISTORY];  // load %, oldest first; 255 = no data
extern uint8_t pcGpuHistory[PC_HISTORY];
extern int pcHistoryCount;

bool pcStatsFresh();
void handlePcPost();
