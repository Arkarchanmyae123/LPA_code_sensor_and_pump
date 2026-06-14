#include <WiFi.h>
#include <Firebase_ESP_Client.h>
#include <Wire.h>
#include <Adafruit_Sensor.h>
#include <Adafruit_BMP280.h>
#include <OneWire.h>
#include <DallasTemperature.h>

unsigned long previousMillisSensor = 0; // this is for millis function for water temp sensor
unsigned long intervalSensor = 30000; // this is for millis function for water temp sensor

unsigned long previousMillisPump = 0;
unsigned long intervalPump = 30000;
const int RELAY_ON = LOW;   // Active-LOW relay
const int RELAY_OFF = HIGH;
bool isPumpOn = false;

#define Wtemp_pin 4
#define EC_pin 32
#define Relay_pin 26
#define BME280_SDA_pin 21
#define BME280_SCL_pin 22

OneWire onewire(Wtemp_pin);
DallasTemperature sensors(&onewire);
Adafruit_BMP280 bmp;


void setup() {
  
  Serial.begin(115200);

  pinMode(Relay_pin, OUTPUT);// about pump
  digitalWrite(Relay_pin, RELAY_OFF);// about pump

  sensors.begin();// for sensor

  if (!bmp.begin(0x76))
  {
    Serial.println("Sensor dont connect");
  }
  else 
  {
    Serial.println("BMP280 connect success");
  }
}



void loop() {

  unsigned long currentMillis = millis();

  if(currentMillis - previousMillisSensor >= intervalSensor)
  {
    previousMillisSensor = currentMillis;

    float TempWater = readWaterTemp();
    float TDS = readTDS(TempWater);
    float AirTemp = readBMP280_airTemp();
    float AirPressure = readBMP_airPressure();

    Serial.print("water Temperature "); Serial.print(TempWater); Serial.println(" *C");
    Serial.print("TDS Value "); Serial.print(TDS); Serial.println(" ppm");
    Serial.print("Air Temp "); Serial.print(AirTemp); Serial.println(" *C");
    Serial.print("Air Pressure "); Serial.print(AirPressure / 100.0); Serial.println(" hPa");
  }

  if (currentMillis - previousMillisPump >= intervalPump)
  {
    previousMillisPump = currentMillis;

    float safeTemp = readWaterTemp();
    if (safeTemp >= 35 && safeTemp != 85.0)
    {
      digitalWrite(Relay_pin, RELAY_OFF);
      isPumpOn = false;
      intervalPump = 10000;
      Serial.println("Detect hot water pump stop for 10s and check the temp again");
    }
    else
    {
      if (isPumpOn == false)
      {
        digitalWrite(Relay_pin, RELAY_ON);
        isPumpOn = true;
        intervalPump = 30000;
        Serial.println("Pump running for 30s");
      }
      else
      {
        digitalWrite(Relay_pin, RELAY_OFF);
        isPumpOn = false;
        intervalPump = 50000;
        Serial.println("Pump stop for 50s");
      }

    }


  }

}

float readWaterTemp() {

  sensors.requestTemperatures();
  float tempC = sensors.getTempCByIndex(0);

  if (tempC == -127.00 || tempC == 85)
  {
    Serial.println("Water sensor error");
  }

  return tempC;
}


float readTDS(float currentTemp) {

  float analogValue = analogRead(EC_pin);

  float voltage = (analogValue / 4095.0) * 3.3;

  float compenCoeff = 1.0 + 0.02 * (currentTemp - 25);

  float compenVolt = voltage / compenCoeff;

  float EC = (133.42 * pow(compenVolt, 3) - 255.86 * pow(compenVolt, 2) + 857.39 * compenVolt);

  float TDS = EC * 0.5;

  return TDS;
}


float readBMP280_airTemp ()
{
  float airTemp = bmp.readTemperature();

  if (isnan(airTemp))
  {
    Serial.println("BMP280_temp Sensor error");
    return (-999.0);
  }

  return airTemp;
}



float readBMP_airPressure ()
{
  float airPressure = bmp.readPressure();

  if (isnan(airPressure))
  {
    Serial.println("BMP280_pressure Sensor error");
    return (-999.0);
  }
  return airPressure;
}



