# Bonsai Behavior

Bonsai workflows and Teensy firmware for the behavior rig (2P / 1P imaging).

| Folder | What is in it |
|---|---|
| `Bonsai/` | The workflows, named by rig. Moore Bonsai Box: `Pavlovian-Conditioning-Bruker-PrairieView`, `Instrumental-Conditioning-Bruker-PrairieView`, `Vibrissae-Stimulation-Bruker-PrairieView`, `Optogenetic-Stimulation-Bruker-PrairieView`, and the same four ending in `-Andor-iXonUltra`. Abdelfattah Bonsai Box: `Vibrissae-Stimulation-Teledyne-Kinetix22`, `Vibrissae-Stimulation-Leica-Stellaris` |
| `TeensyA_FirmataDAQ/` | Firmware for **Teensy A**, the behavior DAQ that Bonsai talks to |
| `TeensyB_StimParams/` | Firmware for **Teensy B**: vibrissae piezo waveforms + opto LED and PMT shutter |
| `Tools/` | `Find-Teensys.bat`: lists which COM port is which Teensy |

## Which Teensy is which

- Double-click `Tools/Find-Teensys.bat`. It lists every Teensy with its COM port and identity:

  ```
  COM3   TEENSY A  -  TeensyA_FirmataDAQ    Teensy 4.1   serial ...   <- use this port in Bonsai
  COM4   TEENSY B  -  TeensyB_StimParams    Teensy 4.1   serial ...
  ```

  The **Abdelfattah Bonsai Box** (the reference box) on the lab PC (since 2026-12-09): Teensy A is
  **COM3** (serial 16407120) and Teensy B is **COM4** (serial 16406180). All workflows except the
  `-Bruker-PrairieView` and `-Andor-iXonUltra` ones are saved with COM3. On the previous lab laptop the two were the other way round (Teensy A on COM4).

  The **Moore Bonsai Box** on its own PC (since 2026-12-15): Teensy A is **COM5** (serial 10329700)
  and Teensy B is **COM19** (serial 16027300). The `-Bruker-PrairieView` and `-Andor-iXonUltra` workflows are saved with COM5. This box
  is connected to Prairie View and the Andor iXon Ultra; the Abdelfattah Bonsai Box is connected to the
  Teledyne Kinetix-22 and the Leica Stellaris.

  Windows assigns COM numbers per PC, so on another computer or after moving USB ports, check with
  `Find-Teensys.bat` and change the CreateArduino node if needed.

  Close Bonsai and the Arduino Serial Monitor first; a port open elsewhere shows as "in use".
- Or open the Arduino Serial Monitor on a port: every sketch prints TEENSY A or TEENSY B, the sketch
  name, the board and its serial number 5 s after the monitor is opened (also after an upload). On
  either Teensy, send `?` to print it again at once. The message cannot show the COM port number; the
  Teensy does not know it. Use `Find-Teensys.bat` or the IDE's Tools > Port menu for that.
- **Teensy A's Serial Monitor must be closed before starting Bonsai.** A COM port can be open in only
  one program at a time, and Bonsai needs Teensy A's. Teensy B's monitor can stay open, because
  Bonsai never opens that port (Teensy B is driven by TTL lines only).
- Both sketches must be uploaded once for this to work; a Teensy still running an older sketch
  shows as "no identity received".

## Arduino setup on a new PC

- Arduino IDE 2 + Teensy boards: File > Preferences > Additional boards manager URLs, add
  `https://www.pjrc.com/teensy/package_teensy_index.json`, then Boards Manager > install "Teensy".
- Library Manager: "Adafruit MCP4728" (accept "install all" so Adafruit BusIO comes with it). Needed
  for `TeensyB_StimParams`.
- Library Manager: "Firmata" (2.5.9 tested). Needed for `TeensyA_FirmataDAQ`; the Teensy package (1.62)
  does not include it. Servo, Wire and IntervalTimer come with the Teensy package.
