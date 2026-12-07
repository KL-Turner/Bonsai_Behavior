#include "waveTable.h"
#include <Adafruit_MCP4728.h>
#include <Wire.h>
#include "TeensyID.h"

ConnectionWatcher hostConnection; // notices the Serial Monitor being opened
bool idRequested = false; // set when a ? arrives over serial

const int Fs = 5000; // sampling rate
const int waveMax = 4095; // it's a 12bit dac, so this will always be the max voltage out
const int trigPin = 33; // digital channel to trigger the wave with a ttl

// waveform parameters to be set over serial for each of the 4 DAC channels
volatile int waveType[4] = {1,1,1,1}; // wave types: 0 = whale, 1 = square
volatile int waveDur[4] = {0,0,0,0}; // duration of pulse, fixed for whale right now, set via serial in ms, converted to sample points
volatile int waveAmp[4] = {0,0,0,0}; // max voltage amplitude, in 12bit - 0-4095 
volatile int waveIPI[4] = {0,0,0,0}; // duration between pulses, set via serial in ms, converted to sample points
volatile int waveReps[4] = {0,0,0,0}; // number of times to repeat wave pulse and interpulse interval
volatile int rampStep[4] = {0,0,0,0}; // specific to ramping variables, still in development
volatile int whaleStep[4] = {0,0,0,0}; // specific to ramping variables, still in development
volatile int waveBase[4] = {0,0,0,0}; // baseline prior to stimulus onset, in ms, allows for offsets between the stimuli, set via serial in ms, converted to sample points

volatile int wavIncrmntr[4] = {0,0,0,0}; // for keeping track of where we are in a given stimulus presentation
volatile int repCntr[4] = {0,0,0,0}; // for keeping track of pulse repitions
volatile int ipiCntr[4] = {0,0,0,0}; // for keeping track of where we are in an interpulse interval
volatile int BaseCntr[4] = {0,0,0,0}; // for keeping track of where we are in a baseline period
volatile int whaleCntr[4] = {0,0,0,0}; //

volatile int chanSelect = 0; // 
volatile int waveParams[7] = {0,0,0,0,0,0,0};
volatile int curVal[4] = {0,0,0,0};

volatile bool inIpi[4] = {false,false,false,false};
volatile bool inBase[4] = {false,false,false,false};
volatile bool stimOn[4] = {false,false,false,false};
volatile bool fire = false;

const byte numChars = 255;
char receivedChars[numChars];
const int nVarIn = 7;
bool newData = false;

Adafruit_MCP4728 mcp;
IntervalTimer t1;

// The MCP4728 address differs between boxes (0x60 to 0x64 so far; the chip allows 0x60 to 0x67), so the
// sketch scans the whole range at startup and uses the first chip that answers. The same sketch works on
// every box; the address it found is printed on the serial monitor.
const uint8_t dacAddrFirst = 0x60;
const uint8_t dacAddrLast = 0x67;
bool dacFound = false;
uint8_t dacAddr = 0;
int lastWritten[4] = {-1,-1,-1,-1}; // last value sent to each DAC channel (-1 = nothing sent yet)
elapsedMillis sinceDacScan;

// The timer only counts sample ticks. All the work (trigger, waveform, I2C, serial) runs in loop(), one
// sample per tick, so nothing slow runs inside an interrupt.
volatile uint32_t pendingTicks = 0;
uint32_t missedTicks = 0;

// Trigger edge detection. The trigger is a clean TTL from Teensy A, so it is not debounced: a rising
// edge is accepted once the pin reads HIGH on two samples in a row (0.2 to 0.4 ms after the edge).
bool trigPrev = false; // level the pin had settled at
uint8_t trigHighCount = 0;

