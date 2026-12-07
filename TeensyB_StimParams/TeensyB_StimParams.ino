/*
  TeensyB_StimParams - firmware for TEENSY B: vibrissae piezo waveforms AND opto LED + PMT shutter, in one sketch.

  Independent stimulators, each started by its own TTL trigger from Teensy A (Bonsai):
    - PIEZO A: trigger on pin 33 -> plays the waveform of DAC channel A (MCP4728 on I2C).
    - PIEZO B: trigger on pin 34 -> plays the waveform of DAC channel B.
               (DAC channels C and D are not connected to anything and are held at 0.)
    - OPTO:    trigger on pin 35 -> closes the PMT shutter (pin 37), pulses the LED (pin 36), reopens.
  They do not block each other, so any of them can run alone or together in the same trial.

  Everything you would normally change is in the SETTINGS block just below. Nothing is set over serial;
  the Serial Monitor only shows what the sketch is doing. Open it to see which Teensy this is and the
  settings it was compiled with (send ? to print them again).

  The piezo part replaces SWGBE (waveform shapes and the MCP4728 output come from that sketch); the opto
  part is AlternatingFrameOpto v2.
*/

#include <IntervalTimer.h>
#include <Wire.h>
#include <Adafruit_MCP4728.h>
#include "TeensyID.h"

// =========================================================================================================
// =========================================================================================================
// ================================================ SETTINGS ===============================================

// ---- Piezo (vibrissae) waveforms -------------------------------------------------------------------------
// One line per piezo: DAC channel A = Piezo A, DAC channel B = Piezo B. Each plays when ITS trigger pin
// goes high:
//
//   delay -> [ pulse, gap ] x pulses        (no gap after the last pulse)
//
//   trigger    which trigger pin starts this channel: 33 (Piezo A trigger) or 34 (Piezo B trigger).
//              The two triggers are independent: either can start while the other is still playing.
//              Give both channels the same trigger pin to make them start together.
//   waveform   WAVE_WHALE (fast rise, slow fall), WAVE_SQUARE, WAVE_RAMP_UP, WAVE_RAMP_DOWN, WAVE_PYRAMID
//   pulseMs    length of one pulse (ms)
//   amplitude  peak output in DAC counts, 0-4095 (4095 = the DAC's supply voltage). 0 switches the channel
//              off. Values above what the piezo driver accepts are reduced to that limit (see
//              dacSupplyVolts / driverMaxInputVolts below), so 4095 here means "as much as the driver takes".
//   gapMs      time between the end of one pulse and the start of the next (ms)
//   pulses     number of pulses. 0 switches the channel off.
//   delayMs    wait after the trigger before the first pulse (ms); lets channels be offset from each other
//
// Default channel A (Piezo A, trigger 33): 10 whale pulses, 25 ms long, 25 ms apart (a 20 Hz train lasting
// 475 ms), full stroke. Channel B (Piezo B, trigger 34) is off until it is given an amplitude and pulses.
enum Waveform { WAVE_WHALE, WAVE_SQUARE, WAVE_RAMP_UP, WAVE_RAMP_DOWN, WAVE_PYRAMID };
struct PiezoSettings {
  int trigger;
  Waveform waveform;
  float pulseMs;
  int amplitude;
  float gapMs;
  int pulses;
  float delayMs;
};
constexpr int piezoChannels = 2;   // two piezos; DAC channels C and D are not connected
constexpr PiezoSettings piezo[piezoChannels] = {
  //  trigger  waveform     pulseMs  amplitude  gapMs  pulses  delayMs
  { 33,        WAVE_WHALE,  25,      4095,      25,    10,     0 },   // DAC channel A = Piezo A
  { 34,        WAVE_SQUARE, 0,       0,         0,     0,      0 },   // DAC channel B = Piezo B (off)
};

// Piezo driver limit. The DAC drives a PiezoDrive BD200, whose signal input range is 0-3 V (gain 67.7, so
// 3 V in = about 200 V out, the most the driver and the CTS NAC2228/NAC2229 benders are rated for). The
// DAC's full scale (4095) equals its supply voltage, so on a 5 V supply 4095 would put 5 V into a 3 V
// input. Amplitudes are therefore limited to driverMaxInputVolts: 2457 counts on a 5 V supply, 3722 on 3.3 V.
// Set dacSupplyVolts to the voltage actually on the MCP4728's VDD pin (measure it if unsure).
constexpr float dacSupplyVolts      = 5.0f;   // MCP4728 supply voltage (V)
constexpr float driverMaxInputVolts = 3.0f;   // largest voltage the piezo driver input accepts (V)

// ---- Opto stimulus MODE switches -------------------------------------------------------------------------
// Stimulus pattern: useAlternatingFrames
//   true  = frame-locked ALTERNATING pattern -- opto fires on odd (stim) frames only, off on even
//           (imaging) frames. Needs a frame clock (real 2P or internal gen).
//   false = CONTINUOUS -- an opto trigger runs a continuous pulse train for optoDurationSec (no frame
//           clock needed).
const bool useAlternatingFrames = false;

// PMT shutter control: useAlternatingShutter (only used when useAlternatingFrames is true)
//   true  = OPEN the shutter on non-stim (imaging) frames and re-close before each stim frame, so you
//           can image between stim frames. Auto-falls back to closed-whole-stim (Serial warning) when
//           frames are too fast, i.e. requires framePeriod >= 2*shutterActuationMs + minImagingWindowMs.
//   false = keep the shutter CLOSED for the whole stim.
const bool useAlternatingShutter = false;