- Patch the Firmata library once per PC so it uses the Teensy 4.1 pin map. Open
  `Documents\Arduino\libraries\Firmata\Boards.h`, find the line `#elif defined(__IMXRT1062__)` under
  "Teensy 4.0 and Teensy 4.1", and add these three lines directly below it (if the Firmata folder is not
  there, look in `%LOCALAPPDATA%\Arduino15\libraries\Firmata`; on some PCs it is installed there):

  ```
  #if !defined(TEENSY40) && !defined(TEENSY41) && defined(ARDUINO_TEENSY41)
    #define TEENSY41
  #endif
  ```

  Without it the library assumes a Teensy 4.0 and `TeensyA_FirmataDAQ` stops with a build error that
  says so. Updating or reinstalling the Firmata library removes the patch; add it again.
- Tools > Board > Teensy 4.1, Tools > USB Type > Serial.
- The Arduino IDE is only needed to change the firmware. A box whose Teensys are already
  programmed runs without it.

## Bonsai setup on a new PC

- Install Bonsai 2.9.3 (bonsai-rx.org). In Tools > Manage Packages install: Bonsai - Starter Pack,
  Bonsai - Arduino Library (2.9.0), Bonsai - Numerics Library (0.10.0), Bonsai - PointGrey Library
  (2.4.1). These are the versions the workflows were last run with.
- Do not press "Update All" in the package manager. It also updates shared libraries (OpenTK and
  others) past what Bonsai 2.9.3 can load, and Bonsai then fails to open workflows.
- Behavior camera: install the FlyCapture2 SDK (x64) and add its `bin64` folder to the PATH.
  The camera keeps its own settings (30 fps, embedded frame counter and timestamp) in memory
  channel 1, so they come with the camera.
- Clone this repository, plug in the box, and run `Tools/Find-Teensys.bat`. Windows gives the
  Teensys different COM numbers on each PC: open each workflow you use and set the CreateArduino
  node's PortName to the port listed for TEENSY A.