bool findDac(){
  // Probe each address with a bare I2C address check and start the DAC library once, on the address that
  // answered. (Calling mcp.begin() for every address on every rescan uses up memory each time and would
  // crash the Teensy after about 45 minutes with no DAC attached.)
  Wire.setClock(100000);
  for (uint8_t addr = dacAddrFirst; addr <= dacAddrLast; addr++){
    Wire.beginTransmission(addr);
    if (Wire.endTransmission() != 0){
      continue; // nothing answered at this address
    }
    if (!mcp.begin(addr)){
      continue;
    }
    dacAddr = addr;
    Wire.setClock(1000000); // must be set after mcp.begin or else it doesn't work
    for (int i = 0; i < 4; i++){
      lastWritten[i] = -1; // force all four channels to be written to 0
    }
    return true;
  }
  return false;
}

// who am I: printed every time the Serial Monitor is opened, and whenever a ? is sent
void printIdentity(){
  printTeensyID("B", "SWGBE", "Vibrissae piezo waveform generator (trigger in on pin 33, MCP4728 DAC out)");
  reportDac();
  Serial.println(" Set a waveform with <channel,type,ms,amplitude,ipi ms,reps,baseline ms>   Send ? to show this again");
}

void reportDac(){
  if (dacFound){
    Serial.print("Found MCP4728 chip at address 0x");
    Serial.println(dacAddr, HEX);
  } else {
    Serial.println("Failed to find MCP4728 chip at any address from 0x60 to 0x67 - check wiring and power");
  }
}

void setup() {

  // Internal pull-down: a disconnected or unpowered trigger cable reads LOW instead of floating.
  pinMode(trigPin, INPUT_PULLDOWN);

  Serial.begin(9600); // baud rate here doesn't matter for teensy

  Wire.begin();

  dacFound = findDac();
  sinceDacScan = 0;

  trigPrev = (digitalRead(trigPin) == HIGH); // a line already HIGH at boot is not a trigger

  t1.begin(sampleTick, 1E6/Fs);

}

// called by the timer at Fs; kept to one line on purpose
void sampleTick(){
  pendingTicks++;
}

void loop(){

  // serial commands
  recvWithStartEndMarkers();
  parseData();

  if (hostConnection.update(teensyIdentityWaitMs) || idRequested){
    idRequested = false;
    printIdentity();
  }

  // no DAC yet: look again once a second, and say so when it appears
  if (!dacFound){
    if (sinceDacScan >= 1000){
      sinceDacScan = 0;
      dacFound = findDac();
      if (dacFound && Serial.dtr()){
        reportDac();
      }
    }
  }

  // take one sample tick, if one is due
  noInterrupts();
  uint32_t due = pendingTicks;
  if (due > 0){
    pendingTicks = due - 1;
  }
  if (due > (uint32_t) Fs/10){ // more than 100 ms behind (I2C stalled): drop the backlog instead of racing to catch up
    missedTicks += pendingTicks;
    pendingTicks = 0;
  }
  interrupts();

  if (due > 0){
    waveRun();
  }
}

// one sample: runs once per timer tick, from loop()
void waveRun(){

  pollTrigger(); // check for triggers
  waveWrite(); // set values

  // send the values to the dac; only channels whose value changed are written, which keeps the I2C
  // traffic well inside one sample period
  if (dacFound){
    const MCP4728_channel_t chan[4] = {MCP4728_CHANNEL_A, MCP4728_CHANNEL_B, MCP4728_CHANNEL_C, MCP4728_CHANNEL_D};
    for (int i = 0; i < 4; i++){
      if (curVal[i] != lastWritten[i]){
        if (mcp.setChannelValue(chan[i], curVal[i])){
          lastWritten[i] = curVal[i];
        } // on failure lastWritten is left alone, so the write is retried on the next sample
      }
    }
  }

}

