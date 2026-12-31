## Where to look

This repository is one of Kevin Turner's projects. Durable context lives in two places and each is
authoritative for different things.

- This repository is authoritative for the code: what it does, how to run it, and decisions about
  the code itself. Read AGENTS.md first, then README.md.
- Google Drive > Code > "Code - Bonsai_Behavior.md" is authoritative for the project's history: why it
  exists, the decisions behind it, dead ends, and anything learned in a conversation rather than in
  the code. Plain Markdown so any model can read it.

Related science lives in Google Drive > Research. Machine and tooling setup lives in Google Drive >
Utility. Do not copy either into this repo. Name the file instead.

Before starting work, run git pull on main. Keep the entry for the PC you are on in the Machines section
current.

## What to do with what you learn

Anything learned here that will matter next time goes in a file, not in your own memory. Decisions
about the code go in AGENTS.md. Everything else goes in the Drive file above.

Nothing durable is kept in an agent's local memory or session notes. Code decisions go in AGENTS.md.
History, findings and anything unpublished go in "Code - Bonsai_Behavior.md" on Google Drive. Style rules
are in "Orchestrator - Project standard.md" at the top level of Google Drive; name it, do not copy it.

This repository is public, so nothing waits here for filing. If you cannot reach Drive, write it to a
file named TO-FILE-IN-DRIVE.md in the repository root, which is git-ignored, and tell Kevin.

## Conventions

- Plain Markdown, UTF-8, no HTML. No em dashes or en dashes. ISO dates.
- Tag every factual line with exactly one of: [stated] Kevin said or decided it, [cited] a named
  source backs it, [unverified] an estimate or inference nobody confirmed. Headings and connecting
  prose need no tag.
- CHANGELOG.md is append-only. Retired content moves under "## Superseded" with the date. Nothing
  is deleted.

## What this is

- Bonsai workflows and Teensy 4.1 firmware that run a head-fixed mouse behavior rig alongside 1P and 2P imaging. (source: README.md) [cited]
- Four tasks share one backbone: Pavlovian conditioning, instrumental conditioning, vibrissae stimulation, optogenetic stimulation. (Kevin, 2026-12-03) [stated]
- Each task is saved once per imaging rig, so there are ten workflow files; siblings differ in pins, COM port, recording length, and saved values that are overwritten at run time. (source: file comparison, 2026-12-31) [cited]
- Teensy A is the behavior DAQ Bonsai talks to over USB (Firmata); Teensy B makes the piezo waveforms, opto LED pulses and PMT shutter signal, and is driven by TTL lines only. (source: README.md) [cited]
- This GitHub repository is public. Do not commit data, animal IDs, unpublished results, device serial numbers or local user paths. (source: gh repo view, 2026-12-31) [cited]

## Machines

This machine, checked 2026-12-31:

- Name BROWN-8ZWZCX3, Dell Precision 3660, Windows 11 Enterprise 10.0.26200, 64-bit. (source: hostname and CIM query) [cited]
- Serves no box: it is for editing, compiling and test-building only. No Teensy and no camera is attached. (source: Tools/Find-Teensys.ps1 and the Windows device list) [cited]
- COM ports present are COM1 and COM3, and COM3 is Intel Active Management, not a Teensy. The Kinetix22 and Leica workflows are saved with COM3, so do not start them here. (source: Windows device list) [cited]
- Bonsai 2.9.3 with Bonsai.Arduino 2.9.0, Bonsai.Numerics 0.10.0, Bonsai.PointGrey 2.4.1, Bonsai.Vision 2.9.3, OpenTK.GLControl 4.0.2. Add/Remove Programs still says 2.8.5. (source: Bonsai.config and Bonsai.exe version) [cited]
- FlyCapture2 SDK 2.13.61 x64, with bin64 on PATH. (source: installed programs and PATH) [cited]
- Arduino IDE 2.3.11, bundled arduino-cli 1.6.0, Teensy core teensy:avr 1.62.0. (source: arduino-cli) [cited]
- Libraries: Adafruit MCP4728 1.0.10 and Adafruit BusIO 1.17.4 in %USERPROFILE%\Documents\Arduino\libraries; Firmata 2.5.9 in %LOCALAPPDATA%\Arduino15\libraries. (source: library.properties files) [cited]
- The Firmata Boards.h patch from README.md is NOT applied here, so TeensyA_FirmataDAQ stops with its own build error until it is. The file to patch here is under %LOCALAPPDATA%\Arduino15\libraries, not the path README.md gives. (source: compile test) [cited]
- Windows "Documents" is redirected to OneDrive, but the workflows write to %USERPROFILE%\Documents\Temp Bonsai Data, which is not the OneDrive folder. (source: Windows folder setting and the workflow Format nodes) [cited]
- Differences from a clean clone: only ignored files, .claude/settings.local.json and four .editor files with pre-rename workflow names. (source: git status and file listing) [cited]

