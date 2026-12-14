// Test I2C du SlimeVR Mumo V1.1 sur ESP32-C3 Super Mini
// SDA = GPIO6, SCL = GPIO7 (comme NadeshikoSlimeVR ; GPIO8 porte la LED bleue et perturbe SDA)
#include <Arduino.h>
#include <Wire.h>

static const int PIN_SDA = 6;
static const int PIN_SCL = 7;

// ICM-45686 : WHO_AM_I (0x72) doit valoir 0xE9
static const uint8_t ICM_WHO_AM_I_REG = 0x72;
static const uint8_t ICM_WHO_AM_I_VAL = 0xE9;

static const char *level(int pin) { return digitalRead(pin) ? "HIGH" : "LOW"; }

// Debloque un esclave qui maintient SDA a 0 : jusqu'a 9 impulsions sur SCL puis un STOP
static void busRecovery() {
  pinMode(PIN_SDA, INPUT_PULLUP);
  pinMode(PIN_SCL, OUTPUT_OPEN_DRAIN);
  digitalWrite(PIN_SCL, HIGH);
  delayMicroseconds(10);
  int pulses = 0;
  while (!digitalRead(PIN_SDA) && pulses < 9) {
    digitalWrite(PIN_SCL, LOW);
    delayMicroseconds(10);
    digitalWrite(PIN_SCL, HIGH);
    delayMicroseconds(10);
    pulses++;
  }
  // STOP : SDA monte pendant que SCL est haut
  pinMode(PIN_SDA, OUTPUT_OPEN_DRAIN);
  digitalWrite(PIN_SDA, LOW);
  delayMicroseconds(10);
  digitalWrite(PIN_SDA, HIGH);
  delayMicroseconds(10);
  pinMode(PIN_SDA, INPUT);
  pinMode(PIN_SCL, INPUT);
  Serial.printf("  deblocage : %d impulsion(s), apres : SDA=%s, SCL=%s\n",
                pulses, level(PIN_SDA), level(PIN_SCL));
}

static void readWhoAmI(uint8_t addr) {
  Wire.beginTransmission(addr);
  Wire.write(ICM_WHO_AM_I_REG);
  uint8_t err = Wire.endTransmission(false);
  if (err != 0) {
    Serial.printf("  WHO_AM_I @0x%02X : echec ecriture registre (err %u)\n", addr, err);
    return;
  }
  uint8_t n = Wire.requestFrom(addr, (uint8_t)1);
  if (n != 1) {
    Serial.printf("  WHO_AM_I @0x%02X : echec lecture (%u octet)\n", addr, n);
    return;
  }
  uint8_t v = Wire.read();
  Serial.printf("  WHO_AM_I @0x%02X = 0x%02X (attendu 0x%02X) %s\n",
                addr, v, ICM_WHO_AM_I_VAL, v == ICM_WHO_AM_I_VAL ? "OK" : "INATTENDU");
}

void setup() {
  Serial.begin(115200);
  delay(2000);
}

void loop() {
  Serial.println("\n========== Test I2C (SDA=GPIO6, SCL=GPIO7) ==========");
  pinMode(PIN_SDA, INPUT);
  pinMode(PIN_SCL, INPUT);
  delay(5);
  Serial.printf("  lignes au repos : SDA=%s, SCL=%s\n", level(PIN_SDA), level(PIN_SCL));
  busRecovery();

  Wire.begin(PIN_SDA, PIN_SCL, 100000);
  // Lecture directe avant tout scan
  readWhoAmI(0x69);
  readWhoAmI(0x68);
  // Plage d'adresses standard uniquement : 0x00-0x07 et 0x78-0x7F sont reservees
  // (0x7E = adresse de diffusion I3C, que l'ICM-45686 interprete)
  int n = 0;
  for (uint8_t a = 0x08; a <= 0x77; a++) {
    Wire.beginTransmission(a);
    if (Wire.endTransmission() == 0) {
      Serial.printf("  peripherique trouve a 0x%02X\n", a);
      n++;
    }
  }
  Serial.printf("  %d peripherique(s)\n", n);
  readWhoAmI(0x69);
  Wire.end();

  delay(2000);
}
