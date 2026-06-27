#include <WiFi.h>
#include <Firebase_ESP_Client.h>
#include <Wire.h>
#include <Adafruit_Sensor.h>
#include <Adafruit_BMP280.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include <addons/TokenHelper.h>
#include <addons/RTDBHelper.h>


//for firebase command millis for pump on off
unsigned long previousMillisCommand = 0;
const unsigned long intervalCommand = 1000; // check every 1 second

//pump safety millis 
unsigned long previousMillisSafety = 0;
const unsigned long intervalSafety = 10000;

//sensor millis
unsigned long previousMillisSensor = 0; // thsi is for millis function for water temp sensor
unsigned long intervalSensor = 30000; // this is for millis function for water temp sensor

//millis for auto pump
unsigned long previousMillisPump = 0;
unsigned long intervalPump = 30000;

const int RELAY_ON = LOW;   // Active-LOW relay
const int RELAY_OFF = HIGH;
bool isPumpOn = false;
bool isManualMode = false;
String firebaseCommand = "NONE";
String lastCommand = "NONE";

#define Wtemp_pin 4
#define EC_pin 32
#define Relay_pin 26
#define BME280_SDA_pin 21
#define BME280_SCL_pin 22
#define wifi_ssid "Arkar3903_2.4G"
#define wifi_pass "16516596"
#define Api_key "AIzaSyBhPbo3KT7iS2TkKTke8gKVvNezYDpVGec"
#define Database_url "https://lpaproject-4401d-default-rtdb.asia-southeast1.firebasedatabase.app"

FirebaseData fbdo;
FirebaseAuth auth;
FirebaseConfig config;


OneWire onewire(Wtemp_pin);
DallasTemperature sensors(&onewire);
Adafruit_BMP280 bmp;


void setup() {
  
  Serial.begin(115200);
  WiFi.begin(wifi_ssid, wifi_pass);

  while (WiFi.status() != WL_CONNECTED)
  {
    delay(300);
  }

  config.api_key = Api_key;
  config.database_url = Database_url;

  if (Firebase.signUp(&config, &auth, "", ""))
  {
    Serial.println("Firebase auth ok");
  }
  Firebase.begin(&config, &auth);
  Firebase.reconnectWiFi(true);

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

//sensor read millis
  if(currentMillis - previousMillisSensor >= intervalSensor)
  {
    previousMillisSensor = currentMillis;

    float TempWater = readWaterTemp();
    float TDS = readTDS(TempWater);
    float AirTemp = readBMP280_airTemp();
    float AirPressure = readBMP_airPressure();

    // Serial.print("water Temperature "); Serial.print(TempWater); Serial.println(" *C");
    // Serial.print("TDS Value "); Serial.print(TDS); Serial.println(" ppm");
    // Serial.print("Air Temp "); Serial.print(AirTemp); Serial.println(" *C");
    // Serial.print("Air Pressure "); Serial.print(AirPressure / 100.0); Serial.println(" hPa");

    if (Firebase.ready())  // ← add this guard
    {
      if(TempWater != -127.0 && TempWater != 85.0)
      {
        Firebase.RTDB.setFloat(&fbdo, "/sensors/waterTemp", TempWater);
        Firebase.RTDB.setFloat(&fbdo, "/sensors/TDS", TDS);
      }
      if (AirTemp != -999.0)
      {
        Firebase.RTDB.setFloat(&fbdo, "/sensors/airTemp", AirTemp);
      }
      if (AirPressure != -999)
      {
        Firebase.RTDB.setFloat(&fbdo, "/sensors/airPressure", AirPressure);
      }
        
        
    }
}

//on off pump millis
    if (currentMillis - previousMillisCommand >= intervalCommand)
    {
      previousMillisCommand = currentMillis;
            
    // Read Firebase command every loop
    if (Firebase.ready())
    {
      if (Firebase.RTDB.getString(&fbdo, "/pump/command", &firebaseCommand))
      {
          if (firebaseCommand != lastCommand)
          {
            lastCommand = firebaseCommand;
            if (firebaseCommand == "ON")
            {
              isManualMode = true;
              digitalWrite(Relay_pin, RELAY_ON);
              isPumpOn = true;
              Serial.println("Manual: pump ON");
            }
            else if (firebaseCommand == "OFF")
            {
              isManualMode = true;
              digitalWrite(Relay_pin, RELAY_OFF);
              isPumpOn = false;
              Serial.println("Manual: pump OFF");
            }
            else if (firebaseCommand == "AUTO")
            {
              isManualMode = false;
              Serial.println("Switched to auto mode");
            }
          }
      }
    }
    }

//safety millis
  if (currentMillis - previousMillisSafety >= intervalSafety) { 
      previousMillisSafety = currentMillis;
      float safeTemp = readWaterTemp();
      
      if (safeTemp != -127.0 && safeTemp != 85.0 && safeTemp >= 35) {
         digitalWrite(Relay_pin, RELAY_OFF);
         isPumpOn = false;
         isManualMode = false; // Kick it back to Auto/Safe mode
         Serial.println("SAFETY ALERT: Hot water! Forcing Pump OFF.");
      }
  }

//auto pump millis
  if (!isManualMode && currentMillis - previousMillisPump >= intervalPump)
  {
    previousMillisPump = currentMillis;

    float safeTemp = readWaterTemp();
    if (safeTemp == -127.0 || safeTemp == 85.0)
    {
      Serial.println("Pump check skipped: sensor error");
    }
    else if(safeTemp >= 35)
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



