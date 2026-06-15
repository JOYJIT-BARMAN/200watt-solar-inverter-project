#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// Set the LCD address to 0x27 for a 20 char 4 line display
LiquidCrystal_I2C lcd(0x27, 20, 4); 

// Analog Channels
#define SOL_AMPS_CHAN 1                
#define SOL_VOLTS_CHAN 0               
#define BAT_VOLTS_CHAN 2               
#define AVG_NUM 8                      

// Scaling Constants
#define SOL_AMPS_SCALE  0.026393581        
#define SOL_VOLTS_SCALE 0.029296875        
#define BAT_VOLTS_SCALE 0.029296875   
  
// LED Pins
#define LED_GREEN 11
#define LED_YELLOW 12
#define LED_RED 13

// Custom Icons
byte solar_icon[8] = {
  0b11111, 0b10101, 0b11111, 0b10101, 0b11111, 0b10101, 0b11111, 0b00000
};

byte battery_icons[6][8] = {
  {0b01110, 0b11011, 0b10001, 0b10001, 0b10001, 0b10001, 0b10001, 0b11111},
  {0b01110, 0b11011, 0b10001, 0b10001, 0b10001, 0b10001, 0b11111, 0b11111},
  {0b01110, 0b11011, 0b10001, 0b10001, 0b10001, 0b11111, 0b11111, 0b11111},
  {0b01110, 0b11011, 0b10001, 0b11111, 0b11111, 0b11111, 0b11111, 0b11111},
  {0b01110, 0b11011, 0b11111, 0b11111, 0b11111, 0b11111, 0b11111, 0b11111},
  {0b01110, 0b11111, 0b11111, 0b11111, 0b11111, 0b11111, 0b11111, 0b11111}
};

float sol_amps, sol_volts, bat_volts, sol_watts;

void setup() {
  // LED Setup
  pinMode(LED_RED, OUTPUT);
  pinMode(LED_GREEN, OUTPUT);
  pinMode(LED_YELLOW, OUTPUT);

  // LCD Setup
  lcd.init();
  lcd.backlight();

  // Create Custom Characters
  lcd.createChar(6, solar_icon);
  for (int i = 0; i < 6; i++) {
    lcd.createChar(i, battery_icons[i]);
  }

  // Initial UI Frame
  lcd.setCursor(0, 0);
  lcd.print("SOL ");
  lcd.write(6); // Solar Icon
  lcd.setCursor(10, 0);
  lcd.print("BAT ");
  
  Serial.begin(9600);
}

void loop() {
  read_data();
  led_output();
  lcd_display();
  
  // Serial output for debugging
  Serial.print("PV: "); Serial.print(sol_volts); Serial.print("V | ");
  Serial.print("BAT: "); Serial.print(bat_volts); Serial.println("V");
  
  delay(500); 
}

int read_adc(int channel) {
  long sum = 0;
  for (int i = 0; i < AVG_NUM; i++) {
    sum += analogRead(channel);
    delayMicroseconds(50);
  }
  return (sum / AVG_NUM);
}

void read_data(void) {
  sol_amps = (read_adc(SOL_AMPS_CHAN) * SOL_AMPS_SCALE - 13.51);
  sol_volts = read_adc(SOL_VOLTS_CHAN) * SOL_VOLTS_SCALE;
  bat_volts = read_adc(BAT_VOLTS_CHAN) * BAT_VOLTS_SCALE;
  sol_watts = sol_amps * sol_volts;
  if (sol_watts < 0) sol_watts = 0; // Prevent negative watt display
}

void led_output(void) {
  // Simple LED threshold logic
  digitalWrite(LED_GREEN, (bat_volts > 11.5) ? HIGH : LOW);
  digitalWrite(LED_YELLOW, (bat_volts > 10.5 && bat_volts <= 11.5) ? HIGH : LOW);
  digitalWrite(LED_RED, (bat_volts <= 10.5) ? HIGH : LOW);
}

void lcd_display() {
  // Row 1: Values
  lcd.setCursor(0, 1);
  lcd.print(sol_volts, 1); lcd.print("V  ");
  lcd.setCursor(10, 1);
  lcd.print(bat_volts, 1); lcd.print("V  ");

  // Row 2: Solar Details
  lcd.setCursor(0, 2);
  lcd.print(sol_amps, 1); lcd.print("A  ");
  lcd.setCursor(0, 3);
  lcd.print(sol_watts, 1); lcd.print("W  ");

  // Battery Percentage & Icon Logic
  int pct = 100.0 * (bat_volts - 11.3) / (12.7 - 11.3);
  if (pct < 0) pct = 0;
  if (pct > 100) pct = 100;

  lcd.setCursor(10, 2);
  lcd.print(pct); lcd.print("%   ");

  // Battery Icon Selection (0-5)
  int iconIndex = (pct * 5 / 100);
  lcd.setCursor(14, 0);
  lcd.write(iconIndex);
}