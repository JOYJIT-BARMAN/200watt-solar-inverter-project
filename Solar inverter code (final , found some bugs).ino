#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// Initialize 20x4 LCD at I2C address 0x27
LiquidCrystal_I2C lcd(0x27, 20, 4);

// Analog & Digital Sensor Channels
#define SOL_AMPS_CHAN  1                
#define SOL_VOLTS_CHAN 0              
#define BAT_VOLTS_CHAN 2              
#define AC_SENSE_PIN   A3             // Connected to ZMPT101B OUT Pin
#define AVG_NUM        8                      

// Scaling Constants
#define SOL_AMPS_SCALE  0.026393581  //0.026393581   
#define SOL_VOLTS_SCALE 0.029296875//0.025705300        
//#define BAT_VOLTS_SCALE 0.029296875  
#define BAT_VOLTS_SCALE 0.032508600

// Updated PWM LED Pins based on your hardware changes
#define LED_RED    9
#define LED_GREEN  11
#define LED_YELLOW 10
#define rel1 7 // INV (Main Power Latch Control)
#define rel2 6 // MAIN (Load Relay)
#define BUZ 2

// Button Pins (Internal Pullups Used)
#define BTN_UP   3
#define BTN_DOWN 5
#define BTN_OK   4
#define BTN_OFF  8 // New Main Power Off Button

// Control Logic Settings
#define PAGE_SWAP_TIME 5000   // 5 seconds auto-swipe delay between pages
#define LONG_PRESS_TIME 1000  // 1 second threshold to register a long-press
#define BACKLIGHT_TIMEOUT 60000 // 1 minute auto-turn off time (in milliseconds)

// --- Custom Graphics Symbols ---
byte solar_icon[8] = {
  0b11111, // █████
  0b10101, // █ █ █
  0b11111, // █████
  0b10101, // █ █ █
  0b11111, // █████
  0b10101, // █ █ █
  0b11111, // █████
  0b00000  
};

byte battery_icons[6][8] = {
  {0b01110, 0b11011, 0b10001, 0b10001, 0b10001, 0b10001, 0b10001, 0b11111}, // 0% Empty
  {0b01110, 0b11011, 0b10001, 0b10001, 0b10001, 0b10001, 0b11111, 0b11111}, // 20%
  {0b01110, 0b11011, 0b10001, 0b10001, 0b10001, 0b11111, 0b11111, 0b11111}, // 40%
  {0b01110, 0b11011, 0b10001, 0b11111, 0b11111, 0b11111, 0b11111, 0b11111}, // 60%
  {0b01110, 0b11011, 0b11111, 0b11111, 0b11111, 0b11111, 0b11111, 0b11111}, // 80%
  {0b01110, 0b11111, 0b11111, 0b11111, 0b11111, 0b11111, 0b11111, 0b11111}  // 100% Full
};

float sol_amps, sol_volts, bat_volts, sol_watts;
float ac_volts;                      

// UI & Control State Variables
bool menuMode = false;            
bool inverterOn = false;          
int menuCursor = 0;                
int currentDashboardPage = 1;      
unsigned long lastPageSwap = 0;    
int lastRenderedPage = -1;
unsigned long inverterStartTime = 0; 

// Button Tracking States
unsigned long okPressedTime = 0;
bool okWasPressed = false;

// Power Off Button Tracking States
unsigned long offPressedTime = 0;
bool offWasPressed = false;

// Fault/Safety Tracking Timers
unsigned long lastBuzzerBeepTime = 0;
const unsigned long buzzerInterval = 15000;

// Tracking state to stop menu data hammering
int lastMenuCursor = -1; 

// Backlight Management Variables
unsigned long lastButtonActivity = 0;
bool backlightOn = true;

void setup() {
  pinMode(LED_RED, OUTPUT);
  pinMode(LED_GREEN, OUTPUT);
  pinMode(LED_YELLOW, OUTPUT);
  pinMode(BUZ,OUTPUT);
  pinMode(rel1,OUTPUT);
  pinMode(rel2,OUTPUT);
  pinMode(BTN_UP, INPUT_PULLUP);
  pinMode(BTN_DOWN, INPUT_PULLUP);
  pinMode(BTN_OK, INPUT_PULLUP);
  pinMode(BTN_OFF, INPUT_PULLUP); 
  pinMode(AC_SENSE_PIN, INPUT);   

  lcd.init();
  lcd.backlight();

  lcd.createChar(6, solar_icon);
  for (int i = 0; i < 6; i++) {
    lcd.createChar(i, battery_icons[i]);
  }
  
  Serial.begin(9600);
  lcd.clear();
  START();
  
  lastButtonActivity = millis(); 
}

