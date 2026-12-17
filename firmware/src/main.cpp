#include <Arduino.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include <string.h>

// declarations
OneWire oneWire(2);
DallasTemperature sensors(&oneWire);
const int EXPECTED_SENSOR_COUNT = 3;
const int EXPECTED_DS18B20_COUNT = 3;
int deviceCount;

struct monitoringLocations
{
  const char *locationName;
  DeviceAddress address;
  uint8_t moisturePin;
  float temperatureReading;
  int moistureReading;
  bool temperatureValid;
  bool moistureValid;
};

monitoringLocations locations[3] = {
    {"JB1", {0x28, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x7E}, A0, 0.0, 0, false, false},
    {"JB2", {0x28, 0x22, 0x22, 0x22, 0x22, 0x22, 0x22, 0xDE}, A1, 0.0, 0, false, false},
    {"JB3", {0x28, 0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0xBE}, A2, 0.0, 0, false, false}};

const int locationsLength = sizeof(locations) / sizeof(locations[0]);
const int SAMPLING_INTERVAL = 1000;
unsigned long previousSampleTime = 0;

void transmitReadings(unsigned long uptime)
{
  // transmits readings to the following format: DATA,uptime_ms,temp_JB1,temp_JB2,temp_JB3,moisture_JB1,moisture_JB2,moisture_JB3
  Serial.print("DATA, ");
  Serial.print(uptime);

  for (int i = 0; i < locationsLength; i++){
    // print temperature readings IF valid
    if (locations[i].temperatureValid){
      Serial.print(", ");
      Serial.print(locations[i].temperatureReading);
    }else{
      Serial.print(", N/A");
    }
  }

  for (int j=0; j<locationsLength;j++){
    // print moisture readings IF valid
    if (locations[j].moistureValid){
      Serial.print(", ");
      Serial.print(locations[j].moistureReading);
    }else{
      Serial.print(", N/A");
    }
  }
  Serial.println();
}

void transmitSensorErrors(unsigned long sampleTime, const char* location, const char* sensorType, const char* errorCode){
  Serial.print("ERROR, ");
  Serial.print(sampleTime);
  Serial.print(", ");
  Serial.print(location);
  Serial.print(", ");
  Serial.print(sensorType);
  Serial.print(", ");
  Serial.println(errorCode);
}


// function definitions
void validateExpectedTemperatureSensors()
{
  // detect device count
  deviceCount = sensors.getDeviceCount();
  // print if expected == detected
  if (deviceCount < EXPECTED_DS18B20_COUNT)
  {
    Serial.print("[WARNING] Possible missing temperature sensors, detected ");
    Serial.print(deviceCount);
    Serial.println(". Please check your temperature connections.");
  }
  else if (deviceCount > EXPECTED_DS18B20_COUNT)
  {
    Serial.print("[WARNING] Unexpected ");
    Serial.print(deviceCount - EXPECTED_DS18B20_COUNT);
    Serial.println(" additional temperature sensor/s. Please check your temperature connections.");
  }
  else
  {
    Serial.println("[OK] Expected number of temperature sensors detected (3).");
  }

  // loop thru locations
  for (int i = 0; i < locationsLength; i++)
  {
    // check if connected
    bool connected = sensors.isConnected(locations[i].address);

    if (connected)
    { // if yes print success
      Serial.print("[OK] ");
      Serial.print(locations[i].locationName);
      Serial.println(" temperature sensor connected.");
    }
    else
    { // if no transmit error message
      //get Arduino uptime
      unsigned long currentUpTime = millis();
      transmitSensorErrors(currentUpTime, locations[i].locationName, "TEMPERATURE", "UNAVAILABLE");
    }
  }

  // print validation complete
  Serial.println("Sensor validation complete.");
}

void initializeMoistureSensors()
{
  for (int i = 0; i < locationsLength; i++)
  {
    pinMode(locations[i].moisturePin, INPUT);
    Serial.print("[OK] Moisture sensor ");
    Serial.print(locations[i].locationName);
    Serial.println(" initialized successfully.");
  }

  Serial.println("Moisture sensor initialization complete.");
}

void setup()
{
  // initialize the serial communication
  Serial.begin(9600);

  // initialize temperature library
  sensors.begin();

  validateExpectedTemperatureSensors();

  initializeMoistureSensors();

  Serial.println("Starting monitoring...\n");
}

void loop()
{
  // get current arduino up time
  unsigned long currentTime = millis();
  // Serial.println(currentTime);

  unsigned long elapsedTime = currentTime - previousSampleTime;

  if (elapsedTime >= SAMPLING_INTERVAL)
  {
    previousSampleTime = currentTime;
    sensors.requestTemperatures();

    for (int i = 0; i < locationsLength; i++)
    {
      // get temp reading per temp sensor
      float temp = sensors.getTempC(locations[i].address);
      if (temp == DEVICE_DISCONNECTED_C)
      {
        locations[i].temperatureValid = false;
        transmitSensorErrors(currentTime, locations[i].locationName, "TEMPERATURE", "UNAVAILABLE");
      }
      else if((temp >= -55) && (temp<=125))
      {
        locations[i].temperatureReading = temp;
        locations[i].temperatureValid = true;
      }else{
        locations[i].temperatureValid = false;
        transmitSensorErrors(currentTime, locations[i].locationName, "TEMPERATURE", "INVALID_READING");
      }

      // get moisture reading per moisture sensor
      int moisture = analogRead(locations[i].moisturePin);
      // Serial.println(moisture);
      locations[i].moistureReading = moisture;
      locations[i].moistureValid = true;
    }
    // Serial.println();

    transmitReadings(currentTime);
  }
}
