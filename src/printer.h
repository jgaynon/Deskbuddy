// Bambu Lab printer (A1, P1, X1) status over the printer's local MQTT server.
#pragma once

struct PrinterStatus {
  bool configured;     // host, serial and access code are set
  bool connected;
  bool hasData;        // at least one status report received
  char problem[24];    // why it isn't connected, for the widget
  char state[12];      // the printer's gcode_state: IDLE, PREPARE, RUNNING, PAUSE, FINISH, FAILED...
  int percent;
  int remainingMin;
  int layer;
  int totalLayers;
  float nozzleC;
  float bedC;
  char job[40];
};

PrinterStatus printerSnapshot();
bool printerJobActive(const char* state);
const char* printerStateLabel(const char* state);

// Called from the fetch task.
void printerService();
void printerDisconnect();
bool printerIsConnected();
extern uint32_t printerLargestMessage;  // diagnostics: bytes

// Called from loop(): returns true once per finished or failed print.
bool takePrinterAlert(char* title, size_t titleSize, char* detail, size_t detailSize, EventKind& kind);
