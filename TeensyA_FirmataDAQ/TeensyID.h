// TeensyID.h - tells you which Teensy you are looking at.
//
// Every sketch in this repository prints the same identity block in the Arduino Serial Monitor whenever
// the monitor is opened, so Teensy A and Teensy B cannot be mixed up:
//
//   ============================================================
//    TEENSY A  -  TeensyA_FirmataDAQ
//    <what this sketch does>
//    Board: Teensy 4.1    Serial number: 12345670
//   ============================================================
//
// The serial number is the one Windows shows for the USB device, so it also identifies the COM port
// (see Find-Teensys.ps1 in the Tools folder, which lists every Teensy with its COM port and identity).
// The same file is copied into each sketch folder; keep the copies identical.
#ifndef TeensyID_h
#define TeensyID_h

#include <Arduino.h>

inline const char *teensyBoardName() {
#if defined(ARDUINO_TEENSY41)
  return "Teensy 4.1";
#elif defined(ARDUINO_TEENSY40)
  return "Teensy 4.0";
#elif defined(ARDUINO_TEENSY_MICROMOD)
  return "Teensy MicroMod";
#elif defined(ARDUINO_TEENSY36)
  return "Teensy 3.6";
#elif defined(ARDUINO_TEENSY35)
  return "Teensy 3.5";
#elif defined(ARDUINO_TEENSY32) || defined(ARDUINO_TEENSY31)
  return "Teensy 3.2 / 3.1";
#else
  return "unrecognized board";
#endif
}

// USB serial number, computed the same way the Teensy core does for its USB descriptor.
inline uint32_t teensySerialNumber() {
#if defined(__IMXRT1062__)
  uint32_t num = HW_OCOTP_MAC0 & 0xFFFFFF;
  if (num < 10000000) num = num * 10;
  return num;
#else
  return 0;
#endif
}

// Print the identity block. The lines start with fixed words (TEENSY, Board:) that Find-Teensys.ps1 looks for.
inline void printTeensyID(const char *teensyLabel, const char *sketchName, const char *purpose) {
  Serial.println();
  Serial.println("============================================================");
  Serial.print(" TEENSY ");
  Serial.print(teensyLabel);
  Serial.print("  -  ");
  Serial.println(sketchName);
  Serial.print(" ");
  Serial.println(purpose);
  Serial.print(" Board: ");
  Serial.print(teensyBoardName());
  Serial.print("    Serial number: ");
  Serial.println(teensySerialNumber());
  Serial.println("============================================================");
}

// How long every sketch waits, after a program opens the serial port, before it prints its identity. It
// is the same in every sketch so they all behave alike, also right after an upload, when the Serial
// Monitor needs a moment to reconnect. Teensy A needs the wait: Bonsai sends its first Firmata command
// 2 s after opening the port, and the text must stay out of a Bonsai session. Find-Teensys.ps1 waits
// longer than this for an answer, so change the two together.
const uint32_t teensyIdentityWaitMs = 5000;

// Detects a program opening the USB serial port (Serial Monitor, Bonsai, ...). update() returns true
// once per connection, waitMs after the port was opened, unless hostSpoke() was called in between.
class ConnectionWatcher {
public:
  bool update(uint32_t waitMs) {
    const bool open = Serial.dtr();
    if (open && !wasOpen) {
      due = true;
      sinceOpen = 0;
    }
    if (!open) due = false;
    wasOpen = open;
    if (due && sinceOpen >= waitMs) {
      due = false;
      return true;
    }
    return false;
  }
  void hostSpoke() { due = false; }

private:
  bool wasOpen = false;
  bool due = false;
  elapsedMillis sinceOpen;
};

#endif