// Frame source: frameSource (only used when useAlternatingFrames is true)
//   FRAME_2P        = external PrairieView / 2P frame sync on twoPhotonFramePin (pin 31).
//   FRAME_1P        = external Andor / 1P camera frame sync on onePhotonFramePin (pin 30).
//   FRAME_SIMULATED = the Teensy generates the frame clock INTERNALLY in software at internalFrameRateHz
//                     (nothing wired in, no jumper) -- for training mice on a Prairie-View-like flashing
//                     pattern with no microscope.
enum FrameSource { FRAME_2P, FRAME_1P, FRAME_SIMULATED };
const FrameSource frameSource = FRAME_2P;
const float internalFrameRateHz = 5.0;       // FRAME_SIMULATED frame rate (Hz); training default

// ---- Opto parameters ------------------------------------------------------------------------------------
// Opto pulse train, specified as duration + frequency + pulse width (the standard optogenetic
// parameterization). Duty cycle = optoPulseWidthMs * optoFreqHz (10% at 20 Hz / 5 ms). Keeping the pulse
// WIDTH fixed when you change the frequency is the physiologically correct behavior -- short pulses evoke
// clean single spikes; long (e.g. 50% duty) pulses risk depolarization block / ChR2 desensitization.
const int optoDurationSec        = 1;      // stimulation duration (s)
constexpr float optoFreqHz       = 20.0f;  // opto pulse frequency (Hz)
constexpr float optoPulseWidthMs = 5.0f;   // opto pulse width (ms); must be shorter than one period

// =========================================================================================================
// =========================================================================================================
// =========================================================================================================

// Define pins
const int onePhotonFramePin = 30;  // Andor (1P) camera frame-sync input   -- used when frameSource == FRAME_1P
const int twoPhotonFramePin = 31;  // PrairieView (2P) frame-sync input    -- used when frameSource == FRAME_2P
constexpr int piezoTrigPins[2] = { 33, 34 };  // Piezo A / Piezo B triggers in (from Teensy A / Bonsai digital outputs 33 / 34)
const int startPin       = 35;  // Opto start trigger (brief "go" pulse) in (from Teensy A / Bonsai digital output 35)
const int optoPin        = 36;  // Optogenetic LED pulses out
const int shutterPin     = 37;  // PMT shutter TTL (Bruker "Uncaging" BNC). Empirical: HIGH = CLOSED, LOW = OPEN.
// The MCP4728 DAC is on the default I2C bus (Wire: SDA pin 18, SCL pin 19).

// ---- Derived constants (computed from the parameters above; not meant to be edited) ---------------------
static_assert(optoPulseWidthMs * optoFreqHz < 1000.0f, "opto pulse width must be < one period (duty < 100%)");
constexpr unsigned long optoPeriodUs = (unsigned long)(1000000.0f / optoFreqHz + 0.5f);    // opto period (us)
constexpr unsigned long pulseOnUs    = (unsigned long)(optoPulseWidthMs * 1000.0f + 0.5f); // LED ON per pulse (us)
constexpr unsigned long pulseOffUs   = optoPeriodUs - pulseOnUs;                           // LED OFF per pulse (us)
const unsigned long internalFramePeriodUs = (unsigned long)(1000000.0 / internalFrameRateHz + 0.5); // internal frame period (us)
const int frameInputPin = (frameSource == FRAME_1P) ? onePhotonFramePin : twoPhotonFramePin; // active frame-sync pin

// ---- Shutter parameters ---------------------------------------------------------------------------------
// (Rarely changed.) PMT shutter timing.
const unsigned long shutterLeadMs = 100;        // PMT shutter closes this long BEFORE the stim (whole-stim wrap)
const unsigned long shutterLagMs  = 100;        // PMT shutter opens this long AFTER the stim (whole-stim wrap)
const unsigned long shutterActuationMs = 50;    // Measured PMT shutter open/close time (per-frame alternation)
const unsigned long shutterSettleMarginMs = 25; // Extra guard-band before arming opto in per-frame mode
const unsigned long minImagingWindowMs = 30;    // per-frame mode used only if the open window would exceed this
// Whole-stim opto arms after the lead pad, so the lead must cover the shutter's close time or opto could
// fire before the shutter has physically settled closed.
static_assert(shutterLeadMs >= shutterActuationMs, "shutterLeadMs must be >= shutterActuationMs");

// ---- Piezo parameters -----------------------------------------------------------------------------------
// (Rarely changed.)
const int piezoSampleRateHz = 5000;             // DAC update rate (samples per second)
const int dacMax = 4095;                        // 12-bit DAC full scale
// Largest amplitude allowed, in DAC counts (rounded down so the output never exceeds the driver's limit).
constexpr int piezoAmplitudeLimit = (driverMaxInputVolts >= dacSupplyVolts) ? 4095
                                    : (int)(driverMaxInputVolts / dacSupplyVolts * 4095.0f);
static_assert(dacSupplyVolts > 0.0f && driverMaxInputVolts > 0.0f, "piezo voltages must be positive");
// Every channel's trigger setting must be one of the two trigger pins.
constexpr bool piezoTriggersValid() {
  for (int ch = 0; ch < piezoChannels; ch++) {
    if (piezo[ch].trigger != piezoTrigPins[0] && piezo[ch].trigger != piezoTrigPins[1]) return false;
  }
  return true;
}
static_assert(piezoTriggersValid(), "piezo trigger must be 33 or 34 for every channel");
// The MCP4728 address differs between boxes (0x60 to 0x64 so far; the chip allows 0x60 to 0x67), so the
// sketch scans the whole range at startup and uses the first chip that answers. The same sketch works on
// every box; the address it found is shown in the Serial Monitor.
const uint8_t dacAddrFirst = 0x60;
const uint8_t dacAddrLast  = 0x67;