void pollTrigger(){
  // check for a rising edge on the trigger pin
  bool high = (digitalRead(trigPin) == HIGH);
  if (!high){
    trigPrev = false;
    trigHighCount = 0;
    return;
  }
  if (trigPrev){
    return; // still the same pulse
  }
  trigHighCount++;
  if (trigHighCount < 2){
    return; // wait for a second HIGH sample
  }
  trigPrev = true;
  trigHighCount = 0;
  // a trigger that arrives while a stimulus is still running is ignored (restarting part-way through
  // would garble the waveform)
  if (!fire){
    fire = true;
    for (int i = 0; i< 4; i++){
      stimOn[i] = true;
      inBase[i] = true;
    }
  }
}

void waveWrite(){
  if (fire){ // if ttl received
    for (int i = 0; i < 4; i++){ // for each dac channel
      if (stimOn[i]) {   // if there's a stim on
        if (inBase[i]){ // is it in baseline?
          curVal[i] = 0; // then output stays at 0
          BaseCntr[i]++; // increment the baseline counter
          if (BaseCntr[i]>=waveBase[i]){ // check if we're at the end of the baseline
            inBase[i] = false; // if we've gone past the baseline period, then end it
            BaseCntr[i] = 0; // and reset counter
          }
        } else if (inIpi[i]){ // check if in an inter-pulse interval         
          curVal[i] = 0; // if yes, output is 0
          ipiCntr[i]++; // increment
          if (ipiCntr[i]>=waveIPI[i]){ // check if we're at the end of the ipi
            inIpi[i] = false; // we're out of ipi period
            ipiCntr[i] = 0; // reset counter
          }
        } else { // if not in baseline or in an ipi, then we are presenting the waveform   
          if (waveType[i] == 0){ // whale stim
            if (wavIncrmntr[i] % whaleStep[i] == 0){
              curVal[i] = map(asymCos[whaleCntr[i]], 0, waveMax, 0, waveAmp[i]);
              whaleCntr[i]++;
            }   
          } else if (waveType[i] == 1){ // square wave
            curVal[i] = waveAmp[i];  
          } else if (waveType[i] == 2){ // ramp up
            curVal[i] = linspace((float) waveDur[i], 0, (float) waveAmp[i] , wavIncrmntr[i]);
          } else if (waveType[i] == 3){ // ramp down
            curVal[i] = linspace((float) waveDur[i], (float) waveAmp[i], 0 , wavIncrmntr[i]);  
          } else if (waveType[i] == 4){ // pyramid
            if(wavIncrmntr[i]<waveDur[i]/2){
              curVal[i] = linspace((float) waveDur[i]/2,0, (float) waveAmp[i] , wavIncrmntr[i]); 
            } else {
              curVal[i] = linspace((float) waveDur[i]/2, (float) waveAmp[i], 0 , wavIncrmntr[i]-waveDur[i]/2); 
            }
          }
          wavIncrmntr[i] = wavIncrmntr[i] + 1;
        }
        if (wavIncrmntr[i] >= waveDur[i]){ // if it's the end of one wave
          if (repCntr[i] < waveReps[i]-1){ // but if it's not the end of the number of wave repititions
            repCntr[i] = repCntr[i] + 1; // increment rep counter
            whaleCntr[i] = 0;
            wavIncrmntr[i] = 0; // reset wave indexer
            inIpi[i] = true; // go into ipi
            curVal[i] = 0;
          } else { // else that's the end of the requested signal, so reset stuff
            repCntr[i] = 0;
            whaleCntr[i] = 0;
            wavIncrmntr[i] = 0;
            inIpi[i] = false; // go into ipi
            stimOn[i] = false;
            curVal[i] = 0;
          }
        }
      }      
    }
  }
  // check if all stimuli are done (fire stays true while ANY channel is still running)
  bool anyOn = false;
  for (int i = 0; i < 4; i++){
    if (stimOn[i]){
      anyOn = true;
      break;
    }
  }
  fire = anyOn;
}