- Data is written to `Documents\Temp Bonsai Data` of the logged-in user; nothing to configure.
  (Saved workflows may show another PC's path in the file-name fields; it is replaced at start.)

---

# Teensy 4.1 A

## Pins

```
26 DIGITAL OUTPUT - TRIGGER SOLENOID A (REWARD) - CHANNEL 3
25 DIGITAL OUTPUT - TRIGGER SOLENOID B (FAILURE) - CHANNEL 4
24 DIGITAL INPUT - CAPACITIVE SENSOR A - DIRECT CONNECTION (the lick input every workflow uses)
11 DIGITAL INPUT - CAPACITIVE SENSOR B - DIRECT CONNECTION
10 DIGITAL OUTPUT - ANDOR OR LEICA ACQUISITION START - CHANNEL 6
 9 DIGITAL OUTPUT - PRAIRIE VIEW OR TELEDYNE KINETIX-22 ACQUISITION START - CHANNEL 5

14 ANALOG INPUT (A0) - OPTO LED OUTPUT - CHANNEL 9
15 ANALOG INPUT (A1) - PRAIRIE VIEW OR TELEDYNE KINETIX-22 FRAME COUNTER - CHANNEL 1
16 ANALOG INPUT (A2) - ANDOR OR LEICA FRAME COUNTER - CHANNEL 2
17 ANALOG INPUT (A3) - SOLENOID A (REWARD) TRIGGER - DIGITAL OUTPUT 26
18 ANALOG INPUT (A4) - SOLENOID B (FAILURE) TRIGGER - DIGITAL OUTPUT 25
19 ANALOG INPUT (A5) - ROTARY ENCODER - DIRECT CONNECTION
20 ANALOG INPUT (A6) - PIEZO TRIGGER A - DIGITAL OUTPUT 33
21 ANALOG INPUT (A7) - PIEZO TRIGGER B - DIGITAL OUTPUT 34
22 ANALOG INPUT (A8) - CAPACITIVE SENSOR A - DIRECT CONNECTION
23 ANALOG INPUT (A9) - CAPACITIVE SENSOR B - DIRECT CONNECTION
```

This is the wiring of the **downstairs box**, which is the reference. Along the digital edge the wires
run 26, 25, 24, (3.3V, empty), (12, empty), 11, 10, 9. Wire colours on the reference box: solenoid A dark green,
solenoid B dark blue, capacitive sensor A light purple (pins 24 and 22), capacitive sensor B brown
(pins 11 and 23). The upstairs box (Moore Bonsai Box) uses the same pins since 2026-12-15, but its two lick
wire colours are the other way round: sensor A brown, sensor B light purple.

## Firmware: TeensyA_FirmataDAQ (formerly StandardFirmata)

- Upload once; it stays loaded.
- Use this sketch, not File > Examples > Firmata > StandardFirmata. It samples at 1 kHz by default;
  the stock example defaults to one sample every 19 ms (about 50 Hz) unless the host asks for faster.
- Bonsai also requests 1 ms (CreateArduino > SamplingInterval = 1). If that is ever left at a larger
  value the analog rate drops to match, whatever the firmware default is.
- It prints its identity only when the port is opened and no Firmata command arrives for 5 s (a person
  with the Serial Monitor). Bonsai sends its first command 2 s after opening the port, so the text
  stays out of a Bonsai session; if it ever did arrive, Bonsai ignores it.
- Sending `?` from the Serial Monitor prints the identity again. A `?` is only treated that way until
  the first Firmata command arrives after the port is opened, so it cannot disturb a Bonsai session.
- The sample clock starts when the port is first opened after power-on, so the rate is 1 kHz from the
  first sample however long the Teensy has been powered. If the USB link stalls for more than 1 s the
  missed samples are dropped, not sent late in a burst.
- It is built with the Teensy 4.1 pin map (55 pins, A0-A17), which needs the Firmata library patch in
  "Arduino setup on a new PC"; the sketch refuses to build without it. Firmware built before that
  patch used the Teensy 4.0 map (40 pins, A0-A13). Pins 0-27 are the same in both, and every pin used
  here is in that range, so a Teensy still running the older build works with the workflows as is.

## Bonsai workflow defaults

There are two boxes. Upstairs: Prairie View (2P) and the Andor 1P camera. Downstairs: the Teledyne
Kinetix-22 and the Leica FLIM scope. The `-Andor-iXonUltra` workflows and `Vibrissae-Stimulation-Leica-Stellaris` are saved with the
**Andor / Leica** pins; all others have the **Prairie View / Kinetix-22** pins. These are the only two pins
that differ between rigs:

| Rig | Acquisition start (Sync Recording, both DigitalOutput nodes, and Outputs Low At End) | Frame counter (AnalogInput) |
|---|---|---|
| Prairie View / Kinetix-22 (all other workflows) | 9 (Channel 5) | A1 (Channel 1) |
| Andor / Leica (`-Andor-iXonUltra` and `-Leica-Stellaris`) | 10 (Channel 6) | A2 (Channel 2) |

All other pins are the same on every rig: lick input 24, cue/piezo trigger 33, opto trigger 35,
reward solenoid 26, failure solenoid 25, opto LED A0, solenoid A A3, solenoid B A4,
rotary encoder A5, piezo trigger A6, capacitive sensor A8.
The former ReVolt workflow did not record the rotary encoder (A5).

### Settings (same in all workflows, except the COM port and recording duration)

- COM port: COM3 (CreateArduino node), which is Teensy A on the Abdelfattah Bonsai Box. Teensy B
  (COM4 there) is not opened by Bonsai. On the Moore Bonsai Box, Teensy A is COM5
  (saved in the `-Bruker-PrairieView` and `-Andor-iXonUltra` workflows) and Teensy B is COM19.
- Recording duration: 30 min in the `-Bruker-PrairieView` and `-Andor-iXonUltra` workflows, 5 min in
  `-Teledyne-Kinetix22` and `-Leica-Stellaris` (Timer under Recording Duration). Everything stops when it
  fires.
- Sync pulse: one 0.25 s pulse on the sync pin, sent 1 s after the frame counter channel has
  started recording (Sync Recording row: Analog Recording Started > Take > Delay; change the Delay
  to change the 1 s). The scope or camera start therefore shows up in `FrameCounter-.csv` about
  1 s into the file. Without the delay the Kinetix started about 0.5 s before the analog recording
  and its start was not recorded. The Kinetix frame line is low when idle and high while
  acquiring; the gaps between frames are too short to see at 1 kHz, so only the start and end
  edges are usable. Make the Bonsai recording a few seconds longer than the camera acquisition to
  capture the end edge as well.
  Tested on the rig in `Vibrissae-Stimulation-Teledyne-Kinetix22` (2026-12-09) and all eight
  Moore Bonsai Box workflows (2026-12-15); `-Leica-Stellaris` has not been run with it yet.
- Output folder: `Documents\Temp Bonsai Data` of whoever is logged in (built from `%USERPROFILE%`).
  The folder is created if missing. Every file name gets a timestamp suffix.
- Behavior camera: FlyCapture (Point Grey). Needs the FlyCapture2 SDK (x64) installed, with its
  `bin64` folder on the PATH, and the Bonsai.PointGrey package.

### Files written

- `BehaviorCam-.avi`: behavior camera video, 1280x1024, 30 fps.
- `BehaviorCamFrames-.csv`: one row per video frame: embedded frame counter, embedded timestamp,
  PC timestamp. The two embedded columns are only valid if Frame Counter and Timestamp are switched
  on under Embedded Image Info in FlyCap2 and saved to a camera memory channel; otherwise they hold
  pixel values.
- One CSV per analog channel (rotary encoder, capacitive sensor, vibrissae piezo, reward solenoid,
  frame counter, and `OptoLED-.csv` in the optogenetic workflow): value and PC timestamp per sample.

### Sampling

- Teensy A sends each analog channel once per millisecond (1 kHz), which is its fastest rate.
- The PC timestamps mark when Bonsai received each sample, not when the Teensy took it. They jitter
  by up to about 20 ms because USB delivers samples in bursts. Within one file, use the row number as
  the time base (row N = N ms after that file's first sample) and the timestamp column only as a check.
- Each channel's file starts when that channel was switched on, a few ms apart from the others, so
  row N of one file is not exactly the same instant as row N of another. To line channels up, use an
  event that appears in both, or the first-row timestamps.
- Analog CSVs have no header row (columns are value, PC timestamp); `BehaviorCamFrames-.csv` has one.
  The camera's embedded timestamp is the camera's raw clock word, not seconds, and needs decoding.
- All analog CSVs from one recording should have nearly the same number of rows, about 1000 per
  second. A large mismatch means samples were dropped.

### Trial logic

- **Pavlovian:** cue, then reward 2 s after cue onset on every trial, whether or not the mouse licks.
- **Instrumental:** cue, then a 2 s response window. A lick onset in the window is a hit. The outcome
  (reward on 26 for a hit, failure solenoid on 25 for a miss) is delivered 2.5 s after cue onset in
  both cases, so reward timing relative to the cue is fixed and separable from Pavlovian.
- **Vibrissae stimulation / Optogenetic stimulation:** one 0.25 s trigger pulse per trial, no lick
  requirement.
- A new ITI is drawn every trial, but the draw is applied to the following trial.
- When the recording time is up, every trigger and solenoid output is written LOW (the Outputs Low At
  End branch), so a pulse cut off by the end of the recording cannot leave a valve open. Pressing Stop
  by hand in the middle of a pulse is NOT covered: check the reward valve is closed if you do that.
- After the recording time, recording and trials stop but Bonsai still shows the workflow as running.
  Press Stop.
- Do not save a workflow after running it (close without saving, or reload it). Bonsai writes the
  values it computed during the run back into the nodes, so a save would store this PC's output path
  and the last random ITI in the file.
- At the start of each recording the lick line's state is read from Teensy A. If that first reading is
  missed, each trial waits out the 32 s lick timeout until the mouse's first lick.
- The ITI draws are not saved; recover trial times from the recorded trigger channels.

### Trial timing

ITI = onset to onset: cue to cue, stim to stim, opto pulse to opto pulse.

| Workflow | Fixed time per trial | Random draw (s) | Onset-to-onset ITI |
|---|---|---|---|
| Pavlovian | 6.25 s | U(6.25, 11.25) | 12.5-17.5 s, mean 15 |
| Instrumental | 6.75 s | U(5.75, 10.75) | 12.5-17.5 s, mean 15 |
| Vibrissae stimulation | 5.25 s | U(7.25, 12.25) | 12.5-17.5 s, mean 15 |
| Optogenetic stimulation | 5.25 s | U(47.25, 62.25) | 52.5-67.5 s, mean 60 |

Fixed time per trial:

| Workflow | Made up of (s) |
|---|---|
| Pavlovian | cue-to-reward 2.00 + reward pulse 0.25 + per-trial delay 2.00 + lick-quiet 2.00 |
| Instrumental | cue-to-outcome 2.50 + outcome pulse 0.25 + per-trial delay 2.00 + lick-quiet 2.00 |
| Vibrissae stimulation | per-trial delay 5.00 + stim pulse 0.25 |
| Optogenetic stimulation | per-trial delay 5.00 + trigger pulse 0.25 |

- Pavlovian and Instrumental wait for 2 s without licking before each cue, so licking during that
  window lengthens that trial's ITI beyond the range above.
- **Lick timeout:** if the lick sensor never goes quiet (stuck high, wet spout, mouse holding the
  spout), the cue fires anyway after 30 s of waiting (Timer under the Lick Timeout note = 32 s, which
  includes the 2 s per-trial delay). A trial that starts this way has an ITI up to 28 s longer.
- The first trial uses the delay saved in the workflow (the midpoint of the draw), not a random draw.
  On a second Start without reloading the workflow, it uses the previous run's last draw instead.
- Measured in simulation, each trial runs about 0.05 s longer than the figures above (processing time).
- To change an ITI, edit Lower/Upper in the Random ITI (or Sample ITI) node:
  draw = target ITI - fixed time.

### Known issue

Occasionally one analog channel never starts: its live graph stays empty and its CSV is empty.
Check that every graph is moving at the start of a recording; if one is not, stop and press
Start again. The same fault can instead stop the workflow at start with "Index was outside the
bounds of the array" on the highest analog pin (the piezo channel, A6), typically on the first run
after opening Bonsai; pressing Start again works. Cause: Bonsai.Arduino 2.9.0 sends the
channel-enable commands for all channels at once, from separate threads, and they can collide.

Fix, in all workflows: the analog channels start one after another, highest pin first and the
frame counter last, each through a SubscribeWhen node that waits for the first sample of the
channel before it. Tested on the rig in `Vibrissae-Stimulation-Teledyne-Kinetix22` (2026-12-09) and all
eight Moore Bonsai Box workflows (2026-12-15); `-Leica-Stellaris` has not been run with it yet. The lick input (DigitalInput, Pavlovian and
Instrumental) and the output pins are not part of the chain, so check every graph is moving at
the start of a recording as before.

Window layout (1920x1080, all workflows): behavior camera on the left, graphs stacked on the right in the same
order everywhere: frame counter, rotary encoder (force sensor on the Abdelfattah box), lick sensor, piezo or
opto LED, reward, failure. Bonsai finds a layout by name, so when renaming a workflow also rename its file in
`.bonsai/Settings/`.

When adding or removing nodes by editing a `.bonsai` file by hand, the node numbers in the matching
`.bonsai/Settings/*.layout` file (visualizer windows) have to be renumbered too, or Bonsai offers to
delete the layout.

---

# Teensy 4.1 B

## Pins

```
30 DIGITAL INPUT - ANDOR FRAME COUNTER (1P)        - frameSource = FRAME_1P
31 DIGITAL INPUT - PRAIRIE VIEW FRAME COUNTER (2P) - frameSource = FRAME_2P
32 (unused)       - was the simulated-frame jumper to pin 31 in the old opto v1 sketch; frames are
                    now simulated in software (frameSource = FRAME_SIMULATED), no jumper needed
33 DIGITAL INPUT - PIEZO A (piezo trigger; driven by Bonsai DIGITAL OUTPUT 33)
34 DIGITAL INPUT - PIEZO B (piezo trigger; Bonsai DIGITAL OUTPUT 34, not used by any workflow yet)
35 DIGITAL INPUT - OPTO LED (start-stim trigger; driven by Bonsai DIGITAL OUTPUT 35)
36 DIGITAL OUTPUT - TRIGGER OPTO LED - CHANNEL 9 (also wired to Teensy A pin 14 (A0) for recording)
37 DIGITAL OUTPUT - PMT SHUTTER (Bruker High-Speed Shutter Control Box, "Uncaging" BNC) - CHANNEL 10
                    (channel traced on the Moore Bonsai Box, 2026-12-15)
                    EMPIRICAL POLARITY: HIGH = CLOSED (PMTs protected), LOW = OPEN. The vendor
                    documentation states the opposite -- do not trust it; verified on the rig.
```

DAC wiring. **To be confirmed:** these lines describe the older MCP4725 build. The current boxes use a
single MCP4728, which the sketches expect on the default I2C bus (SDA pin 18, SCL pin 19).

```
16 SCL1 - MCP4725 CHIP A (0x062) TO BD200 (INPUT 1, Pin2) TO PIEZO A (Pin9+, Pin8-)
17 SDA1 - MCP4725 CHIP A (0x062) TO BD200 (INPUT 1, Pin2) TO PIEZO A (Pin9+, Pin8-)
18 SCA - MCP4725 CHIP B (0x063) TO BD200 (INPUT 2, Pin3) TO PIEZO B (Pin6+, Pin7-)
19 SCL - MCP4725 CHIP B (0x063) TO BD200 (INPUT 2, Pin3) TO PIEZO B (Pin6+, Pin7-)
```

Piezo outputs on the box:

```
CHANNEL 7 - PIEZO A - DAC CHANNEL A - trigger pin 33 (the one every workflow uses)
CHANNEL 8 - PIEZO B - DAC CHANNEL B - trigger pin 34 - physically wired, not currently used
```

- Piezo A used to be on Channel 8 and Piezo B on Channel 7. Only the box cables after the piezo
  driver board were swapped; no code, pin or DAC channel changed.
- Piezo B runs over the same cables from Teensy B to the DAC, then the other half of the piezo
  driver board. To use it, give DAC channel B an amplitude and pulses in the piezo settings of
  `TeensyB_StimParams` and send its trigger on pin 34.
- Trigger pin 34 (Piezo B) is physically wired. It is believed to go to Teensy A pin 21 (A7) for DAQ
  recording; not verified. No workflow sends a trigger on 34 or records A7.

### Moore Bonsai Box (upstairs): changes made to match this README

Done 2026-12-15. Tested with all four `-Bruker-PrairieView` and all four `-Andor-iXonUltra` workflows.

- [x] Swap Channel 1 and Channel 9 (frame counter and opto LED).
- [x] Swap Channel 7 and Channel 8 (Piezo A and Piezo B, the box cables after the piezo driver board).

- [x] Capacitive sensor A (brown on this box): state wire moved from pin 12 to pin 24; analog wire stays on
  pin 22 (A8).
- [x] Capacitive sensor B (light purple on this box): already on pins 11 and 23 (A9), not moved.
- [x] Start wires: Channel 6 is on pin 10 and Channel 5 on pin 9, not moved. The cables outside the box
  changed: Prairie View start is now on Channel 5 (was 6) and Andor start on Channel 6 (was 5).
- [x] Test the Andor: start on Channel 6, frame counter on Channel 2. Both work (2026-12-15). The Channel 2
  line had a loose connection; if the frame counter graph turns wavy around 300-600 instead of square
  0-1000 pulses, check the wire at Teensy A pin 16 and the back of the Channel 2 BNC.

## Firmware: TeensyB_StimParams (piezo + opto combined)

Run on the Moore Bonsai Box on 2026-12-15: Piezo A, and continuous opto with the PMT shutter. **Not yet run:**
Piezo B and the alternating-frame modes. The two sketches it
combines (`SWGBE` and `AlternatingFrameOpto_v2`) were removed on 2026-12-15 and are in the git history.
It does both jobs, so Teensy B does not need re-uploading between experiments.

- Piezo A trigger on pin 33, Piezo B trigger on pin 34, opto trigger on pin 35. Each runs on its own;
  any of them can run in one trial.
- The two piezo triggers are independent: pin 33 plays DAC channel A only and pin 34 plays DAC channel B
  only, and either can start while the other is still playing. Each piezo has a `trigger`
  setting (33 or 34); give both the same pin to make them start together. The sketch drives only DAC
  channels A and B. Channels C and D are not connected and are held at 0.
  **The independent triggers compile but have not been run on any hardware.**
- All settings are in the SETTINGS block at the top of the sketch. Nothing is set over serial.
  The Serial Monitor shows the settings in use, the DAC address, and each trigger as it arrives.
- Default piezo: channel A (trigger 33), 10 whale pulses, 25 ms long, 25 ms apart (20 Hz for 475 ms),
  full stroke. Channel B off, so a trigger on pin 34 does nothing until channel B is switched on.
- Piezo amplitude is limited to what the driver accepts. The piezo driver (PiezoDrive BD200) takes
  0-3 V and multiplies it by 67.7, so 3 V in is about 200 V out, the rated maximum of both the driver
  and the benders (CTS NAC2228 / NAC2229, 200 V). The DAC's full scale (4095) equals its supply
  voltage, so on a 5 V supply 4095 would be 5 V into a 3 V input. The sketch therefore caps the
  amplitude at 3 V: 2457 counts on a 5 V supply (3722 on 3.3 V). The amplitude setting can be left at
  4095, meaning "as much as the driver takes"; the Serial Monitor shows the value and voltage in use.
  `dacSupplyVolts` in the SETTINGS block must match the voltage on the MCP4728's VDD pin (set to 5 V;
  measure it to be sure).
- For reference on a 5 V supply: 2048 is 2.5 V (about 170 V out), 2457 is 3.0 V (about 200 V),
  and anything higher is over the driver's input range.
- If the DAC cannot be updated fast enough the waveforms play slow and the Serial Monitor reports
  skipped samples. That happened with 3 or 4 channels at once; the two channels used here are fine.
- The address scan only checks that a chip answers. It cannot tell an older MCP4725 box from an
  MCP4728 one; this sketch is for MCP4728 boxes only.
- Status lines are only printed while a Serial Monitor is open, so printing can never delay a stimulus.
- Default opto: 1 s at 20 Hz, 5 ms pulses, shutter closed 100 ms before to 100 ms after.
- The whale pulse is stretched to whatever pulse length is set, so it always returns smoothly to 0.
  SWGBE cut the shape short for lengths that are not a multiple of 20 ms: at 25 ms it stopped 63%
  of the way through and dropped from about 70% of peak straight to 0.
- The opto continuous mode does not pause everything while it runs, so a piezo waveform can play
  during an opto train.
- The DAC is an MCP4728. Its I2C address differs between the boxes (0x60 to 0x64), so the sketch
  scans 0x60-0x67 at start-up and uses the first chip that answers. One sketch for every box.
- Piezo triggers: no debounce; a rising edge starts the waveform 0.2-0.4 ms later. A trigger that
  arrives while its own waveform is still playing is ignored; the other trigger is unaffected.
- In alternating-frame mode, opto pulses stay inside the stim frame: a pulse that would not finish
  before the next frame is not started, and one still on when a frame starts is cut off.
- Trigger and frame inputs use the internal pull-downs, so an unplugged cable cannot start a stimulus.

---

# Enclosure screws

- Internal: M3 x 6
- Front: M3 x 8
- Fans: M3 x 16
- Sides: M3 x 16