// "Whale" pulse shape: an asymmetric cosine, 0 -> full scale in the first 40% and back to 0 over the
// remaining 60%. 100 points, scaled 0-4095; stretched to pulseMs and scaled to amplitude when played.
const int whalePoints = 100;
const uint16_t whaleShape[whalePoints] = {
  0, 22, 54, 97, 153, 221, 299, 388, 488, 597, 715, 842, 976,
  1116, 1262, 1413, 1568, 1726, 1885, 2046, 2207, 2367, 2524,
  2679, 2830, 2976, 3117, 3250, 3377, 3495, 3604, 3704, 3793,
  3872, 3939, 3995, 4038, 4070, 4089, 4095, 4095, 4092, 4084,
  4070, 4050, 4025, 3995, 3959, 3918, 3872, 3820, 3764, 3704,
  3638, 3569, 3495, 3417, 3336, 3250, 3162, 3071, 2976, 2879,
  2780, 2679, 2576, 2472, 2367, 2260, 2153, 2046, 1939, 1832,
  1726, 1620, 1516, 1413, 1312, 1213, 1116, 1022, 930, 842,
  757, 675, 597, 523, 454, 388, 328, 272, 221, 174, 133, 97,
  67, 42, 22, 8, 0
};

// ---- State: identity ------------------------------------------------------------------------------------
ConnectionWatcher hostConnection;  // notices the Serial Monitor being opened

// ---- State: opto ----------------------------------------------------------------------------------------
// Hardware timer for the internal (simulated) frame clock (used only when frameSource == FRAME_SIMULATED).
IntervalTimer frameGenTimer;

// Frame timing (shared with the frame ISR / internal timer)
volatile unsigned long frameCounter = 0;
volatile unsigned long framePeriod = 0;          // most recent frame period (us)
volatile unsigned long lastFrameRiseTime = 0;    // micros() of the last external frame edge
volatile unsigned long frameStartUs = 0;         // micros() at the start of the current frame (either source)
volatile unsigned long frameHighDuration = 0;
volatile unsigned long frameLowDuration = 0;
volatile bool measuringHigh = true;

// Stimulation state
volatile bool stimulationActive = false;
volatile bool stimulationPending = false;        // waiting for the next odd frame to start
volatile bool optoArmed = false;                 // opto may fire ONLY when true (shutter confirmed CLOSED)
bool optoState = false;                          // current opto LED level (owned by driveOpto in loop())
unsigned long optoEdgeUs = 0;                    // micros() of the last opto edge (drives the pulse timing)
volatile unsigned long stimulationStartTime = 0; // written in the frame ISR (alternating) or loop() (continuous)
// A pulse is only started if it will finish this long before the next frame is due, so the LED is never
// on when an imaging frame begins. Covers frame-to-frame jitter in the scope/camera clock.
const unsigned long optoFrameGuardUs = 500;

// Shutter sequencer: non-blocking state machine in loop(), used by both stimulus patterns.
enum ShutterPhase { SHUTTER_IDLE, SHUTTER_LEAD, SHUTTER_STIM, SHUTTER_LAG };
ShutterPhase shutterPhase = SHUTTER_IDLE;
unsigned long shutterPhaseStart = 0;
// Watchdog: if the frame-locked stim never starts (no frame clock), reopen the shutter instead of
// holding it closed forever. Scaled to the measured frame period with a floor.
const unsigned long stimStartWatchdogFloorMs = 3000;
unsigned long stimStartWatchdogRunMs = stimStartWatchdogFloorMs;

// Per-frame shutter alternation state (loop() only)
bool alternatingShutterActive = false;           // runtime: useAlternatingShutter && frame rate feasible
unsigned long lastShutterFrame = 0;
unsigned long shutterFrameCloseAt = 0;           // millis() deadline to CLOSE before the next stim frame (0 = none)
unsigned long optoArmAt = 0;                     // millis() deadline to arm opto after a close settles (0 = none)

// Opto trigger debounce / rising-edge detect
const unsigned long debounceInterval = 1000;
unsigned long lastPressTime = 0;
bool prevStartPin = false;

// Serial logging
unsigned long startTime;
unsigned long lastPrintTime = 0;
const unsigned long printInterval = 5000;

// ---- State: piezo ---------------------------------------------------------------------------------------
Adafruit_MCP4728 dac;
bool dacFound = false;
uint8_t dacAddr = 0;
elapsedMillis sinceDacScan;

// The sample timer only counts ticks. All the piezo work (trigger, waveform, I2C) runs in loop(), one
// sample per tick, so nothing slow runs inside an interrupt.
IntervalTimer piezoTimer;
volatile uint32_t piezoTicksDue = 0;
uint32_t piezoTicksSkipped = 0;                  // samples dropped because the DAC was slow to respond

// Settings converted to samples (filled in by setup()).
bool piezoEnabled[piezoChannels] = { false, false };
uint32_t piezoPulseSamples[piezoChannels] = { 0, 0 };
uint32_t piezoGapSamples[piezoChannels]   = { 0, 0 };
uint32_t piezoDelaySamples[piezoChannels] = { 0, 0 };
uint32_t piezoTotalSamples[piezoChannels] = { 0, 0 };  // whole sequence for this channel: delay + pulses + gaps
int piezoAmplitude[piezoChannels] = { 0, 0 };          // amplitude after limiting to piezoAmplitudeLimit
int piezoTrigIndex[piezoChannels] = { 0, 0 };          // which trigger starts each channel: 0 = pin 33, 1 = pin 34