void loop() {
  read_data();
  check_Faults();
  led_output();
  handleButtons();

  if (backlightOn && (millis() - lastButtonActivity >= BACKLIGHT_TIMEOUT)) {
    lcd.noBacklight();
    backlightOn = false;
  }

  if (!menuMode) {
    lastMenuCursor = -1; 
    if (inverterOn) {
      if (millis() - lastPageSwap >= PAGE_SWAP_TIME) {
        lastPageSwap = millis();
        currentDashboardPage = (currentDashboardPage == 1) ? 2 : 1;
        lcd.clear();
      }
    } else {
      if (currentDashboardPage != 1) {
        currentDashboardPage = 1;
        lcd.clear();
      }
    }
    renderDashboard();
  } else {
    renderMenu();
  }
  
  delay(10);
}

void check_Faults() {
  if (bat_volts <= 11.9 && bat_volts > 10.5) {
    if (millis() - lastBuzzerBeepTime >= buzzerInterval) {
      beep();
      lastBuzzerBeepTime = millis();
    }
  }

  if (bat_volts < 10.5 && inverterOn) {
    inverterOn = false;
    digitalWrite(rel2, LOW);
    
    lcd.backlight();
    backlightOn = true;
    lastButtonActivity = millis();
    
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("====================");
    lcd.setCursor(3,  1);
    lcd.print("CRITICAL LOW BAT");
    lcd.setCursor(2,  2);
    lcd.print("SYSTEM SHUTDOWN!");
    lcd.setCursor(0, 3);
    lcd.print("====================");
    
    sound(300);
    sound(300);
    lcd.clear();
    lastRenderedPage = -1;
  }

  if (inverterOn && (millis() - inverterStartTime > 3000) && ac_volts >= 100.0 && ac_volts <= 150.0) {
    inverterOn = false;
    digitalWrite(rel2, LOW);
    
    lcd.backlight();
    backlightOn = true;
    lastButtonActivity = millis();
    
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("====================");
    lcd.setCursor(4,  1);
    lcd.print("OVERLOAD TRIP");
    lcd.setCursor(2,  2);
    lcd.print("AC VOLTAGE DROP!");
    lcd.setCursor(0, 3);
    lcd.print("====================");
    
    sound(400);
    sound(400);
    lcd.clear();
    lastRenderedPage = -1;
  }

  if (inverterOn && (millis() - inverterStartTime > 3000) && ac_volts < 40.0) {
    inverterOn = false;
    digitalWrite(rel2, LOW); 
    
    lcd.backlight();
    backlightOn = true;
    lastButtonActivity = millis();
    
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("====================");
    lcd.setCursor(1,  1);
    lcd.print("NO OUTPUT VOLTAGE !");
    lcd.setCursor(2,  2);
    lcd.print("CHECK OSC MODULE");
    lcd.setCursor(0, 3);
    lcd.print("====================");
    
    digitalWrite(BUZ, HIGH);
    delay(5000);
    digitalWrite(BUZ, LOW);
    
    lcd.clear();
    currentDashboardPage = 1;
    lastRenderedPage = -1; 
  }
}

void read_data(void) {
  sol_amps = (read_adc(SOL_AMPS_CHAN) * SOL_AMPS_SCALE - 13.51);
  sol_volts = read_adc(SOL_VOLTS_CHAN) * SOL_VOLTS_SCALE;
  bat_volts = read_adc(BAT_VOLTS_CHAN) * BAT_VOLTS_SCALE;
  
  if (sol_amps < 0) sol_amps = 0.0;
  if (sol_volts < 0) sol_volts = 0.0;
  
  sol_watts = sol_amps * sol_volts;

  if (inverterOn) {
    long squaredSum = 0;
    int samplesCount = 0;
    int sensorOffset = 512; 
    
    unsigned long startCheck = millis();
    
    while (millis() - startCheck < 40) {
      long rawSample = analogRead(AC_SENSE_PIN) - sensorOffset;
      squaredSum += (rawSample * rawSample);
      samplesCount++;
    }
    
    if (samplesCount > 0) {
      float meanSquare = (float)squaredSum / samplesCount;
      float rmsValue = sqrt(meanSquare);
      
      if (rmsValue > 2.0) {
        // SMOOTH MATHEMTICAL MAPPING FOR HIGH/LOW PWM LOADS
        // Window thresholds stretched slightly wider to cleanly handle the LED bulb sag floor boundary
        
        float calculated_volts;
        if (rmsValue <= 295.0) {
          calculated_volts = 219.0;
        } else if (rmsValue >= 312.3) {
          calculated_volts = 269.5;
        } else {
          // Dynamic tracking curve mapping the whole range linearly
          calculated_volts = 219.0 + ((rmsValue - 295.0) * (269.5 - 219.0) / (312.3 - 295.0));
        }
        
        // Rolling average filter 
        ac_volts = (ac_volts * 0.85) + (calculated_volts * 0.15);
      } else {
        ac_volts = 0.0;
      }
    }
  } else {
    ac_volts = 0.0;
  }
}

