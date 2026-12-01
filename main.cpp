#include <Arduino.h>    // needed for VS Code -- disable elsewhere
#include <LiquidCrystal.h>

/** Configurator **/
// #define TELEPLOT        // Serial Monitor formatting option:
                            /* Uncomment to use Teleplot-formatted telemetry.  (More robust telemetry options than Arduino IDE.)
                             * Comment to use Arduino IDE-formatted telemetry. (SM output is more human-friendly, too.)
                             * As for TinkerCAD: it appears to only support one unlabeled variable, which isn't worth the effort.  **/
#define LCDSCROLL
const int           // NOTE: TinkerCAD looks MUCH slower than IRL
  UPDATEDELAY = 150,    // time in ms between each update
  HEARTDELAY  =  25,    // time in ms for heartbeat LED on update (MUST BE SMALLER THAN UPDATEDELAY. 25 good. -1 disables.)
  SCROLLDELAY = 350;    // time in ms of LCD scroll speed

/** Ticker Configuration & Setup **/
// ticker template helper -- parses tckr[] and evaluates placeholders.
// NOTE: Field fields[n] is populated by parseTicker() on program start and needs no manual programming.
// {props:} (detected)[starting index, width of field, # of decimals], and (calculated)[magnitude cap].
struct Field { byte start, width, decimals; float mag; };           // one Field per placeholder slot inside tckr[] (set by NFIELDS)
// ticker data
char        tckr[]   = "V= #.## V | I= ##.## mA | P= ###.## mW | "; // LCD scrolling ticker (use # for placeholders)
const byte  NFIELDS  = 3,                                           // num of variable placeholders (hard-coded here)
            LLw      = 3 +1,                                        // size of LghtLvl ###% placeholder (+1 for % sign, any decimals, etc)
            tckrsize = sizeof(tckr)/sizeof(tckr[0]),                // sizes based on tckr[]
            tckrlen  = tckrsize-1;                                  // (drops null terminator)
Field       fields[NFIELDS];                                        // {[0]=V,[1]=I,[2]=P} filled once by parseTicker()
byte        pos      = 0;                                           // used for LCD's scrolling tckr[pos]

/** Plotter Setup **/
#ifdef TELEPLOT     // Teleplot's plotter requires `>varname:value\n` for all values.
 const char pre = '>';
 const char pst = '\n';
#endif
#ifndef TELEPLOT    // Arduino's plotter prefers `var1:value,var2:value,...\n`, all in one line.
 const char pre = ' ';
 const char pst = ',';
#endif

/** hardware constants **/
const float     // Resistors, in ohms
  RL  =  1000.0,    // (dummy?) load
  R1  =  2000.0,    // Vsolar - divider
  R2  =  5000.0,    // Vsolar - divider (V @ pin(A1))
  Ri  =  8700.0,    // Isolar - op-amp input              // 8.7k (5Vmax) vs 10k (4.5Vmax)
  Rf  = 47000.0,    // Isolar - op-amp feedback           // 47k
  Rsh =    50.0;    // Isolar - shunt resistor
const float     // Other constants
  D1   = 0.6,       // Vdrop (V) - backflow diode
  Gain = 1+(Rf/Ri); // Calculated gain using non-inverting feedback
const byte  // pins
  pin_Vtemp = A1,   // pins: solar input
  pin_Itemp = A0,
  rs = 2,           // pins: LCD output
  en = 4,
  d4 = 9,
  d5 = 10,
  d6 = 11,
  d7 = 12;
LiquidCrystal       // init LCD object
    lcd(rs,en,d4,d5,d6,d7);
const byte      // LCD layout (scroll mode)
  TICKROW   =  1,   // row the ticker scrolls on (row 0 holds the title + % light)
  TICKCOL   =  0,   // leftmost column of the ticker window
  TICKWIDTH = 16,   // ticker window width, in chars
  LIGHTROW  =  0,   // row of the % light readout
  LIGHTCOL  = //... // [calc'd] leftmost column of the % light readout (flush with the right edge)
    TICKWIDTH-LLw;  //.

/** variables & helper constants **/
// values
float
  Vtemp,            // pin-reads
  Itemp,  
  Voltage = 0.0,    // calc'd vars (init'd @ 0 each)
  Current = 0.0,
  Power   = 0.0,
  lghtlvl = 0.0;
// timestamps
unsigned long   // units: time, ms
  last_update,      // last variable update (used for pin-read, serial monitor out)
  last_heartb,      // last time heartbeat light turned on
  last_scroll;      // last scroll time (used for LCD scroll)
const unsigned long // Unsigned Long _MAX_, used for wraparound millis() protection
  ULM = 4294967295;