// One playback state per trigger pin (index 0 = pin 33, 1 = pin 34), so the two run independently.
uint32_t piezoLongestSamples[2] = { 0, 0 };      // length of the longest enabled channel on this trigger
bool piezoPlaying[2] = { false, false };
uint32_t piezoSampleIndex[2] = { 0, 0 };         // samples since this trigger
int piezoValue[piezoChannels] = { 0, 0 };        // value each channel should be at now
int piezoWritten[piezoChannels] = { -1, -1 };    // last value sent to each DAC channel (-1 = nothing sent yet)

// Piezo trigger edge detection, one per trigger pin. The trigger is a clean TTL from Teensy A, so it is not
// debounced: a rising edge is accepted once the pin reads HIGH on two samples in a row (0.2 to 0.4 ms
// after the edge).
bool piezoTrigPrev[2] = { false, false };
uint8_t piezoTrigHighCount[2] = { 0, 0 };

// ---- Helpers --------------------------------------------------------------------------------------------
// Status messages go out only when a program has the serial port open and there is room to send. With the
// USB cable connected but no Serial Monitor open, nothing reads the port; an unguarded print would
// eventually block for 120 ms and delay the stimulus that was just triggered.
bool monitorReady() {
  return Serial.dtr() && Serial.availableForWrite() >= 200;
}
void logLine(const char *msg) {
  if (monitorReady()) Serial.println(msg);
}

// Drive the PMT shutter. HIGH = CLOSED (PMTs protected), LOW = OPEN. Every operational shutter write goes
// through here (the boot LOW in setup() stays a direct digitalWrite).
void setShutter(bool closed) {
  digitalWrite(shutterPin, closed ? HIGH : LOW);
}

// Force the opto LED off and disarm it. Used before opening the shutter and at stim end so a pulse can
// never straddle a shutter-open (which would expose the PMTs). Opto is driven only from loop(), so no
// interrupt masking is needed here -- the frame ISR never touches optoPin / optoArmed / optoState.
void forceOptoOff() {
  optoArmed = false;
  optoState = false;
  digitalWrite(optoPin, LOW);
  optoEdgeUs = micros();
}

const char *waveformName(Waveform w) {
  switch (w) {
    case WAVE_WHALE:     return "whale";
    case WAVE_SQUARE:    return "square";
    case WAVE_RAMP_UP:   return "ramp up";
    case WAVE_RAMP_DOWN: return "ramp down";
    case WAVE_PYRAMID:   return "pyramid";
    default:             return "unknown";
  }
}

// Look for the DAC at every possible address. Returns true (and sets dacAddr) when one answers.
// Each address is probed with a bare I2C address check; the DAC library is started once, on the address
// that answered. (Calling dac.begin() for every address on every rescan uses up memory each time and
// would crash the Teensy after about 45 minutes with no DAC attached.)
bool findDac() {
  Wire.setClock(100000);                           // scan at standard speed
  for (uint8_t addr = dacAddrFirst; addr <= dacAddrLast; addr++) {
    Wire.beginTransmission(addr);
    if (Wire.endTransmission() != 0) continue;     // nothing answered at this address
    if (!dac.begin(addr)) continue;
    dacAddr = addr;
    Wire.setClock(1000000);                        // fast I2C; must be set AFTER dac.begin or it does not work
    for (int ch = 0; ch < piezoChannels; ch++) piezoWritten[ch] = -1;  // force both piezo channels to be written
    dac.setChannelValue(MCP4728_CHANNEL_C, 0);     // not connected: set to 0 once and leave alone
    dac.setChannelValue(MCP4728_CHANNEL_D, 0);
    return true;
  }
  return false;
}

void printDacStatus() {
  if (dacFound) {
    Serial.print(" DAC: MCP4728 found at address 0x");
    Serial.println(dacAddr, HEX);
  } else {
    Serial.println(" DAC: NO MCP4728 FOUND at any address from 0x60 to 0x67 - check wiring and power. Piezo output is OFF.");
  }
}

// Who am I, and how am I configured. Printed every time the Serial Monitor is opened and whenever a ? is sent.
void printIdentity() {
  printTeensyID("B", "TeensyB_StimParams", "Vibrissae piezo waveforms (triggers: pin 33 = A, pin 34 = B) + opto LED and PMT shutter (trigger pin 35)");
  printDacStatus();
  for (int ch = 0; ch < piezoChannels; ch++) {
    Serial.print(" Piezo "); Serial.print((char)('A' + ch));
    Serial.print(" (DAC channel "); Serial.print((char)('A' + ch));
    Serial.print(", trigger pin "); Serial.print(piezo[ch].trigger); Serial.print("): ");
    if (!piezoEnabled[ch]) { Serial.println("off"); continue; }
    Serial.print(piezo[ch].pulses); Serial.print(" x "); Serial.print(waveformName(piezo[ch].waveform));
    Serial.print(", "); Serial.print(piezoPulseSamples[ch] * 1000.0 / piezoSampleRateHz); Serial.print(" ms pulse, ");
    Serial.print(piezoGapSamples[ch] * 1000.0 / piezoSampleRateHz); Serial.print(" ms gap, amplitude ");
    Serial.print(piezoAmplitude[ch]); Serial.print(" ("); Serial.print(piezoAmplitude[ch] * dacSupplyVolts / dacMax);
    Serial.print(" V to the driver");
    if (piezo[ch].amplitude > piezoAmplitudeLimit) { Serial.print(", reduced from "); Serial.print(piezo[ch].amplitude); }
    Serial.print("), delay ");
    Serial.print(piezoDelaySamples[ch] * 1000.0 / piezoSampleRateHz); Serial.print(" ms (total ");
    Serial.print(piezoTotalSamples[ch] * 1000.0 / piezoSampleRateHz); Serial.println(" ms)");
  }
  Serial.print(" Opto: "); Serial.print(optoDurationSec); Serial.print(" s at "); Serial.print(optoFreqHz);
  Serial.print(" Hz, "); Serial.print(optoPulseWidthMs); Serial.println(" ms pulses");
  Serial.print(" Opto mode: useAlternatingFrames="); Serial.print(useAlternatingFrames);
  Serial.print(" useAlternatingShutter="); Serial.print(useAlternatingShutter);
  Serial.print(" frameSource=");
  if (frameSource == FRAME_2P)        { Serial.println("2P (PrairieView, pin 31)"); }
  else if (frameSource == FRAME_1P)   { Serial.println("1P (Andor, pin 30)"); }
  else { Serial.print("SIMULATED @ "); Serial.print(internalFrameRateHz); Serial.println(" Hz"); }
  if (piezoTicksSkipped > 0) {
    Serial.print(" Piezo samples skipped because the DAC was slow to respond: "); Serial.println(piezoTicksSkipped);
  }
  Serial.println(" Settings are at the top of the sketch. Send ? to show this again.");
}

