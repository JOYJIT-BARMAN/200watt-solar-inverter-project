#include <LiquidCrystal_I2C.h>

LiquidCrystal_I2C lcd(0x27,20,4);  // set the LCD address to 0x27 for a 16 chars and 2 line display

#define SOL_AMPS_SCALE  0.026393581        // the scaling value for raw adc reading to get solar amps   // 5/(1024*0.185)
#define SOL_VOLTS_SCALE 0.029296875        // the scaling value for raw adc reading to get solar volts  // (5/1024)*(R1+R2)/R2 // R1=100k and R2=20k
#define BAT_VOLTS_SCALE 0.029296875   

#define SOL_AMPS_CHAN 1                // Defining the adc channel to read solar amps
#define SOL_VOLTS_CHAN 0               // defining the adc channel to read solar volts
#define BAT_VOLTS_CHAN 2               // defining the adc channel to read battery volts
#define AVG_NUM 8                      // number of iterations of the adc routine to average the adc readings

#define redled 13 // red indicator
#define greenled 12 // green indicator
#define blueled 3 // blue indicator
#define BUZ 2 // BUZZER pin
#define rel1 10 // INV
#define rel2 11 // MAIN
const int chargePin = 3; 
const int animSpeed = 60;

// --- Global State ---
unsigned long lastAnimTime = 0;
int currentLevel = 0;
int animCol = 2; // Pulse starts right after the logo
int animFrame = 0;
bool lastChargeState = -1; 
// --- Graphics Data ---
byte solarL[] = {B00100, B10101, B01110, B11111, B11111, B01110, B10101, B00100};
byte solarR[] = {B11111, B10101, B11111, B10101, B11111, B10101, B11111, B00000};

byte moonL[]  = {B00000, B00110, B01100, B01100, B01100, B01100, B00110, B00000};
byte moonR[]  = {B00000, B00110, B01100, B01100, B01100, B01100, B00110, B00000};

byte crossIcon[] = {B00000, B10001, B01010, B00100, B01010, B10001, B00000, B00000};

byte battLevels[4][8] = {
  {B01110, B11011, B10001, B10001, B10001, B10001, B10001, B11111},
  {B01110, B11011, B10001, B10001, B10001, B11111, B11111, B11111},
  {B01110, B11011, B10001, B11111, B11111, B11111, B11111, B11111},
  {B01110, B11111, B11111, B11111, B11111, B11111, B11111, B11111}
};

byte flow[3][8] = {
  {B00000, B00000, B01010, B11111, B11111, B01010, B00000, B00000}, 
  {B00000, B00100, B01110, B11111, B11111, B01110, B00100, B00000}, 
  {B00100, B01110, B11111, B11111, B11111, B11111, B01110, B00100}  
};


float sol_amps;                       // solar amps 
float sol_volts;                      // solar volts 
float bat_volts;                      // battery volts 
float sol_watts;                      // solar watts

void setup() {
   pinMode(chargePin, INPUT);
  lcd.init();
  lcd.backlight();
  updateBatteryIcon();// put your setup code here, to run once:

}

void loop() {
 handleInverterDisplay(); // put your main code here, to run repeatedly:
lcd_display();




}

int read_adc(int channel){
  
  int sum = 0;
  int temp;
  int i;
  
  for (i=0; i<AVG_NUM; i++) {          // loop through reading raw adc values AVG_NUM number of times  
    temp = analogRead(channel);        // read the input pin  
    sum += temp;                       // store sum for averaging
    delayMicroseconds(50);             // pauses for 50 microseconds  
  }
  return(sum / AVG_NUM);               // divide sum by AVG_NUM to get average and return it
}
void read_data(void) {
  
  sol_amps = (read_adc(SOL_AMPS_CHAN) * SOL_AMPS_SCALE -13.51);    //input of solar amps
  sol_volts = read_adc(SOL_VOLTS_CHAN) * SOL_VOLTS_SCALE;          //input of solar volts 
  bat_volts = read_adc(BAT_VOLTS_CHAN) * BAT_VOLTS_SCALE;          //input of battery volts 
  sol_watts = sol_amps * sol_volts ;                               //calculations of solar watts                  
}

void handleInverterDisplay() {
  bool isCharging = digitalRead(chargePin);
  unsigned long currentTime = millis();

  // 1. Check for State Change (Swap Solar Panel for Moon at 0,0)
  if (isCharging != lastChargeState) {
    if (isCharging) {
      lcd.createChar(0, solarL);
      lcd.createChar(1, solarR);
      lcd.setCursor(4, 0); lcd.print(" "); // Clear cross
    } else {
      lcd.createChar(0, moonL);
      lcd.createChar(1, moonR);
      lcd.createChar(4, crossIcon);
      
      // Clear pulses
      for(int i = 2; i < 7; i++) { lcd.setCursor(i, 0); lcd.print(" "); }
      lcd.setCursor(4, 0); lcd.write((byte)4); // Show Cross in middle
    }
    
    // Refresh the logo at 0,0
    lcd.setCursor(0, 0);
    lcd.write((byte)0);
    lcd.write((byte)1);
    
    lastChargeState = isCharging;
    updateBatteryIcon();
  }

  // 2. Run Charging Animation if Pin 3 is HIGH
  if (isCharging) {
    if (currentTime - lastAnimTime >= animSpeed) {
      lastAnimTime = currentTime;
      animFrame++;
      if (animFrame >= 3) {
        animFrame = 0;
        lcd.setCursor(animCol, 0); lcd.print(" ");
        animCol++;
        if (animCol >= 7) {
          animCol = 2;
          currentLevel++;
          if (currentLevel > 3) currentLevel = 0;
          updateBatteryIcon();
        }
      }
      lcd.createChar(3, flow[animFrame]);
      lcd.setCursor(animCol, 0); lcd.write((byte)3);
    }
  }
}

void updateBatteryIcon() {
  lcd.createChar(2, battLevels[currentLevel]);
  lcd.setCursor(7, 0);
  lcd.write((byte)2);
}


void lcd_display()
{
 

 //lcd.setCursor(0, 1);
 //lcd.print(sol_volts);
 //lcd.print("V ");
 //lcd.setCursor(0, 2);
 //lcd.print(sol_amps);
// lcd.print("A");  
 //lcd.setCursor(0, 3);
 //lcd.print(sol_watts);
 //lcd.print("W "); 
 //lcd.setCursor(11, 0);
 //lcd.print(bat_volts);
 //lcd.setCursor(8,2);

 
 //-----------------------------------------------------------
 //--------------------Battery State Of Charge ---------------
 //-----------------------------------------------------------
 int pct = 100.0*(bat_volts - 11.3)/(12.7 - 11.3);
 if (pct < 0)
     pct = 0;
 else if (pct > 100)
     pct = 100;

 lcd.setCursor(15,0);
 lcd.print((char)(pct*5/100));

 lcd.setCursor(11,0);
 pct = pct - (pct%10);
 lcd.print(pct);
 lcd.print("%  ");
 
                    // call the backlight timer function in every loop 
}











