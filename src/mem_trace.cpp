// Memory trace (see mem_trace.h).
#include "app.h"
#include <esp_heap_caps.h>

namespace {

// The first entries after a start are kept, as that is when memory is tightest;
// the newest ones go round in the rest.
constexpr uint32_t KEEP_FIRST = 48;
constexpr uint32_t KEEP_LAST = 32;

struct TraceEntry {
  uint32_t ms;
  uint32_t freeBytes;
  uint32_t largestBlock;
  int32_t value;
  uint16_t repeats;  // the same thing again straight after
  uint8_t kind;
  char text[17];
};

RTC_NOINIT_ATTR TraceEntry entries[KEEP_FIRST + KEEP_LAST];
uint32_t added = 0;
uint32_t totals[TRACE_CARD + 1] = {};
portMUX_TYPE traceMux = portMUX_INITIALIZER_UNLOCKED;

const char* const KIND_NAMES[] = {"mark", "get", "FAIL", "connect", "NO MEMORY", "NO CARD"};

uint32_t slotOf(uint32_t n) {
  return n < KEEP_FIRST ? n : KEEP_FIRST + (n - KEEP_FIRST) % KEEP_LAST;
}

// Called by the heap whenever an allocation fails, in the task that asked.
void onAllocFailed(size_t size, uint32_t caps, const char* function) {
  (void)caps;
  (void)function;
  if (xPortInIsrContext()) return;
  memTrace(TRACE_NO_MEM, pcTaskGetName(nullptr), size);
}

}  // namespace

void memTraceBegin() {
  memset(entries, 0, sizeof(entries));
  heap_caps_register_failed_alloc_callback(onAllocFailed);
  memTrace(TRACE_MARK, "start");
}

MemNow memNow() {
  return {(uint32_t)millis(), (uint32_t)heap_caps_get_free_size(MALLOC_CAP_8BIT | MALLOC_CAP_INTERNAL),
          (uint32_t)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT | MALLOC_CAP_INTERNAL)};
}

uint32_t memLowest() {
  return heap_caps_get_minimum_free_size(MALLOC_CAP_8BIT | MALLOC_CAP_INTERNAL);
}

void memTrace(TraceKind kind, const char* text, int32_t value) {
  memTraceFrom(memNow(), kind, text, value);
}

void memTraceFrom(const MemNow& m, TraceKind kind, const char* text, int32_t value) {
  TraceEntry e = {m.ms, m.freeBytes, m.largestBlock, value, 0, kind, ""};
  strlcpy(e.text, text, sizeof(e.text));
  portENTER_CRITICAL(&traceMux);
  totals[kind]++;
  TraceEntry* last = added ? &entries[slotOf(added - 1)] : nullptr;
  bool repeat = last && last->kind == kind && last->value == value && !strcmp(last->text, e.text);
  if (repeat) {
    if (last->repeats < UINT16_MAX) last->repeats++;
  } else {
    entries[slotOf(added)] = e;
    added++;
  }
  portEXIT_CRITICAL(&traceMux);
  if (kind == TRACE_FAIL || kind == TRACE_NO_MEM || kind == TRACE_CARD) {
    Serial.printf("TRACE %lu %s %s %ld free=%lu block=%lu\n", (unsigned long)m.ms, KIND_NAMES[kind], e.text,
                  (long)value, (unsigned long)m.freeBytes, (unsigned long)m.largestBlock);
  }
}

void urlHost(const char* url, char* out, size_t size) {
  const char* host = strstr(url, "://");
  host = host ? host + 3 : url;
  size_t len = strcspn(host, "/?");
  const char* at = (const char*)memchr(host, '@', len);  // skip "user:password@"
  if (at) {
    len -= at + 1 - host;
    host = at + 1;
  }
  snprintf(out, size, "%.*s", (int)len, host);
}

void handleTraceGet() {
  server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  server.send(200, "text/plain; charset=utf-8", "");
  char line[120];
  MemNow m = memNow();
  snprintf(line, sizeof(line), "fw %.8s, up %lu ms, free %lu, largest block %lu, lowest free %lu\n", firmwareImageId().c_str(),
           (unsigned long)m.ms, (unsigned long)m.freeBytes, (unsigned long)m.largestBlock,
           (unsigned long)memLowest());
  server.sendContent(line);
  snprintf(line, sizeof(line), "requests ok %lu, failed %lu, out of memory %lu, cards skipped %lu\n\n",
           (unsigned long)totals[TRACE_GET], (unsigned long)totals[TRACE_FAIL], (unsigned long)totals[TRACE_NO_MEM],
           (unsigned long)totals[TRACE_CARD]);
  server.sendContent(line);
  server.sendContent("      ms    free   block  what       value   x  text\n");

  uint32_t count = added;
  for (uint32_t n = 0; n < count; n++) {
    if (n == KEEP_FIRST && count > KEEP_FIRST + KEEP_LAST) {
      n = count - KEEP_LAST;
      server.sendContent("  ...\n");
    }
    portENTER_CRITICAL(&traceMux);
    TraceEntry e = entries[slotOf(n)];
    portEXIT_CRITICAL(&traceMux);
    snprintf(line, sizeof(line), "%8lu %7lu %7lu  %-9s %6ld %3u  %s\n", (unsigned long)e.ms, (unsigned long)e.freeBytes,
             (unsigned long)e.largestBlock, KIND_NAMES[e.kind], (long)e.value, e.repeats + 1, e.text);
    server.sendContent(line);
  }
  server.sendContent("");
}