// ---- Setup / loop ---------------------------------------------------------------------------------------
void setup() {
  // PMT shutter: drive LOW (= OPEN = normal imaging) as the very first action so pin 37 spends the least
  // possible time floating during boot. (External pull-downs on pin 37 AND optoPin/pin 36 are still
  // recommended to define both lines during the reset window before setup() runs.)
  pinMode(shutterPin, OUTPUT);
  digitalWrite(shutterPin, LOW);

  pinMode(optoPin, OUTPUT);
  digitalWrite(optoPin, LOW);
  // Internal pull-downs: a disconnected or unpowered trigger cable reads LOW instead of floating.
  pinMode(startPin, INPUT_PULLDOWN);
  pinMode(piezoTrigPins[0], INPUT_PULLDOWN);
  pinMode(piezoTrigPins[1], INPUT_PULLDOWN);

  Serial.begin(115200);

  // Piezo: convert the settings from ms to samples.
  for (int ch = 0; ch < piezoChannels; ch++) {
    piezoAmplitude[ch]    = constrain(piezo[ch].amplitude, 0, piezoAmplitudeLimit);
    piezoPulseSamples[ch] = (uint32_t)max(0L, lround(piezo[ch].pulseMs / 1000.0 * piezoSampleRateHz));
    piezoGapSamples[ch]   = (uint32_t)max(0L, lround(piezo[ch].gapMs   / 1000.0 * piezoSampleRateHz));
    piezoDelaySamples[ch] = (uint32_t)max(0L, lround(piezo[ch].delayMs / 1000.0 * piezoSampleRateHz));
    piezoTrigIndex[ch]    = (piezo[ch].trigger == piezoTrigPins[1]) ? 1 : 0;
    piezoEnabled[ch] = (piezo[ch].pulses > 0) && (piezoAmplitude[ch] > 0) && (piezoPulseSamples[ch] > 0);
    if (piezoEnabled[ch]) {
      const int t = piezoTrigIndex[ch];
      piezoTotalSamples[ch] = piezoDelaySamples[ch] + (uint32_t)piezo[ch].pulses * piezoPulseSamples[ch]
                              + (uint32_t)(piezo[ch].pulses - 1) * piezoGapSamples[ch];
      if (piezoTotalSamples[ch] > piezoLongestSamples[t]) piezoLongestSamples[t] = piezoTotalSamples[ch];
    }
  }

  // Piezo: DAC, trigger and sample clock.
  Wire.begin();
  dacFound = findDac();
  sinceDacScan = 0;
  for (int t = 0; t < 2; t++) {
    piezoTrigPrev[t] = (digitalRead(piezoTrigPins[t]) == HIGH);  // a line already HIGH at boot is not a trigger
  }
  piezoTimer.begin(piezoSampleTick, 1000000.0 / piezoSampleRateHz);

  // Opto frame source: internal software clock, or an external camera/scope frame sync.
  if (frameSource == FRAME_SIMULATED) {
    frameGenTimer.begin(internalFrameTick, internalFramePeriodUs);
  } else {
    pinMode(frameInputPin, INPUT_PULLDOWN);  // no phantom frames if the frame cable is unplugged
    attachInterrupt(digitalPinToInterrupt(frameInputPin), measureFramePeriod, CHANGE);
  }

  startTime = millis();
}