void recvWithStartEndMarkers() {
    static boolean recvInProgress = false;
    static byte ndx = 0;
    char startMarker = '<';
    char endMarker = '>';
    char rc;
    while (Serial.available() > 0 && newData == false) {
        rc = Serial.read();

        if (recvInProgress == true) {
            if (rc != endMarker) {
                receivedChars[ndx] = rc;
                ndx++;
                if (ndx >= numChars) {
                    ndx = numChars - 1;
                }
            }
            else {
                receivedChars[ndx] = '\0'; // terminate the string
                recvInProgress = false;
                ndx = 0;
                newData = true;
            }
        }

        else if (rc == startMarker) {
            recvInProgress = true;
        }
        else if (rc == '?') {
            idRequested = true;
        }
    }
}


void parseData() {      // split the data into its parts

  if (newData == true) {

    int cntr = 0;
    char * ptr;

    ptr = strtok(receivedChars,",");
    if (ptr == NULL){ // empty message "<>": nothing to parse
      newData = false;
      return;
    }
    waveParams[cntr] = atoi(ptr);
    cntr++;

    ptr = strtok(NULL,",");

    while ((ptr != NULL) & (cntr < 7)){
      waveParams[cntr] = atoi(ptr);
      cntr++;
      ptr = strtok(NULL,",");
    }

    // select channel
    chanSelect = waveParams[0];

    if ((chanSelect < 0) || (chanSelect > 3)){
      Serial.println("Bad channel selection, setting channel 0 to the requested values");
      chanSelect = 0;
    }

    // set wave type
    waveType[chanSelect] = waveParams[1];
    // set duration
    waveDur[chanSelect] = (int) round((waveParams[2]/1000.0) * Fs);

    if ((waveType[chanSelect] == 0) & (waveDur[chanSelect] < SamplesNum)){
      Serial.println("The requested duration is too short for the whalestim, setting to the minimum (SamplesNum samples = 20 ms at 5 kHz)");
      waveDur[chanSelect] = SamplesNum;
    }

    // set amplitude
    waveAmp[chanSelect] = constrain(waveParams[3], 0, waveMax); // 12-bit DAC: keep within 0-4095
    // set interpulse interval
    waveIPI[chanSelect] = (int) round((waveParams[4]/1000.0) * Fs);
    // set number of pulses
    waveReps[chanSelect] = waveParams[5]; 
    // get baseline length
    waveBase[chanSelect] = (int) round((waveParams[6]/1000.0) * Fs);

    // this is always computed, but only used if ramping up or down
    rampStep[chanSelect] = (int) ceil((float) waveAmp[chanSelect]/waveDur[chanSelect]);

    // this is always computed, but only used if using whale stim
    whaleStep[chanSelect] = (int) ceil((float) waveDur[chanSelect]/SamplesNum); // how quickly to step through the asymCosine

    reportDac();
    if (missedTicks > 0){
      Serial.print("Samples skipped because the DAC was slow to respond: ");
      Serial.println(missedTicks);
    }
    Serial.println("---------");
    for (int i = 0; i < 4; i++){
      Serial.print("Channel ");
      Serial.print(i);
      Serial.print(": Wave Type ");
      Serial.print(waveType[i]);
      Serial.print(", ");
      Serial.print(" Wave Duration = ");
      Serial.print(waveDur[i] * 1000.0/Fs);
      Serial.print(" ms, ");
      Serial.print(" wave Ampplitude (12bit) = ");
      Serial.print(waveAmp[i]);
      Serial.print(", ");
      Serial.print(" waveIPI = ");
      Serial.print(waveIPI[i] * 1000.0/Fs);
      Serial.print(" ms, ");
      Serial.print(" waveReps = "); 
      Serial.print(waveReps[i]);
      Serial.print(", ");
      Serial.print(" wave Baseline = ");
      Serial.print(waveBase[i] * 1000.0/Fs);
      Serial.print(" ms");
      Serial.println("");
    }
    Serial.println("---------");

  newData = false;

  }
}

int linspace(float const n, float const d1, float const d2, int const i){
  float n1 = n-1;
  return round(d1 + (i)*(d2 - d1)/n1);
}