int read_adc(int channel) {
  long sum = 0;
  for (int i = 0; i < AVG_NUM; i++) {
    sum += analogRead(channel);
    delayMicroseconds(50);
  }
  return (sum / AVG_NUM);
}

void led_output(void) {
  int targetBrightness = 255;

  if (inverterOn) {
    float angle = (millis() % 2000) / 2000.0 * 2.0 * 3.14159;
    targetBrightness = 50 + (105.0 * (1.0 + sin(angle)));
  }

  if (bat_volts >= 11.5) {
    analogWrite(LED_GREEN, targetBrightness);
    analogWrite(LED_YELLOW, 0);
    analogWrite(LED_RED, 0);
  } 
  else if (bat_volts > 10.8 && bat_volts <= 11.5) {
    analogWrite(LED_YELLOW, targetBrightness);
    analogWrite(LED_GREEN, 0);
    analogWrite(LED_RED, 0);
  } 
  else {
    analogWrite(LED_RED, targetBrightness);
    analogWrite(LED_GREEN, 0);
    analogWrite(LED_YELLOW, 0);
  }
}

void renderMenu() {
  if (lastRenderedPage != 99 || menuCursor != lastMenuCursor) {
    if (lastRenderedPage != 99) {
      lcd.clear();
      lastRenderedPage = 99;
    }
    lastMenuCursor = menuCursor;

    lcd.setCursor(0, 0);
    lcd.print("=== INVERTER MENU ===");
    
    lcd.setCursor(0, 1);
    lcd.print(menuCursor == 0 ? "> Inverter: ON " : "   Inverter: ON ");
    
    lcd.setCursor(0, 2);
    lcd.print("                    "); 
    lcd.setCursor(0, 2);
    lcd.print(menuCursor == 1 ? "> Inverter: OFF " : "   Inverter: OFF ");
    
    lcd.setCursor(0, 3);
    lcd.print(menuCursor == 2 ? "> Future Updater " : "   Future Updater ");
  }
}

void renderDashboard() {
  bool isNewPage = (currentDashboardPage != lastRenderedPage);
  
  if (isNewPage) {
    lcd.clear();
    lastRenderedPage = currentDashboardPage;
  }

  if (currentDashboardPage == 1) {
    int pct = 100.0 * (bat_volts - 11.3) / (12.7 - 11.3);
    if (pct < 0) pct = 0; if (pct > 100) pct = 100;
    int iconIndex = (pct * 5 / 100);

    lcd.setCursor(0, 0);
    lcd.write(6);            
    lcd.print(" SOLAR");    
    lcd.print("   ");        
    
    if (isNewPage) {
      lcd.setCursor(10, 0);
      lcd.print("| BATT ");
      
      lcd.setCursor(10, 1);
      lcd.print("| ");
      
      lcd.setCursor(10, 2);
      lcd.print("| ");
      
      lcd.setCursor(10, 3);
      lcd.print("| Stat:");
    }

    lcd.setCursor(17, 0);
    lcd.write(iconIndex);    
    lcd.print(" ");          

    lcd.setCursor(0, 1);
    lcd.print(sol_volts, 1);
    lcd.print("V      ");    
    
    lcd.setCursor(12, 1);
    lcd.print(bat_volts, 1);
    lcd.print("V    ");

    lcd.setCursor(0, 2);
    lcd.print(sol_amps, 1);
    lcd.print("A      ");
    
    lcd.setCursor(12, 2);
    lcd.print(pct);
    lcd.print("%     ");

    lcd.setCursor(0, 3);
    lcd.print(sol_watts, 1);
    lcd.print("W      ");
    
    lcd.setCursor(17, 3);
    if (!inverterOn) {
      lcd.print("OFF");  
    } 
    else {
      if (bat_volts <= 10.8) {
        lcd.print("LOW");  
      } 
      else if (bat_volts > 10.8 && bat_volts <= 11.5) { 
        lcd.print("MED");  
      } 
      else {
        lcd.print("FULL");  
      }
    }
    
  } else if (currentDashboardPage == 2) {
    lcd.setCursor(0, 0);
    lcd.print("=== INVERTER STAT ===");
    
    if (isNewPage) {
      lcd.setCursor(0, 1);
      lcd.print("Status: RUNNING");
      lcd.setCursor(1, 2);
      lcd.print("Output AC: ");
      lcd.setCursor(0, 3);
      lcd.print("Mode: Auto-Swiping");
    }
    
    lcd.setCursor(13, 2);
    lcd.print(ac_volts, 0);
    lcd.print("V   ");
  }
}