void loop() {
  // Identify ourselves when the Serial Monitor is opened, or when asked with a ?.
  bool showIdentity = hostConnection.update(teensyIdentityWaitMs);
  while (Serial.available() > 0) {
    if (Serial.read() == '?') showIdentity = true;
  }
  if (showIdentity) printIdentity();

  // ---- Opto ----
  // Start on a RISING edge of startPin (a brief "go" pulse), debounced -- exactly one sequence per pulse,
  // so a held/long trigger line cannot auto-repeat. Ignored if a sequence is already in flight, so a
  // stray re-trigger can't reopen the shutter mid-stim.
  bool startPinHigh = (digitalRead(startPin) == HIGH);
  if (startPinHigh && !prevStartPin && (millis() - lastPressTime >= debounceInterval)) {
    lastPressTime = millis();
    if (shutterPhase == SHUTTER_IDLE && !stimulationActive && !stimulationPending) {
      setShutter(true);  // CLOSE shutter at the trigger edge
      shutterPhase = SHUTTER_LEAD;
      shutterPhaseStart = millis();
      logLine("Opto trigger: shutter CLOSED (pin 37 HIGH); stim starts after lead pad.");
    }
  }
  prevStartPin = startPinHigh;

  // Periodic logging (frame clock; only meaningful in alternating-frame mode).
  if (useAlternatingFrames && millis() - startTime >= printInterval && (millis() - lastPrintTime >= printInterval)
      && monitorReady()) {
    lastPrintTime = millis();
    Serial.print("Elapsed (s): "); Serial.print((millis() - startTime) / 1000);
    Serial.print("  Frame period (ms): "); Serial.print(framePeriod / 1000.0);
    Serial.print("  Frames: "); Serial.println(frameCounter);
  }

  // Deactivate stimulation after the specified duration (force opto off first).
  if (stimulationActive && (millis() - stimulationStartTime) >= (unsigned long)optoDurationSec * 1000UL) {
    forceOptoOff();
    stimulationActive = false;
    stimulationStartTime = 0;
  }

  // Shutter sequencer: CLOSE -> lead pad -> stim -> lag pad -> OPEN.
  switch (shutterPhase) {
    case SHUTTER_LEAD:
      // Hold the shutter closed for the lead pad, then start the stim.
      if (millis() - shutterPhaseStart >= shutterLeadMs) {
        shutterPhase = SHUTTER_STIM;
        shutterPhaseStart = millis();
        optoArmed = true;            // shutter has settled CLOSED after the lead pad -> opto may fire
        optoEdgeUs = micros() - pulseOffUs;  // first pulse may start at once
        lastShutterFrame = frameCounter;
        shutterFrameCloseAt = 0;
        optoArmAt = 0;
        if (!useAlternatingFrames) {
          // Continuous train: starts now, no frame clock involved.
          alternatingShutterActive = false;
          stimulationStartTime = millis();
          stimulationActive = true;
        } else {
          stimulationPending = true;   // frame machinery starts the stim on the next odd frame
          // Scale the "stim never started" watchdog to the measured frame period; floor covers no-frames.
          unsigned long framePeriodMs = framePeriod / 1000UL;
          stimStartWatchdogRunMs = stimStartWatchdogFloorMs;
          if (4UL * framePeriodMs > stimStartWatchdogRunMs) stimStartWatchdogRunMs = 4UL * framePeriodMs;
          // Per-frame alternation only if an imaging window remains after the shutter closes/opens each frame.
          // framePeriodMs == 0 means no period has been measured yet -- distinct from "frames too fast".
          alternatingShutterActive = useAlternatingShutter && (framePeriodMs > 0) &&
              (framePeriodMs >= (2UL * shutterActuationMs + minImagingWindowMs));
          if (useAlternatingShutter && !alternatingShutterActive) {
            if (framePeriodMs == 0) {
              logLine("Alternate-shutter: no frame period measured yet -- shutter stays CLOSED for the whole stim.");
            } else {
              logLine("Alternate-shutter: frames too fast -- shutter stays CLOSED for the whole stim.");
            }
          }
        }
      }
      break;
    case SHUTTER_STIM:
      // Per-frame shutter alternation (if enabled and the frame rate allows it).
      if (alternatingShutterActive && stimulationActive) {
        driveShutterPerFrame();
      }
      // Stim fully complete (both flags clear) -> disarm opto, ensure CLOSED, then run the lag pad.
      if (!stimulationPending && !stimulationActive) {
        forceOptoOff();
        alternatingShutterActive = false;
        shutterFrameCloseAt = 0;
        optoArmAt = 0;
        setShutter(true);            // ensure CLOSED entering the lag pad (per-frame may have opened it)
        shutterPhase = SHUTTER_LAG;
        shutterPhaseStart = millis();
      }
      // Safety watchdog: if no frame ever started the stim, do not hold the shutter closed forever.
      // Cancel the pending start atomically w.r.t. the frame ISR so we can't reopen just as a stim begins.
      else if (stimulationPending && (millis() - shutterPhaseStart >= stimStartWatchdogRunMs)) {
        noInterrupts();
        bool startedInTime = stimulationActive;
        if (!startedInTime) stimulationPending = false;
        interrupts();
        if (!startedInTime) {
          forceOptoOff();
          alternatingShutterActive = false;
          setShutter(false);
          shutterPhase = SHUTTER_IDLE;
          logLine("Shutter sequencer: no frames started the stim -- shutter reopened (check frame source).");
        }
      }
      break;
    case SHUTTER_LAG:
      // Hold the shutter closed for the lag pad, then reopen.
      if (millis() - shutterPhaseStart >= shutterLagMs) {
        setShutter(false);           // OPEN shutter -- normal imaging
        shutterPhase = SHUTTER_IDLE;
        logLine("Opto done: shutter OPEN (pin 37 LOW).");
      }
      break;
    case SHUTTER_IDLE:
    default:
      break;
  }

  // Service the non-blocking opto pulse train (uses the latest optoArmed / stim state set above).
  driveOpto();

  // ---- Piezo ----
  drivePiezo();
}

// ---- Frame sources --------------------------------------------------------------------------------------
// Per-frame stim bookkeeping, called once per new frame by both frame sources. Opto emission itself is
// handled in loop() (driveOpto), so this stays short (safe inside an ISR / timer callback).
void onNewFrame() {
  frameStartUs = micros();
  frameCounter++;
  if (stimulationPending && (frameCounter % 2 != 0)) {
    stimulationPending = false;
    stimulationActive = true;
    stimulationStartTime = millis();
  }
}

