
#include <WiFi.h>
#include <PubSubClient.h>
#include <DHT.h>
#include <ESP32Servo.h>

// ================= WIFI =================
const char* ssid = "Wokwi-GUEST";
const char* password = "";

// ================= MQTT =================
const char* mqtt_server = "broker.emqx.io";
const int mqtt_port = 1883;
const char* nim = "2410020126";

// TOPIC MQTT
const char* topic_suhu = "iot/2410020126/sensor/suhu";
const char* topic_led = "iot/2410020126/aktuator/led";
const char* topic_status = "iot/2410020126/status/led";
const char* topic_pwm = "iot/2410020126/aktuator/pwm";
const char* topic_alarm = "iot/2410020126/alarm/suhu";
const char* topic_mode = "iot/2410020126/mode";
const char* topic_buzzer = "iot/2410020126/aktuator/buzzer";
const char* topic_servo = "iot/2410020126/aktuator/servo";

// ================= PIN =================
#define DHTPIN 15
#define DHTTYPE DHT22
#define LED_PIN 2
#define BUZZER_PIN 4
#define SERVO_PIN 13

// ================= OBJECT =================
DHT dht(DHTPIN, DHTTYPE);
Servo servoMotor;

WiFiClient espClient;
PubSubClient client(espClient);

// ================= VARIABLE =================
unsigned long previousMillis = 0;
const long interval = 5000;

int ledPwm = 0;
bool ledState = false;
bool buzzerState = false;
bool autoMode = true;
int servoAngle = 0;

float suhuTerakhir = 0;
bool alarmAktif = false;

// ================= WIFI =================
void setup_wifi() {
  Serial.print("Menghubungkan ke WiFi...");

  WiFi.begin(ssid, password, 6);

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println();
  Serial.println("WiFi Terhubung!");
  Serial.print("IP Address: ");
  Serial.println(WiFi.localIP());
}

// ================= STATUS LED =================
void publishStatus() {
  if (client.connected()) {
    client.publish(topic_status, ledState ? "ON" : "OFF");
  }

  Serial.print("Status LED: ");
  Serial.println(ledState ? "ON" : "OFF");
}

// ================= KONTROL LED PWM =================
void setLED(int nilai) {
  ledPwm = constrain(nilai, 0, 255);

  analogWrite(LED_PIN, ledPwm);

  ledState = ledPwm > 0;

  Serial.print("Kecerahan LED: ");
  Serial.println(ledPwm);

  publishStatus();
}

// ================= BUZZER =================
void setBuzzer(bool aktif) {
  buzzerState = aktif;

  if (aktif) {
    tone(BUZZER_PIN, 1000);
  } else {
    noTone(BUZZER_PIN);
  }

  Serial.println(aktif ? "BUZZER ON" : "BUZZER OFF");
}

// ================= SERVO =================
void setServo(int sudut) {
  servoAngle = constrain(sudut, 0, 180);

  servoMotor.write(servoAngle);

  Serial.print("Posisi Servo: ");
  Serial.println(servoAngle);
}

// ================= MQTT CALLBACK =================
void callback(char* topic, byte* payload, unsigned int length) {
  String pesan = "";

  for (unsigned int i = 0; i < length; i++) {
    pesan += (char)payload[i];
  }

  String topik = String(topic);

  Serial.print("Pesan diterima: ");
  Serial.println(pesan);

  // KONTROL LED ON/OFF
  if (topik == topic_led) {
    if (pesan == "ON") {
      setLED(255);
    } 
    else if (pesan == "OFF") {
      setLED(0);
    }
  }

  // KONTROL KECERAHAN PWM
  else if (topik == topic_pwm) {
    setLED(pesan.toInt());
  }

  // MODE AUTO / MANUAL
  else if (topik == topic_mode) {
    if (pesan == "AUTO") {
      autoMode = true;
      Serial.println("MODE AUTO");

      if (suhuTerakhir > 35) {
        setBuzzer(true);
        setServo(90);
      } else {
        setBuzzer(false);
        setServo(0);
      }
    }

    else if (pesan == "MANUAL") {
      autoMode = false;
      Serial.println("MODE MANUAL");
    }
  }

  // KONTROL BUZZER MANUAL
  else if (topik == topic_buzzer && !autoMode) {
    if (pesan == "ON") {
      setBuzzer(true);
    } 
    else if (pesan == "OFF") {
      setBuzzer(false);
    }
  }

  // KONTROL SERVO MANUAL
  else if (topik == topic_servo && !autoMode) {
    setServo(pesan.toInt());
  }
}

