#include <Wire.h>

void setup() {
  Wire.begin();
  Serial.begin(9600);
  Serial.println("I2C Scanner");
}

void loop() {
  byte error, address;
  int nDevices = 0;
  
  Serial.println("Scanning...");
  
  for(address = 1; address < 127; address++) {
    Wire.beginTransmission(address);
    error = Wire.endTransmission();
    
    if (error == 0) {
      Serial.print("Found device at 0x");
      if (address < 16) Serial.print("0");
      Serial.print(address, HEX);
      Serial.println("!");
      
      if(address == 0x40) Serial.println(" <- Это INA226 (возможно)");
      if(address == 0x41) Serial.println(" <- Это INA226 с адресом A0");
      if(address == 0x44) Serial.println(" <- Это INA226 с адресом A1");
      if(address == 0x45) Serial.println(" <- Это INA226 с адресами A0+A1");
      
      nDevices++;
    }
  }
  
  if(nDevices == 0) {
    Serial.println("No I2C devices found!");
  }
  
  delay(5000);
}