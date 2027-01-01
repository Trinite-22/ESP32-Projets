#include <esp_now.h>
#include <WiFi.h>
#include <esp_wifi.h>
#include <ESP32Servo.h>

// =========================================================================
// 1. RÉGLAGES
// =========================================================================
// Code commun à la télécommande et au bras. Mettez LE MÊME nombre dans les deux programmes.
const int CODE_TELECOMMANDE = 2026;

const int NB_SERVOS = 4;

// Broches de sortie (PWM) qui envoient à chaque servomoteur le signal indiquant son angle.
const int brochesServo[NB_SERVOS] = {13, 12, 14, 26};

// Limites de chaque servomoteur : le bras ne les dépasse jamais, quel que soit le message reçu.
const int ANGLE_MIN[NB_SERVOS] = {10, 0, 0, 0};
const int ANGLE_MAX[NB_SERVOS] = {90, 180, 170, 180};

// Position de sécurité au démarrage
const int ANGLE_DEPART[NB_SERVOS] = {70, 70, 100, 0};

// La broche 2 correspond à la LED bleue intégrée sur la majorité des cartes ESP32
const int pinLED = 2;

// Sans message pendant ce temps (en millisecondes), on considère que la télécommande est perdue.
const unsigned long DELAI_PERTE_SIGNAL = 1000;

// =========================================================================
// 2. VARIABLES
// =========================================================================
// Ce "moule" doit être rigoureusement identique dans le programme de l'émetteur.
typedef struct struct_message {
  int code;
  int angles[NB_SERVOS];
} struct_message;

Servo servos[NB_SERVOS];

// --- Variables partagées entre la réception Wi-Fi et la boucle principale ---
int anglesDemandes[NB_SERVOS];
volatile bool nouveauMessage = false;
portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED; // Verrou pour l'accès simultané

// --- Variables de la boucle principale ---
int cibles[NB_SERVOS];      // Angles à atteindre
int positions[NB_SERVOS];   // Angles actuels
bool signalPresent = false;
bool rattrapage = false;    // true = le bras rejoint lentement la position de la télécommande
unsigned long dernierMessage = 0;
unsigned long dernierAffichage = 0;

// =========================================================================
// 3. RÉCEPTION D'UN MESSAGE
// =========================================================================
// Cette fonction n'est pas appelée dans loop() : le Wi-Fi l'exécute tout seul dès qu'un message arrive.
// Elle doit être très courte, sinon elle ralentit le Wi-Fi. Elle note donc seulement les angles demandés.
void OnDataRecv(const esp_now_recv_info *info, const uint8_t *incomingData, int len) {
  struct_message recu;

  // On ignore un message qui n'a pas la bonne taille : il ne vient pas de notre télécommande.
  if (len != sizeof(recu)) return;

  // On copie les octets bruts dans notre "moule" pour pouvoir lire les variables.
  memcpy(&recu, incomingData, sizeof(recu));

  // On ignore un message qui n'a pas le bon code.
  if (recu.code != CODE_TELECOMMANDE) return;

  portENTER_CRITICAL(&mux);
  for (int i = 0; i < NB_SERVOS; i++) {
    // constrain garde l'angle entre les limites du servomoteur
    anglesDemandes[i] = constrain(recu.angles[i], ANGLE_MIN[i], ANGLE_MAX[i]);
  }
  nouveauMessage = true;
  portEXIT_CRITICAL(&mux);
}

// =========================================================================
// 4. MOUVEMENT DES SERVOMOTEURS
// =========================================================================
void bougerServos() {
  // En rattrapage, on avance d'1 degré à la fois. Ensuite, on suit la télécommande sans attendre.
  int pas = rattrapage ? 1 : 180;
  bool enPlace = true;

  for (int i = 0; i < NB_SERVOS; i++) {
    int ecart = cibles[i] - positions[i];
    positions[i] += constrain(ecart, -pas, pas);
    servos[i].write(positions[i]);
    if (abs(cibles[i] - positions[i]) > 2) enPlace = false;
  }

  if (enPlace) rattrapage = false;
}

// =========================================================================
// 5. INITIALISATION
// =========================================================================
void setup() {
  Serial.begin(115200);

  pinMode(pinLED, OUTPUT);
  digitalWrite(pinLED, LOW); // Éteinte par défaut

  // --- SERVOMOTEURS ---
  // L'ESP32 possède des générateurs PWM indépendants du processeur central.
  // On en réserve 4 pour garantir un signal très stable, sans faire trembler les servomoteurs.
  for (int i = 0; i < NB_SERVOS; i++) {
    ESP32PWM::allocateTimer(i);
  }

  for (int i = 0; i < NB_SERVOS; i++) {
    // La fréquence standard des servomoteurs classiques est de 50 Hz (un signal toutes les 20 millisecondes).
    servos[i].setPeriodHertz(50);
    // 500 et 2400 sont les durées d'impulsion en microsecondes (0 degré = 500us, 180 degrés = 2400us).
    servos[i].attach(brochesServo[i], 500, 2400);

    anglesDemandes[i] = ANGLE_DEPART[i];
    positions[i] = ANGLE_DEPART[i];
    servos[i].write(positions[i]);
  }

  // --- RADIO ---
  // ESP-NOW ne cherche pas le canal tout seul : la télécommande et le bras doivent utiliser le même (ici le 1).
  WiFi.mode(WIFI_STA);
  esp_wifi_set_channel(1, WIFI_SECOND_CHAN_NONE);

  if (esp_now_init() != ESP_OK) {
    Serial.println("ERREUR : ESP-NOW n'a pas pu démarrer.");
    return;
  }

  // On indique quelle fonction exécuter lorsqu'un message arrive.
  esp_now_register_recv_cb(OnDataRecv);
  Serial.println("Bras prêt. En attente de la télécommande...");
}

// =========================================================================
// 6. BOUCLE PRINCIPALE
// =========================================================================
void loop() {
  // 1. Récupère les derniers angles demandés
  portENTER_CRITICAL(&mux);
  bool messageArrive = nouveauMessage;
  nouveauMessage = false;
  for (int i = 0; i < NB_SERVOS; i++) {
    cibles[i] = anglesDemandes[i];
  }
  portEXIT_CRITICAL(&mux);

  // 2. Surveille la télécommande
  if (messageArrive) {
    dernierMessage = millis();
    digitalWrite(pinLED, !digitalRead(pinLED)); // La LED clignote tant que des messages arrivent
    if (!signalPresent) {
      signalPresent = true;
      rattrapage = true; // Le bras rejoint la télécommande en douceur
      Serial.println("Télécommande connectée.");
    }
  }
  else if (signalPresent && millis() - dernierMessage > DELAI_PERTE_SIGNAL) {
    signalPresent = false;
    digitalWrite(pinLED, LOW);
    Serial.println("Signal perdu : le bras garde sa position.");
  }

  // 3. Fait bouger le bras
  if (signalPresent) bougerServos();

  // 4. Affiche les angles deux fois par seconde
  if (signalPresent && millis() - dernierAffichage > 500) {
    dernierAffichage = millis();
    for (int i = 0; i < NB_SERVOS; i++) {
      Serial.print("S");
      Serial.print(i + 1);
      Serial.print(": ");
      Serial.print(positions[i]);
      Serial.print("°  ");
    }
    Serial.println();
  }

  delay(20);
}