// flags
bool           
  updated = false,
  heartbt = false;

/** fn prototypes: **/

// Helper function
// Checks if it's time to do the thing again.
bool istime(const int _DELAY, unsigned long& _LASTEVENT);
// Update all variables at once
// NOTE: sets "update=true", used by handleHeartbeat() and handleLCD().
void doUpdate();
// Writes x into field f of tckr[] at its fixed width. Dashes if x is negative or won't fit.
void setField(byte f, float x);
// Serial Monitor printout, called by doUpdate()
void doSM();
// Heartbeat LED, flashes upon value update.
// MUST sit between doUpdate() and handleLCD() in the main loop().
void handleHeartbeat();
// Scrolls values (voltage, current, power) on LCD display
// NOTE: Redraws the on-screen ticker when a value update occurred (updated=true) or the scroll timer fired
//       (also refreshes the % light readout on updates), then sets updated=false.
void handleLCD();
// Draws the TICKWIDTH-char window of tckr[] starting at pos (wraps around) to the LCD.
void drawTicker();
// One-time setup (call in setup(), before the first doUpdate()):
// finds each number field in tckr[] and stores its start/width/decimals in fields[],
// which setField() needs in order to write to the right place.
void parseTicker();


// Initalize!
void setup() {
  // pinMode(pin_Vtemp, INPUT); // Analog pin (needs no actual pinMode setup, but it's declared for consistency.)
  // pinMode(pin_Itemp, INPUT); // Analog pin (same here)
  pinMode(LED_BUILTIN,OUTPUT);

  Serial.begin(9600);
  lcd.begin(16,2);

  // Serial.println("initializing...");         // turned off SM verbose boot because it confused some plotter software.

  /* LED splash screen */
  lcd.setCursor(0,0);   lcd.print("   Circuits I   ");
  lcd.setCursor(0,1);   lcd.print("    Wattmeter   ");
  // Serial.println("LCD power-on screen shown.");
  delay(2000);
  
  #ifdef LCDSCROLL
    lcd.clear();
    lcd.setCursor(0,0); lcd.print("ASUSolar:");
  #endif
  
  parseTicker();  // must come before the first doUpdate()
  doUpdate();
  last_update = last_heartb = last_scroll = millis();

  // Serial.println("End setup(). Begin main loop().");
}


// Main loop!
void loop() {
  if(istime(UPDATEDELAY, last_update))   doUpdate();
  handleHeartbeat();  // must come before handleLCD()
  handleLCD();
} // that's it!



/** fn definitions: **/

bool istime(const int _DELAY, unsigned long& _LASTEVENT) {
  // corrects value overflow wraparound:
  if(millis()< _LASTEVENT)    _LASTEVENT = ULM-_LASTEVENT;
  // check if it's time
  if(millis()>=(_LASTEVENT+_DELAY)) {
    _LASTEVENT = millis();
    return true;
  }
  else    return false;
}

void doUpdate() {
    // Update from pins
    Vtemp = analogRead(pin_Vtemp);
    Itemp = analogRead(pin_Itemp);
    // Update calc'd vars
    Voltage = (Vtemp*(5.0/1024.0)*(R1+R2)/R2);      // Units: Volts
      if(Voltage>0)   Voltage+=D1;                    // corrects for Vdrop of diode
      else			      Voltage=0;                      // while still allowing a value of 0 to persist
    Current = Itemp*(5.0/1024.0)/(Gain*Rsh)*1000;   // Units: mA
    Power   = Voltage*Current;                      // Units: mW
    lghtlvl = (Vtemp/1024.0)*100.0;                 // Units: % of ADC full scale (Vtemp is 0-1023, so lghtlvl max value is 99%)

    #ifdef LCDSCROLL
    // Pass values to LCD's value string
      // format set in header & should look similar to this: "V= #.## V | I= ##.## mA | P= ##.# mW | "
    setField(0, Voltage);
    setField(1, Current);
    setField(2, Power);
    #endif

    doSM();

    updated = true; // flag to tell HeartbeatLED and LCDticker to do work with these new values
}

void setField(byte f, float x) {
  const Field &F = fields[f];
  char tmp[12];                           // 12 is just a safely large number.
  bool ok = ((x >= 0.0) && (x < F.mag));      // ok = false for negatives, NaN, inf, & too big
  if(ok) {
    dtostrf(x, F.width, F.decimals, tmp); // dostring
    ok = (strlen(tmp) == F.width);        // catch rounding carry, e.g. 9.996 -> "10.00", if it breaks width value
  }
  if(!ok) {                               // if dostring failed or if it was never good to begin with...
    for(byte i = 0; i < F.width; ++i)         // write dashes instead.
      tmp[i] = (F.decimals && i == F.width - F.decimals - 1) ? '.' : '-';
  }
  memcpy(&tckr[F.start], tmp, F.width);   // overwrite the called slot
}

