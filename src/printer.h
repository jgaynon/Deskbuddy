// 3D printer status: a Bambu Lab printer (printer.cpp), or Klipper or OctoPrint (printer_http.cpp).
#pragma once

struct PrinterStatus {
  bool configured;     // host, serial and access code are set
  bool connected;
  bool hasData;        // at least one status report received
  char problem[24];    // why it isn't connected, for the widget
  char state[12];      // in Bambu Lab's words: IDLE, PREPARE, RUNNING, PAUSE, FINISH, FAILED... (and CANCELLED)
  int percent;
  int remainingMin;
  int layer;
  int totalLayers;
  float nozzleC;       // NAN = unknown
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

// One request for the printer's state. False = it didn't work, and problem says why.
bool moonrakerPoll(const IntegrationConfig& cfg, PrinterStatus& out, const char*& problem);
bool octoprintPoll(const IntegrationConfig& cfg, PrinterStatus& out, const char*& problem);

// Called from loop(): returns true once per finished or failed print.
bool takePrinterAlert(char* title, size_t titleSize, char* detail, size_t detailSize, EventKind& kind);