Other machines known to hold, or to have held, this repository:

- Moore Bonsai Box PC (upstairs; Prairie View and Andor): state not recorded. (source: README.md and commit bea36c1) [cited]
- Lab PC for the Abdelfattah Bonsai Box (downstairs; Kinetix-22 and Leica), in use since 2026-12-09: state not recorded. (source: README.md and commit 60e572f) [cited]
- PC for the Turner Bonsai Box: details not recorded. The box is operational but not fully updated yet. (Kevin, 2026-12-31) [stated]
- Previous lab laptop: state not recorded. (source: README.md and commit 0399f2c) [cited]
- "2P computer" named in commit 26e20eb, possibly the same PC as the Moore box: state not recorded. [unverified]

## How to run it

On a rig:

- Run Tools/Find-Teensys.bat, then set PortName in the workflow's CreateArduino node to the port shown for TEENSY A. COM numbers change with every PC and Teensy; pins do not. (Kevin, 2026-08-09) [stated]
- Close the Serial Monitor on Teensy A before pressing Start; Teensy B's can stay open. (source: README.md) [cited]
- Open the workflow for the rig from Bonsai/, press Start, and check that every graph is moving. (source: README.md, Known issue) [cited]
- The recording ends by itself but Bonsai keeps showing "running"; press Stop afterwards, then close without saving. (source: README.md, Trial logic) [cited]
- Do not press Stop during a reward pulse: nothing then closes the valve. (source: README.md, Trial logic) [cited]
- Recording length is 30 min in the eight Moore box workflows and 5 min in Kinetix22 and Leica. README.md says 30 min for all of them, which is wrong for those two. (source: Recording Duration timers in the .bonsai files) [cited]
- Files are written to %USERPROFILE%\Documents\Temp Bonsai Data. (source: README.md) [cited]
- To set up a new PC, follow "Arduino setup on a new PC" and "Bonsai setup on a new PC" in README.md. Do not use "Update All" in Bonsai. (source: README.md) [cited]

Compile check, in PowerShell from the repository root. The --config-file option makes the bundled CLI use the IDE's library folders; without it the Adafruit and Firmata libraries are not found on this machine. (source: compile test, 2026-12-31) [cited]

```powershell
& "C:\Program Files\Arduino IDE\resources\app\lib\backend\resources\arduino-cli.exe" --config-file "$env:USERPROFILE\.arduinoIDE\arduino-cli.yaml" compile --fqbn teensy:avr:teensy41 --warnings all TeensyB_StimParams
```

Workflow build check without hardware:

```powershell
& "$env:LOCALAPPDATA\Bonsai\Bonsai.exe" "Bonsai\Pavlovian-Conditioning-Bruker-PrairieView.bonsai" --no-editor
```

- arduino-cli prints its memory summary to stderr, which PowerShell can show in red as an error even when the build worked. Check $LASTEXITCODE: 0 is success. (source: compile test) [cited]
- In the board name teensy:avr:teensy41, "avr" is only a packaging label. The Teensy 4.1 is an ARM chip, so AVR limits such as the 16383 us cap on delayMicroseconds do not apply. (source: Teensy core, checked 2026-07-21) [cited]
- Success on a PC without that port is the message "The port 'COM5' does not exist": everything before the port opened was built. The exit code is 0 either way, so read the text. (source: test of all ten workflows, 2026-12-31) [cited]
- Only do this where the saved COM port does not exist or is safe to open, and use a copy. It creates empty files in Temp Bonsai Data. (source: same test) [cited]
- Never run Bonsai.exe --help; it opens the editor. (source: session of 2026-12-03) [cited]

## Repository layout

- Bonsai/: the ten workflows, named task then rig: -Bruker-PrairieView and -Andor-iXonUltra for all four tasks, plus Vibrissae-Stimulation-Teledyne-Kinetix22 and Vibrissae-Stimulation-Leica-Stellaris. (source: git tree at bea36c1) [cited]
- Bonsai/.bonsai/Settings/: one .layout file per workflow (graph and camera windows), matched by file name. (source: README.md) [cited]
- TeensyA_FirmataDAQ/: Teensy A firmware, derived from StandardFirmata, with its license. (source: sketch header) [cited]
- TeensyB_StimParams/: Teensy B firmware; everything adjustable is in the SETTINGS block at the top. (source: sketch header) [cited]
- TeensyID.h: the identity banner, one copy in each sketch folder. (source: git tree at bea36c1) [cited]
- Tools/: Find-Teensys.bat runs Find-Teensys.ps1; keep the pair together. (source: Find-Teensys.bat) [cited]
- README.md: the manual: pins, wiring, trial timing, output files, firmware notes, known issues. (source: README.md) [cited]
- Removed sketches (SWGBE, AlternatingFrameOpto v1 and v2) are only in git history. (source: commits 5352fb5 and bea36c1) [cited]

