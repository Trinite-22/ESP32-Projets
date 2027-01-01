#include <esp_now.h>
#include <WiFi.h>
#include <esp_wifi.h>

// =========================================================================
// 1. RÉGLAGES
// =========================================================================
// 🔴 REMPLACEZ PAR L'ADRESSE MAC DE VOTRE ESP32 RÉCEPTEUR 🔴
// Pour la trouver, téléversez d'abord Esp32_MacAddress.ino sur le récepteur.
uint8_t broadcastAddress[] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x00};

// Code commun à la télécommande et au bras : le bras ignore les messages qui n'ont pas le bon code.
// Choisissez votre nombre, et mettez LE MÊME dans les deux programmes.
const int CODE_TELECOMMANDE = 2026;

const int NB_SERVOS = 4;
const int brochesPot[NB_SERVOS] = {32, 33, 34, 35};

// Angles envoyés quand chaque potentiomètre est au minimum et au maximum
const int ANGLE_MIN[NB_SERVOS] = {10, 0, 0, 0};
const int ANGLE_MAX[NB_SERVOS] = {90, 180, 170, 180};

// Le facteur de lissage (entre 0.0 et 1.0)
// 0.1 = Très fluide mais un peu lent (beaucoup d'inertie)
// 0.5 = Plus réactif mais moins filtré
// 1.0 = Aucun lissage (tremblements)
const float LISSAGE = 0.5;

// =========================================================================
// 2. LE MESSAGE ENVOYÉ AU BRAS
// =========================================================================
// Ce "moule" doit être rigoureusement identique dans le programme du récepteur.
typedef struct struct_message {
  int code;
  int angles[NB_SERVOS];
} struct_message;

struct_message brasData;
esp_now_peer_info_t peerInfo;

// Valeurs filtrées des potentiomètres (en float pour la précision)
float valFiltree[NB_SERVOS];

// Le bras a-t-il reçu le dernier message ?
volatile bool dernierEnvoiRecu = true;
unsigned long dernierAvertissement = 0;

// =========================================================================
// 3. INITIALISATION
// =========================================================================
// Répète un message d'erreur toutes les 3 secondes. Le programme ne va pas plus loin.
void bloquer(const char* message) {
  while (true) {
    Serial.println(message);
    delay(3000);
  }
}

// Renvoie true si l'adresse MAC a été remplie (au moins une valeur différente de 0)
bool adresseRenseignee() {
  for (int i = 0; i < 6; i++) {
    if (broadcastAddress[i] != 0) return true;
  }
  return false;
}

void setup() {
  Serial.begin(115200);

  if (!adresseRenseignee()) {
    bloquer("ERREUR : remplissez broadcastAddress avec l'adresse MAC du récepteur.");
  }

  WiFi.mode(WIFI_STA);
  esp_wifi_set_channel(1, WIFI_SECOND_CHAN_NONE);

  if (esp_now_init() != ESP_OK) {
    bloquer("ERREUR : ESP-NOW n'a pas pu démarrer.");
  }

  // Après chaque envoi, l'ESP32 nous dit si le récepteur a bien reçu le message.
  // "auto" laisse le compilateur choisir le type, qui change selon la version du support ESP32.
  esp_now_register_send_cb([](auto info, esp_now_send_status_t statut) {
    dernierEnvoiRecu = (statut == ESP_NOW_SEND_SUCCESS);
  });

  memset(&peerInfo, 0, sizeof(peerInfo));
  memcpy(peerInfo.peer_addr, broadcastAddress, 6);
  peerInfo.channel = 1;
  peerInfo.encrypt = false;
  if (esp_now_add_peer(&peerInfo) != ESP_OK) {
    bloquer("ERREUR : cette adresse MAC n'est pas acceptée.");
  }

  // Initialise les filtres avec la première lecture pour éviter un démarrage brusque
  for (int i = 0; i < NB_SERVOS; i++) {
    valFiltree[i] = analogRead(brochesPot[i]);
  }
  Serial.println("Télécommande prête.");
}

// =========================================================================
// 4. BOUCLE PRINCIPALE
// =========================================================================
void loop() {
  brasData.code = CODE_TELECOMMANDE;

  for (int i = 0; i < NB_SERVOS; i++) {
    // 1. Lecture brute du potentiomètre (entre 0 et 4095)
    int brut = analogRead(brochesPot[i]);

    // 2. Application du filtre passe-bas (Lissage exponentiel)
    valFiltree[i] = (LISSAGE * brut) + ((1.0 - LISSAGE) * valFiltree[i]);

    // 3. Conversion de la valeur filtrée en angle
    brasData.angles[i] = map((int)valFiltree[i], 0, 4095, ANGLE_MIN[i], ANGLE_MAX[i]);
  }

  // 4. Envoi des 4 angles en un seul message
  esp_now_send(broadcastAddress, (uint8_t *) &brasData, sizeof(brasData));

  // 5. Avertissement si le bras ne reçoit rien (au plus un message toutes les 2 secondes)
  if (!dernierEnvoiRecu && millis() - dernierAvertissement > 2000) {
    Serial.println("Le bras ne répond pas : vérifiez son adresse MAC et son alimentation.");
    dernierAvertissement = millis();
  }

  // Pause nécessaire pour laisser l'ADC et le Wi-Fi respirer
  delay(50);
}