void doSM() {
  // Serial Monitor --
    // uses [pre]fix and [post]fix placeholders, set by an #ifdef in the header,
    // to remain compatible with either plotter.
  Serial.print(pre); Serial.print("light%:"); Serial.print(lghtlvl); Serial.print(pst);
  Serial.print(pre); Serial.print("A1(Vs):"); Serial.print(Vtemp);   Serial.print(pst);
  Serial.print(pre); Serial.print("A0(Is):"); Serial.print(Itemp);   Serial.print(pst);
  Serial.print(pre); Serial.print("Vsolar:"); Serial.print(Voltage); Serial.print(pst);
  Serial.print(pre); Serial.print("Isolar:"); Serial.print(Current); Serial.print(pst);
  Serial.print(pre); Serial.print("Psolar:"); Serial.print(Power);   // last variable
  Serial.print("\n");
}

void handleHeartbeat() {
  if(HEARTDELAY < 0)   return;            // a negative value (-1) for HEARTDELAY disables this fn
  if(heartbt && istime(HEARTDELAY, last_heartb)) {
    digitalWrite(LED_BUILTIN,LOW);
    heartbt = false;
  }
  else if(updated) {
    digitalWrite(LED_BUILTIN,HIGH);
    heartbt = true;
    last_heartb = last_update+1;
      // adding +1ms to compensate for code between then and now. cheaper than doing = millis().
      // it's not exact, but in almost all cases, it shouldn't matter.
  }
}

void handleLCD() {
  #ifndef LCDSCROLL
  // Simple LCD screen
    lcd.clear();
    lcd.setCursor(0,0);
      lcd.print("V=");  lcd.print(Voltage); lcd.print(" V");
      lcd.print(" | ");
      lcd.print("P=");  lcd.print(Power);   lcd.print(" mW");
    lcd.setCursor(0,1);
      lcd.print("I= "); lcd.print(Current); lcd.print(" mA");
    delay(500); // added undesired hardcoded hard-stop delay to test original functionality without reverting new codebase.
  #endif
  #ifdef LCDSCROLL
    bool redraw = updated;                  // if values updated, then prep to redraw.
    if(istime(SCROLLDELAY, last_scroll)) {  // if scrolltime,     then prep to redraw.
      pos = (pos+1) % tckrlen;
      redraw = true;
    }
    if(updated) {                           // if values updated, do the light level first
      char buf[LLw+1];
      dtostrf(lghtlvl, LLw-1, 0, buf);
      lcd.setCursor(LIGHTCOL, LIGHTROW);
      lcd.print(buf);  lcd.print('%');
    }
    if(redraw)    drawTicker();             // okay, finally -- redraw!
  #endif
  if(updated)     updated=false;
}

void drawTicker() {
  lcd.setCursor(TICKCOL,TICKROW);         // move to start of LCD's ticker area (probably 0,1)
  for(byte i=0; i<TICKWIDTH; ++i)
    lcd.write(tckr[(pos+i) % tckrlen]);   // uses % to resolve wraparound at string end. (eg. tckrlen=40, i=44, then 44%40=4)
}

// function used in setup() only
void parseTicker() {
  byte n = 0;                               // simultaneously: loop iterator & fields[n] index
  for(byte i=0; (i<tckrlen) && (n<NFIELDS); ) {
    if(tckr[i] == '#') {                        // check if posn i is a placeholder (which must start with a '#' and may contain an optional '.' further down)
      byte s = i, dec = 0;                          // if so, setup the loop: s holds starting index (& i is current index), dec = num of decimals found (start at 0)
      bool afterpoint = false;                      // reset flag
      while((i<tckrlen) && ((tckr[i]=='#')||(tckr[i]=='.'))) {  // "while in the placeholder"
        if(tckr[i] == '.')    afterpoint = true;    // if a decimal point has been found, start counting decimals as well.
        else if(afterpoint)   ++dec;
        ++i;
      }
      byte w = (byte)(i - s);               // forces a wraparound?
      // next: find max magnitude such that 10^(# of digits the slot holds) fits the placeholder.
      // for whatever # of ints+decs (+1 for '.' if any decs), up the power of "cap".
      // used by setField(). Doing the math once and accessing it is probably cheaper than re-calc'ing it every update/ticker cycle.
      float cap = 1.0;  for(byte j = w-dec-(dec?1:0); j; --j)   cap*=10.0;
      fields[n++] = { s, w, dec, cap };     // commit!
    }
    else ++i;
  }
}