// ================= MQTT RECONNECT =================
void reconnect() {
  while (!client.connected()) {
    Serial.print("Menghubungkan ke MQTT...");

    String clientId = "ESP32-" + String(nim);

    if (client.connect(clientId.c_str())) {
      Serial.println("Terhubung!");

      client.subscribe(topic_led);
      client.subscribe(topic_pwm);
      client.subscribe(topic_mode);
      client.subscribe(topic_buzzer);
      client.subscribe(topic_servo);

      Serial.println("Subscribe semua topic berhasil!");

      publishStatus();

    } else {
      Serial.print("Gagal, rc=");
      Serial.println(client.state());

      delay(5000);
    }
  }
}

// ================= SETUP =================
void setup() {
  Serial.begin(115200);

  pinMode(LED_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);

  analogWrite(LED_PIN, 0);

  // PERSIAPAN SENSOR DHT22
  dht.begin();
  Serial.println("Menyiapkan sensor DHT22...");
  delay(2000);

  // PERSIAPAN SERVO
  servoMotor.setPeriodHertz(50);
  servoMotor.attach(SERVO_PIN, 500, 2400);
  servoMotor.write(0);

  // KONEKSI WIFI
  setup_wifi();

  // KONEKSI MQTT
  client.setServer(mqtt_server, mqtt_port);
  client.setCallback(callback);

  Serial.println("Sistem IoT Level 1, 2, dan 3 Siap!");
}

// ================= LOOP =================
void loop() {

  if (!client.connected()) {
    reconnect();
  }

  client.loop();

  unsigned long sekarang = millis();

  if (sekarang - previousMillis >= interval) {
    previousMillis = sekarang;

    // BACA SENSOR DHT22
    float suhu = dht.readTemperature();

    // COBA BACA ULANG JIKA GAGAL
    if (isnan(suhu)) {
      Serial.println("Pembacaan DHT22 gagal, mencoba ulang...");
      delay(250);
      suhu = dht.readTemperature();
    }

    if (isnan(suhu)) {
      Serial.println("Gagal membaca sensor DHT22!");
      Serial.println("Periksa kabel VCC, DATA GPIO15, dan GND.");
      return;
    }

    suhuTerakhir = suhu;

    Serial.print("Suhu: ");
    Serial.print(suhu);
    Serial.println(" °C");

    // KIRIM SUHU KE MQTT
    char payload[20];
    dtostrf(suhu, 1, 2, payload);

    client.publish(topic_suhu, payload);

    Serial.println("Suhu berhasil dikirim ke MQTT!");

    // ================= LEVEL 2: ALARM =================
    if (suhu > 35) {
      client.publish(topic_alarm, "BAHAYA");

      if (!alarmAktif) {
        Serial.println("PERINGATAN! SUHU DI ATAS 35 C");
        alarmAktif = true;
      }
    } 
    else {
      client.publish(topic_alarm, "NORMAL");
      alarmAktif = false;
    }

    // ================= LEVEL 3: MODE AUTO =================
    if (autoMode) {
      if (suhu > 35) {
        setBuzzer(true);
        setServo(90);
      } 
      else {
        setBuzzer(false);
        setServo(0);
      }
    }
  }
}