// External frame sync (CHANGE on frameInputPin: pin 31 for 2P, pin 30 for 1P). Counts a frame on each
// rising edge and measures the frame period (high + low) on the falling edge.
void measureFramePeriod() {
  unsigned long currentTime = micros();
  if (digitalRead(frameInputPin) == HIGH) {         // rising edge = start of a new frame
    if (!measuringHigh) {
      frameLowDuration = currentTime - lastFrameRiseTime;
      measuringHigh = true;
    }
    lastFrameRiseTime = currentTime;
    onNewFrame();
  } else {                                          // falling edge
    if (measuringHigh) {
      frameHighDuration = currentTime - lastFrameRiseTime;
      measuringHigh = false;
      framePeriod = frameHighDuration + frameLowDuration;
    }
    lastFrameRiseTime = currentTime;
  }
}

// Internal frame clock (training / no 2P). Ticks a frame every internalFramePeriodUs with a known period.
void internalFrameTick() {
  framePeriod = internalFramePeriodUs;
  onNewFrame();
}

// ---- Non-blocking opto pulse generator ------------------------------------------------------------------
// Called from loop() every iteration, and again between DAC writes while a piezo waveform plays, so edges
// land within a few tens of microseconds of target. Emits the pulse train ONLY while a stim is active and the
// shutter is confirmed closed (optoArmed). optoArmed==true implies the shutter was commanded CLOSED >=
// shutterActuationMs ago, so the LED never fires while the shutter is open or still moving. It runs in
// loop() thread context alongside the shutter writes, so there is no ISR race.
// In alternating-frame mode pulses are also kept inside the odd (stim) frames: one that would not finish
// before the next frame is not started, and one still on at a frame edge is cut off.
void driveOpto() {
  // Snapshot the frame state together so the count and its start time belong to the same frame.
  noInterrupts();
  const unsigned long fc = frameCounter;
  const unsigned long frameStart = frameStartUs;
  const unsigned long period = framePeriod;
  const bool active = stimulationActive;
  interrupts();
  const bool stimFrame = !useAlternatingFrames || (fc % 2 != 0);  // continuous mode: every moment is a "stim frame"
  const unsigned long now = micros();

  if (optoState) {
    // LED currently ON -> end the pulse after pulseOnUs, or at once if the stim frame is over (a new
    // imaging frame started, the stim ended, or opto was disarmed). A pulse never runs into an imaging frame.
    if ((now - optoEdgeUs >= pulseOnUs) || !stimFrame || !active || !optoArmed) {
      digitalWrite(optoPin, LOW);
      optoState = false;
      optoEdgeUs = now;
    }
  } else if (active && optoArmed && stimFrame && (now - optoEdgeUs >= pulseOffUs)) {
    // LED off -> start a pulse. In alternating-frame mode, only if the whole pulse fits in what is left of
    // this stim frame (period == 0 means no frame period measured yet; the clip above still protects that case).
    const bool fits = !useAlternatingFrames || (period == 0) ||
        ((now - frameStart) + pulseOnUs + optoFrameGuardUs <= period);
    if (fits) {
      digitalWrite(optoPin, HIGH);
      optoState = true;
      optoEdgeUs = now;
    }
  }
}

// ---- Per-frame shutter driver ---------------------------------------------------------------------------
// Alternating mode with a feasible frame rate: open the PMT shutter on non-stim (even) frames for imaging
// and close it before each stim (odd) frame. optoArmed is armed only after a close has had shutterActuationMs
// to settle, and forceOptoOff() guarantees the LED is off before every open.
void driveShutterPerFrame() {
  unsigned long fc = frameCounter;                  // snapshot once (avoid TOCTOU across compare/store/parity)
  if (fc != lastShutterFrame) {                     // a new frame edge arrived
    lastShutterFrame = fc;
    unsigned long framePeriodMs = framePeriod / 1000UL;
    if (fc % 2 == 0) {
      // Imaging (even) frame: force the LED off (also disarms), open the shutter, and schedule the close
      // so the shutter is shut shutterActuationMs before the next stim frame begins.
      forceOptoOff();
      optoArmAt = 0;
      setShutter(false);                            // OPEN for imaging
      shutterFrameCloseAt = millis() +
          (framePeriodMs > shutterActuationMs ? framePeriodMs - shutterActuationMs : 0);
    } else if (shutterFrameCloseAt != 0) {
      // Stim (odd) frame but the scheduled close hasn't run yet (frame arrived early): close now and arm
      // opto only after it settles (+ margin). Opto may miss this frame -- the safe direction.
      setShutter(true);
      shutterFrameCloseAt = 0;
      optoArmAt = millis() + shutterActuationMs + shutterSettleMarginMs;
    }
  }
  // Execute a scheduled close before the upcoming stim frame.
  if (shutterFrameCloseAt != 0 && millis() >= shutterFrameCloseAt) {
    setShutter(true);                               // CLOSE before the upcoming stim frame
    shutterFrameCloseAt = 0;
    optoArmAt = millis() + shutterActuationMs + shutterSettleMarginMs;  // arm after close settles (+ margin)
  }
  // Arm opto after the shutter has settled closed.
  if (optoArmAt != 0 && millis() >= optoArmAt) {
    optoArmed = true;
    optoArmAt = 0;
  }
}

// ---- Piezo waveform generator ---------------------------------------------------------------------------
// Sample clock: called by piezoTimer at piezoSampleRateHz. Kept to one line on purpose.
void piezoSampleTick() {
  piezoTicksDue++;
}