void handleButtons() {
  bool upPressed = (digitalRead(BTN_UP) == LOW);
  bool downPressed = (digitalRead(BTN_DOWN) == LOW);
  bool okPressed = (digitalRead(BTN_OK) == LOW);
  bool offPressed = (digitalRead(BTN_OFF) == LOW);

  if (upPressed || downPressed || okPressed) {
    lastButtonActivity = millis();
    if (!backlightOn) {
      lcd.backlight();
      backlightOn = true;
      delay(200); 
    }
  }

  if (!inverterOn) {
    if (offPressed) {
      if (!offWasPressed) {
        offPressedTime = millis();
        offWasPressed = true;
      }
      else if (millis() - offPressedTime >= LONG_PRESS_TIME) {
        offWasPressed = false;
        
        lcd.backlight();
        backlightOn = true;
        
        lcd.clear();
        lcd.setCursor(3, 1);
        lcd.print("POWERING OFF...");
        lcd.setCursor(2, 2);
        lcd.print("SHUTDOWN COMPLETE");
        
        sound(500);
        
        digitalWrite(rel1, LOW);
        
        while(true) {
          digitalWrite(rel1, LOW);
          delay(10);
        }
      }
    }
    else {
      offWasPressed = false;
    }
  } else {
    offWasPressed = false;
  }

  if (okPressed) {
    if (!okWasPressed) {
      okPressedTime = millis();
      okWasPressed = true;
    }
    else if (!menuMode && inverterOn && (millis() - okPressedTime >= LONG_PRESS_TIME)) {
      inverterOn = false;
      digitalWrite(rel2,0);        
      currentDashboardPage = 1;  
      okWasPressed = false;      
      lcd.clear();
      lcd.setCursor(2, 1);
      lcd.print("SYSTEM STOPPED !");
      sound(1000);
      while(digitalRead(BTN_OK) == LOW) { delay(10); }
      lastRenderedPage = -1;
      return;
    }
  }
  else {
    if (okWasPressed) {
      beep();
      okWasPressed = false;
      unsigned long holdDuration = millis() - okPressedTime;
      
      if (holdDuration < LONG_PRESS_TIME) {
        if (menuMode) {
          if (menuCursor == 0) {      
            inverterOn = true;
            inverterStartTime = millis(); 
            digitalWrite(rel2,1);
            currentDashboardPage = 1;
            lastPageSwap = millis();  
            menuMode = false;          
            lcd.clear();
          }
          else if (menuCursor == 1) {  
            inverterOn = false;
            digitalWrite(rel2,0);
            currentDashboardPage = 1;  
            menuMode = false;          
            lcd.clear();
          }
          else if (menuCursor == 2) {  
            lcd.clear();
            lcd.setCursor(0, 1);
            lcd.print("Searching Flash...");
            lcd.setCursor(0, 2);
            lcd.print("No file found.");
            delay(1500);
            lcd.clear();
          }
          lastRenderedPage = -1;
        }
      }
    }
  }

  if (!menuMode) {
    if (upPressed) {
       beep();
      menuMode = true;
      menuCursor = inverterOn ? 0 : 1;
      lcd.clear();
      delay(250);
    }
  }
  else {
    if (upPressed) {
      beep();
      menuCursor--;
      if (menuCursor < 0) menuCursor = 2;
      delay(200);
    }
    else if (downPressed) {
       beep();
      menuCursor++;
      if (menuCursor > 2) menuCursor = 0;
      delay(200);
    }
  }
}

void sound(int speed) {
  digitalWrite(BUZ, HIGH);
  delay(speed);
  digitalWrite(BUZ, LOW);
  delay(speed);
}

void beep() {
  digitalWrite(BUZ, HIGH);
  delay(20);
  digitalWrite(BUZ, LOW);
}

void START() {          
  lcd.clear();
  digitalWrite(rel1,HIGH);
  lcd.setCursor(0, 0);
  lcd.print("SOLINV V2");
  lcd.setCursor(4, 1);
  lcd.print("DESIGN BY -");
  lcd.setCursor(4, 2);
  lcd.print("JOYROBOTICS LAB");
  lcd.setCursor(0,3);
  lcd.print("BOOTING INVERTER ...");
  digitalWrite (BUZ,1);
  delay(100);
  digitalWrite (BUZ,0);
  delay(3000);
  digitalWrite (BUZ,1);
  delay(100);
  digitalWrite (BUZ,0);
  delay(3000);
  digitalWrite (BUZ,1);
  delay(100);
  digitalWrite (BUZ,0);
  delay(3000);
}