
/*
 * Serveur TCP — Arduino UNO R4 WiFi
 *
 * Reçoit les données de position du programme Aruco_detection.py
 *
 * Format TCP :
 *   3 entiers signés int32_t big-endian = 12 octets
 *   [x_mm (4)] [y_mm (4)] [angle (4)]
 *
 * Serveur TCP : port 80
 * IP fixe : 192.168.1.3
 *
 * Transmission I2C :
 *   3 entiers signés int16_t = 6 octets
 *   Adresse esclave : 27
 */

// Bibliothèques Arduino UNO R4 WiFi
#include <WiFiS3.h>
#include <Wire.h>

// ─── Configuration WiFi ─────────────────────────────────────

#define STASSID "NETGEAR00"
#define STAPSK  "manicteapot411"

IPAddress ip(192, 168, 1, 3);
IPAddress gateway(192, 168, 1, 1);
IPAddress subnet(255, 255, 255, 0);
IPAddress dns(192, 168, 1, 1);

const uint16_t TCP_PORT = 80;

WiFiServer server(TCP_PORT);

// ─── Configuration I2C ──────────────────────────────────────

const uint8_t I2C_ADDRESS = 27;

// ─── Variables de position ──────────────────────────────────

int32_t cmd_x = 0;
int32_t cmd_y = 0;
int32_t cmd_angle = 0;

bool new_data = false;

#define PACKET_SIZE 12

// Buffer de réception TCP
uint8_t buf[PACKET_SIZE];
uint8_t buf_idx = 0;

// ─── Décodage entier signé 32 bits big-endian ───────────────

int32_t decode_int32(const uint8_t *buf) {

  uint32_t value =
      ((uint32_t)buf[0] << 24) |
      ((uint32_t)buf[1] << 16) |
      ((uint32_t)buf[2] << 8)  |
      ((uint32_t)buf[3]);

  return (int32_t)value;
}

// ─── Conversion int32 vers int16 avec saturation ────────────

int16_t to_int16(int32_t value) {

  if (value > 32767) return 32767;
  if (value < -32768) return -32768;

  return (int16_t)value;
}

// ─── Envoi des données au robot par I2C ─────────────────────

void send_to_robot() {

  int16_t x = to_int16(cmd_x);
  int16_t y = to_int16(cmd_y);
  int16_t angle = to_int16(cmd_angle);

  // Préparation des 6 octets
  uint8_t data[6];

  memcpy(&data[0], &x, 2);
  memcpy(&data[2], &y, 2);
  memcpy(&data[4], &angle, 2);

  Wire.beginTransmission(I2C_ADDRESS);

  Wire.write(data, sizeof(data));

  uint8_t error = Wire.endTransmission();

  if (error == 0) {
    Serial.println("[I2C] Transmission OK");
  } else {
    Serial.print("[I2C] Erreur : ");
    Serial.println(error);
  }
}

// ─── Configuration initiale ─────────────────────────────────

void setup() {

  pinMode(LED_BUILTIN, OUTPUT);

  Serial.begin(115200);

  delay(1000);

  Serial.println();
  Serial.println("==================================");
  Serial.println(" Arduino UNO R4 WiFi");
  Serial.println(" Serveur TCP - Position Aruco");
  Serial.println("==================================");

  // Initialisation I2C
  Wire.begin();

  Serial.println("[I2C] Bus initialise");

  // Configuration IP fixe
  WiFi.config(ip, dns, gateway, subnet);

  // Connexion WiFi
  Serial.print("[WiFi] Connexion a ");
  Serial.println(STASSID);

  while (WiFi.begin(STASSID, STAPSK) != WL_CONNECTED) {

    Serial.print(".");
    delay(2000);
  }

  Serial.println();
  Serial.println("[WiFi] Connecte !");

  // Affichage IP
  Serial.print("[WiFi] Adresse IP : ");
  Serial.println(WiFi.localIP());

  // Affichage MAC
  byte mac[6];

  WiFi.macAddress(mac);

  Serial.print("[WiFi] Adresse MAC : ");

  for (int i = 0; i < 6; i++) {

    if (mac[i] < 16) Serial.print("0");

    Serial.print(mac[i], HEX);

    if (i < 5) Serial.print(":");
  }

  Serial.println();

  // Démarrage serveur TCP
  server.begin();

  Serial.print("[TCP] Serveur demarre sur port ");
  Serial.println(TCP_PORT);

  Serial.println("[TCP] En attente du client Aruco...");
}

// ─── Boucle principale ──────────────────────────────────────

void loop() {

  // Vérification connexion WiFi
  if (WiFi.status() != WL_CONNECTED) {

    Serial.println("[WiFi] Connexion perdue");

    while (WiFi.begin(STASSID, STAPSK) != WL_CONNECTED) {
      delay(2000);
      Serial.println("[WiFi] Nouvelle tentative...");
    }

    Serial.println("[WiFi] Reconnecte !");
  }

  // Recherche d'un client TCP
  WiFiClient client = server.available();

  if (client) {

    Serial.println("[TCP] Client connecte");

    buf_idx = 0;

    unsigned long last_data = millis();

    // Réception des données
    while (client.connected()) {
      // Lecture des octets disponibles
      while (client.available() && buf_idx < PACKET_SIZE) {

        int c = client.read();

        if (c >= 0) {

          buf[buf_idx++] = (uint8_t)c;

          last_data = millis();
        }
      }

      // Paquet complet reçu
      if (buf_idx == PACKET_SIZE) {

        // Extraction des trois entiers 32 bits
        cmd_x = decode_int32(&buf[0]);
        cmd_y = decode_int32(&buf[4]);
        cmd_angle = decode_int32(&buf[8]);

        new_data = true;

        buf_idx = 0;

        // Affichage des commandes
        Serial.println("------------------------------");

        Serial.print("[CMD] X = ");
        Serial.println(cmd_x);

        Serial.print("[CMD] Y = ");
        Serial.println(cmd_y);

        Serial.print("[CMD] Angle = ");
        Serial.println(cmd_angle);

        // Transmission au robot
        send_to_robot();
      }

      // Petite pause pour éviter de monopoliser le processeur
      delay(1);
    }

    client.stop();

    Serial.println("[TCP] Client deconnecte");
  }

  // Traitement éventuel des nouvelles données
  if (new_data) {

    new_data = false;

    // Traitements supplémentaires ici
  }
}