// Value (0-amplitude) channel ch should output n samples after its trigger.
int piezoSample(int ch, uint32_t n) {
  if (!piezoEnabled[ch] || n < piezoDelaySamples[ch] || n >= piezoTotalSamples[ch]) return 0;
  const uint32_t pulseLen = piezoPulseSamples[ch];
  const uint32_t pos = (n - piezoDelaySamples[ch]) % (pulseLen + piezoGapSamples[ch]);  // position within pulse + gap
  if (pos >= pulseLen) return 0;                                                        // in the gap
  const float phase = (pulseLen > 1) ? (float)pos / (float)(pulseLen - 1) : 0.0f;       // 0 at pulse start, 1 at its end
  const float amp = (float)piezoAmplitude[ch];
  float value = 0.0f;
  switch (piezo[ch].waveform) {
    case WAVE_SQUARE:
      value = amp;
      break;
    case WAVE_RAMP_UP:
      value = amp * phase;
      break;
    case WAVE_RAMP_DOWN:
      value = amp * (1.0f - phase);
      break;
    case WAVE_PYRAMID:
      value = amp * (phase < 0.5f ? 2.0f * phase : 2.0f * (1.0f - phase));
      break;
    case WAVE_WHALE:
    default: {
      // Stretch the 100-point shape over the whole pulse, interpolating between points, so the pulse
      // always starts and ends at 0 whatever its length.
      const float x = phase * (whalePoints - 1);
      int i = (int)x;
      if (i >= whalePoints - 1) i = whalePoints - 2;
      const float frac = x - i;
      const float shape = whaleShape[i] + (whaleShape[i + 1] - whaleShape[i]) * frac;  // 0-4095
      value = amp * shape / (float)dacMax;
      break;
    }
  }
  return constrain((int)lroundf(value), 0, piezoAmplitudeLimit);
}

// Rising edge on trigger pin t (0 = pin 33, 1 = pin 34) -> start the waveform on every enabled channel
// assigned to that trigger. The other trigger's channels are not touched.
void pollPiezoTrigger(int t) {
  const bool high = (digitalRead(piezoTrigPins[t]) == HIGH);
  if (!high) {
    piezoTrigPrev[t] = false;
    piezoTrigHighCount[t] = 0;
    return;
  }
  if (piezoTrigPrev[t]) return;                     // still the same pulse
  piezoTrigHighCount[t]++;
  if (piezoTrigHighCount[t] < 2) return;            // wait for a second HIGH sample
  piezoTrigPrev[t] = true;
  piezoTrigHighCount[t] = 0;
  // A trigger that arrives while its own waveform is still playing is ignored.
  if (!piezoPlaying[t] && piezoLongestSamples[t] > 0) {
    piezoPlaying[t] = true;
    piezoSampleIndex[t] = 0;
    if (!dacFound)   logLine("Piezo trigger received, but NO DAC FOUND - nothing played.");
    else if (t == 0) logLine("Piezo trigger on pin 33: waveform started.");
    else             logLine("Piezo trigger on pin 34: waveform started.");
  }
}

// Runs every loop(): takes one sample tick if one is due, and keeps looking for the DAC if it is missing.
void drivePiezo() {
  // No DAC yet: look again once a second (never mid-opto, the scan takes a few ms), and say so when it appears.
  if (!dacFound && sinceDacScan >= 1000 && shutterPhase == SHUTTER_IDLE) {
    sinceDacScan = 0;
    dacFound = findDac();
    if (dacFound && monitorReady()) printDacStatus();
  }

  // Take one sample tick, if one is due.
  noInterrupts();
  const uint32_t due = piezoTicksDue;
  if (due > 0) piezoTicksDue = due - 1;
  if (due > (uint32_t)piezoSampleRateHz / 10) {     // more than 100 ms behind (I2C stalled): drop the backlog
    piezoTicksSkipped += piezoTicksDue;             // instead of racing to catch up
    piezoTicksDue = 0;
  }
  interrupts();
  if (due == 0) return;

  pollPiezoTrigger(0);
  pollPiezoTrigger(1);

  // Work out what each channel should be at for this sample. Each channel follows its own trigger.
  for (int ch = 0; ch < piezoChannels; ch++) {
    const int t = piezoTrigIndex[ch];
    piezoValue[ch] = piezoPlaying[t] ? piezoSample(ch, piezoSampleIndex[t]) : 0;
  }
  for (int t = 0; t < 2; t++) {
    if (!piezoPlaying[t]) continue;
    piezoSampleIndex[t]++;
    if (piezoSampleIndex[t] > piezoLongestSamples[t]) {  // one extra sample, so every channel is written back to 0
      piezoPlaying[t] = false;
    }
  }

  // Send the values to the DAC. Only channels whose value changed are written, which keeps the I2C traffic
  // well inside one sample period. The opto pulse train is serviced between writes so a DAC write (about
  // 40 us) never delays an LED edge by more than that.
  if (dacFound) {
    const MCP4728_channel_t dacChannel[piezoChannels] = { MCP4728_CHANNEL_A, MCP4728_CHANNEL_B };
    for (int ch = 0; ch < piezoChannels; ch++) {
      if (piezoValue[ch] != piezoWritten[ch]) {
        if (dac.setChannelValue(dacChannel[ch], piezoValue[ch])) {
          piezoWritten[ch] = piezoValue[ch];
        }  // on failure piezoWritten is left alone, so the write is retried on the next sample
        driveOpto();
      }
    }
  }
}
