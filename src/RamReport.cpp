#include "RamReport.h"

#include <Arduino.h>
#include <HalStorage.h>
#include <Logging.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include <cstdio>


namespace {
constexpr char kPath[] = "/.crosspoint/ram_report.csv";
constexpr char kOldPath[] = "/.crosspoint/ram_report.old.csv";
constexpr size_t kMaxBytes = 24 * 1024;  // rotate once, so at most ~48 KB on the card

// Unused stack bytes of a task (ESP-IDF reports the high-water mark in bytes), or
// -1 when the handle is unknown. Tasks are queried by handle only: looking them up
// by name asserts on names of 16+ characters.
long stackFree(TaskHandle_t handle) { return handle ? static_cast<long>(uxTaskGetStackHighWaterMark(handle)) : -1; }
}  // namespace

namespace RamReport {

// Called from enterDeepSleep() on the main loop task, so a null handle means "this task".
void appendBeforeSleep(const bool fromReader, void* renderTaskHandle) {
  char line[160];
  const int n = snprintf(line, sizeof(line), "%lu,%d,%lu,%lu,%lu,%lu,%ld,%ld\n",
                         static_cast<unsigned long>(millis() / 1000), fromReader ? 1 : 0,
                         static_cast<unsigned long>(ESP.getFreeHeap()),
                         static_cast<unsigned long>(ESP.getMinFreeHeap()),
                         static_cast<unsigned long>(ESP.getMaxAllocHeap()),
                         static_cast<unsigned long>(ESP.getHeapSize()),
                         static_cast<long>(uxTaskGetStackHighWaterMark(nullptr)),
                         stackFree(static_cast<TaskHandle_t>(renderTaskHandle)));
  if (n <= 0 || n >= static_cast<int>(sizeof(line))) return;

  bool writeHeader = !Storage.exists(kPath);
  if (!writeHeader) {
    FsFile probe = Storage.open(kPath, O_RDONLY);
    const size_t size = probe ? probe.fileSize() : 0;
    if (probe) probe.close();
    if (size > kMaxBytes) {
      if (Storage.exists(kOldPath)) Storage.remove(kOldPath);
      Storage.rename(kPath, kOldPath);
      writeHeader = true;
    }
  }

  FsFile file = Storage.open(kPath, O_WRONLY | O_CREAT | O_APPEND);
  if (!file) {
    LOG_ERR("RAM", "Could not open %s", kPath);
    return;
  }
  if (writeHeader) {
    static const char kHeader[] =
        "uptime_s,from_reader,free_heap,min_free_heap,largest_block,heap_size,loop_stack_free,render_stack_free\n";
    file.write(reinterpret_cast<const uint8_t*>(kHeader), sizeof(kHeader) - 1);
  }
  file.write(reinterpret_cast<const uint8_t*>(line), static_cast<size_t>(n));
  file.close();
  LOG_INF("RAM", "%s", line);
}

}  // namespace RamReport