## Conventions this code follows

Workflows:

- .bonsai files are XML with a UTF-8 BOM and CRLF line endings; keep both. (Kevin, 2026-12-03) [stated]
- Edges and .layout entries refer to nodes by index. Adding or removing a node by hand means renumbering both. Validate the XML and compare with the sibling workflow after every edit. (Kevin, 2026-12-03) [stated]
- Close the workflow in Bonsai before editing its file, or a save from the open window overwrites the edit. (source: session of 2026-12-03) [cited]
- Never commit a workflow saved after a run: Bonsai writes the resolved output path and the last ITI draw into the nodes. The four Vibrissae files already carry such values; they are replaced at run time. (source: README.md and the .bonsai files) [cited]
- A change to shared logic goes into every workflow. Prairie View and Kinetix-22 use start pin 9 and frame counter A1; Andor and Leica use start pin 10 and A2. (source: README.md) [cited]
- Every workflow uses the FlyCapture camera chain. (Kevin, 2026-12-03) [stated]
- Each analog channel is AnalogInput, TakeUntil, Timestamp, CsvWriter. Do not add SampleInterval back; it drops samples. (source: session of 2026-12-03 and commit c555ffa) [cited]
- Analog channels start one after another through SubscribeWhen, highest pin first and frame counter last. A new channel must join that chain. (source: README.md, Known issue) [cited]
- ITI means onset to onset. To change it, set the random draw to the target ITI minus the fixed time per trial listed in README.md. (Kevin, 2026-12-03) [stated]
- LickState remembers the last lick state and gates the cue; LickEvents has no memory and scores the response window. Swapping them would score every trial as a hit. (source: session of 2026-12-03) [cited]

Firmware:

- The opto LED (pin 36) may be HIGH only while the PMT shutter (pin 37) is closed. Pin 37 HIGH is CLOSED, the opposite of the vendor documentation. (Kevin, 2026-07-21) [stated]
- The shutter is always driven; there is deliberately no switch to turn it off. (Kevin, 2026-07-21) [stated]
- Pin 37 is driven LOW (shutter open, the normal imaging state) as the first thing in setup(), to shorten the time it floats at boot. External pull-downs on pins 36 and 37 are still advisable. (source: TeensyB_StimParams.ino) [cited]
- The LED and shutter are driven only from loop(). The frame interrupt sets flags and never touches the LED pin or the opto state; keep it that way, because forceOptoOff() relies on it instead of masking interrupts. (source: TeensyB_StimParams.ino) [cited]
- Do not drive the opto train from an IntervalTimer that changes its own period in its callback: on Teensy 4 the change lands one cycle late and inverts the duty cycle. (source: firmware session of 2026-07-21) [cited]
- shutterLeadMs must be at least shutterActuationMs (50 ms, measured), and the pulse width must be shorter than its period; the build stops otherwise. (source: TeensyB_StimParams.ino) [cited]
- Opening the shutter between stim frames needs a frame period of at least 130 ms with the current settings, so about 7.7 frames per second or slower. Faster than that, the shutter stays closed for the whole stimulus. (source: TeensyB_StimParams.ino) [cited]
- If no frame starts the stimulus, a watchdog reopens the shutter after 3 s or 4 frame periods, whichever is longer. Keep that scaling, or slow scans will be cut off. (source: TeensyB_StimParams.ino) [cited]
- Settings are edited in the SETTINGS block and uploaded, never sent over serial. (Kevin, 2026-12-03) [stated]
- Piezo amplitude is capped at the driver's 3 V input limit, and dacSupplyVolts must match the DAC's real supply. (source: TeensyB_StimParams.ino) [cited]
- Do not block loop() on Teensy B and do not print unless monitorReady() is true; both delay stimuli. (source: TeensyB_StimParams.ino) [cited]
- Do not define TEENSY41 inside the Teensy A sketch; the library must be patched so both use the same pin count. (source: TeensyA_FirmataDAQ.ino) [cited]
- Keep the TeensyID.h copies identical, and keep the wait in Find-Teensys.ps1 longer than teensyIdentityWaitMs. (source: TeensyID.h) [cited]
- The .ino file must have the same name as its folder. (source: session of 2026-12-03) [cited]
- Divider comments in the sketches are padded to one uniform width. (Kevin, 2026-07-21) [stated]
