#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <string.h>

// ================= НАСТРОЙКИ =================
#define INTERVAL_SECONDS 300       // интервал записи
#define INA226_ADDR     0x40
#define EEPROM_ADDR     0x50
#define LCD_ADDR        0x27
#define LCD_WIDTH       16
#define LCD_HEIGHT      2

LiquidCrystal_I2C lcd(LCD_ADDR, LCD_WIDTH, LCD_HEIGHT);

// ================= EEPROM РАЗМЕТКА =================
#define EEPROM_META_ADDR  0x0000
#define EEPROM_DATA_ADDR  0x0010

// ================= INA226 =================
#define INA226_REG_CONFIG   0x00
#define INA226_REG_BUSVOLT  0x02

// ================= СТРУКТУРЫ =================
struct Meta {
  uint16_t magic;        // 0x55AA
  uint16_t recordCount;
  uint16_t intervalSec;
};

struct Measurement {
  uint16_t magic;        // 0xABCD
  uint16_t minutes;
  uint16_t voltage_mV;
};

// ================= ПЕРЕМЕННЫЕ =================
Meta meta;
unsigned long lastSaveTime = 0;
bool lastWriteSuccess = true;

const uint16_t maxRecords =
  (65536 - EEPROM_DATA_ADDR) / sizeof(Measurement);

// ================= I2C =================
void writeRegister(uint8_t reg, uint16_t value) {
  Wire.beginTransmission(INA226_ADDR);
  Wire.write(reg);
  Wire.write(value >> 8);
  Wire.write(value & 0xFF);
  Wire.endTransmission();
}

uint16_t readRegister(uint8_t reg) {
  Wire.beginTransmission(INA226_ADDR);
  Wire.write(reg);
  Wire.endTransmission();
  Wire.requestFrom(INA226_ADDR, 2);
  return (Wire.read() << 8) | Wire.read();
}

// ================= EEPROM =================
bool writeEEPROM(uint32_t addr, uint8_t* data, uint8_t size) {
  Wire.beginTransmission(EEPROM_ADDR);
  Wire.write(addr >> 8);
  Wire.write(addr & 0xFF);
  for (uint8_t i = 0; i < size; i++) Wire.write(data[i]);
  if (Wire.endTransmission() != 0) return false;
  delay(5);
  return true;
}

bool readEEPROM(uint32_t addr, uint8_t* data, uint8_t size) {
  Wire.beginTransmission(EEPROM_ADDR);
  Wire.write(addr >> 8);
  Wire.write(addr & 0xFF);
  Wire.endTransmission();
  Wire.requestFrom(EEPROM_ADDR, size);
  for (uint8_t i = 0; i < size; i++) {
    if (Wire.available()) data[i] = Wire.read();
  }
  return true;
}

// ================= META =================
void loadMeta() {
  readEEPROM(EEPROM_META_ADDR, (uint8_t*)&meta, sizeof(meta));

  if (meta.magic != 0x55AA ||
      meta.intervalSec != INTERVAL_SECONDS ||
      meta.recordCount > maxRecords) {

    meta.magic = 0x55AA;
    meta.recordCount = 0;
    meta.intervalSec = INTERVAL_SECONDS;
    writeEEPROM(EEPROM_META_ADDR, (uint8_t*)&meta, sizeof(meta));
  }
}

void saveMeta() {
  writeEEPROM(EEPROM_META_ADDR, (uint8_t*)&meta, sizeof(meta));
}

// ================= ЗАПИСЬ =================
bool saveMeasurement(uint16_t voltage_mV) {
  if (meta.recordCount >= maxRecords) return false;

  Measurement m;
  m.magic = 0xABCD;
  m.minutes = (meta.recordCount * INTERVAL_SECONDS) / 60;
  m.voltage_mV = voltage_mV;

  uint32_t addr = EEPROM_DATA_ADDR +
                  meta.recordCount * sizeof(m);

  if (!writeEEPROM(addr, (uint8_t*)&m, sizeof(m))) return false;

  meta.recordCount++;
  saveMeta();
  return true;
}

// ================= CSV =================
void serialDump() {
  Serial.println("Time_min,Voltage_V");
  Measurement m;

  for (uint16_t i = 0; i < meta.recordCount; i++) {
    uint32_t addr = EEPROM_DATA_ADDR + i * sizeof(m);
    readEEPROM(addr, (uint8_t*)&m, sizeof(m));
    if (m.magic != 0xABCD) continue;

    Serial.print(m.minutes);
    Serial.print(",");
    Serial.println(m.voltage_mV / 1000.0, 3);
  }
}

// ================= ERASE =================
void eraseEEPROM() {
  uint8_t buf[16];
  memset(buf, 0xFF, 16);

}

// ================= SETUP =================
void setup() {
  Serial.begin(9600);
  Wire.begin();

  lcd.init();
  lcd.backlight();
  lcd.print("Starting...");

  // INA226 init
  writeRegister(INA226_REG_CONFIG, 0x8000);
  delay(10);
  writeRegister(INA226_REG_CONFIG, 0x4127);

  loadMeta();

  Serial.print("Records found: ");
  Serial.println(meta.recordCount);

  lcd.clear();
  lcd.print("Records:");
  lcd.print(meta.recordCount);
  delay(1000);
}

// ================= LOOP =================
void loop() {
  unsigned long now = millis();

  uint16_t raw = readRegister(INA226_REG_BUSVOLT);
  float voltage = raw * 0.00126;
  uint16_t voltage_mV = voltage * 1000;

  lcd.setCursor(0, 0);
  lcd.print("V:");
  lcd.print(voltage, 2);
  lcd.print("   ");

  lcd.setCursor(9, 0);
  lcd.print("T:");
  lcd.print((meta.recordCount * INTERVAL_SECONDS) / 60);
  lcd.print("m");

  if (now - lastSaveTime >= INTERVAL_SECONDS * 1000UL) {
    lastWriteSuccess = saveMeasurement(voltage_mV);
    lastSaveTime = now;

    lcd.setCursor(0, 1);
    lcd.print("Free:");
    lcd.print(maxRecords - meta.recordCount);
    lcd.print(" ");

    lcd.setCursor(11, 1);
    lcd.print(lastWriteSuccess ? "OK " : "ERR");
  }

  if (Serial.available()) {
    char cmd = Serial.read();
    if (cmd == 'D') serialDump();
    if (cmd == 'E') eraseEEPROM();
    if (cmd == 'C') {
      Serial.print("Records: ");
      Serial.println(meta.recordCount);
    }
  }

  delay(100);
}
