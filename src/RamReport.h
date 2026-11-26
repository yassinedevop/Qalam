#pragma once

// Appends one line of RAM measurements to /.crosspoint/ram_report.csv each time
// the device goes to sleep, so real-world peaks can be read from the SD card:
// free heap now, the lowest free heap since boot (the true peak of the reading
// session), the largest allocatable block, and each task's unused stack.
namespace RamReport {
// renderTaskHandle: the render task's TaskHandle_t (may be null).
void appendBeforeSleep(bool fromReader, void* renderTaskHandle);
}
