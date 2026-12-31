#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <UniversalTelegramBot.h>
#include <ArduinoJson.h>

// =========================================================================
// 1. CONFIGURATION DU RÉSEAU ET DU BOT
// =========================================================================
const char* ssid = "";
const char* password = "";

const String BOT_TOKEN = "";
const String CHAT_ID_AUTORISE = "";

// =========================================================================
// 2. CONFIGURATION DU MATÉRIEL ET DE L'ARROSAGE
// =========================================================================
const int brocheRelais = 26;
const unsigned long dureeArrosage = 5000;  // Durée en millisecondes (5 secondes)

// =========================================================================
// 3. OBJETS DE COMMUNICATION ET VARIABLES GLOBALES
// =========================================================================
WiFiClientSecure clientSecurise;
UniversalTelegramBot bot(BOT_TOKEN, clientSecurise);

// --- Variables partagées entre les deux cœurs ---
volatile bool arrosageEnCours = false;            // L'eau doit-elle couler ?
volatile unsigned long tempsDebutArrosage = 0;    // Moment où l'arrosage a commencé
volatile bool finAAnnoncer = false;               // Reste-t-il un message "Arrosage terminé" à envoyer ?
portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;  // Verrou pour l'accès simultané

// --- Variables de la boucle principale (Wi-Fi et Telegram) ---
const unsigned long delaiVerification = 1000;   // Attente entre deux lectures des messages
const unsigned long delaiReconnexion = 15000;   // Attente entre deux essais de connexion Wi-Fi
const unsigned long delaiNouvelEnvoi = 5000;    // Attente après un envoi raté
unsigned long derniereVerification = 0;
unsigned long dernierEssaiWifi = 0;
unsigned long dernierEchecEnvoi = 0;
bool envoiRate = false;
bool wifiConnecte = false;
bool demarrageAnnonce = false;
int idMessageDemarrage = 0;  // Numéro du message de démarrage : les messages plus anciens sont ignorés

// =========================================================================
// 4. TÂCHE DU CŒUR 0 — La pompe
// =========================================================================
// Cette tâche est la seule à toucher au relais. Elle ne dépend pas d'Internet :
// elle coupe donc l'eau à l'heure, même si Telegram ne répond plus.
void tachePompe(void* param) {
  bool pompeAllumee = false;

  while (true) {
    portENTER_CRITICAL(&mux);
    if (arrosageEnCours && (millis() - tempsDebutArrosage >= dureeArrosage)) {
      arrosageEnCours = false;  // Le temps est écoulé
      finAAnnoncer = true;      // La boucle principale enverra le message
    }
    bool doitCouler = arrosageEnCours;
    portEXIT_CRITICAL(&mux);

    if (doitCouler != pompeAllumee) {
      pompeAllumee = doitCouler;
      digitalWrite(brocheRelais, pompeAllumee ? LOW : HIGH);  // LOW = relais allumé
      Serial.println(pompeAllumee ? "Relais ALLUMÉ" : "Relais ÉTEINT");
    }

    vTaskDelay(10);
  }
}

// =========================================================================
// 5. FONCTION POUR TRAITER LES MESSAGES REÇUS
// =========================================================================
void traiterNouveauxMessages(int nombreDeMessages) {

  for (int i = 0; i < nombreDeMessages; i++) {

    String chat_id = bot.messages[i].chat_id;
    String texteRecu = bot.messages[i].text;
    String nomExpediteur = bot.messages[i].from_name;

    Serial.print("Message de ");
    Serial.print(nomExpediteur);
    Serial.print(" (ID: ");
    Serial.print(chat_id);
    Serial.print(") : ");
    Serial.println(texteRecu);

    // --- LE FILTRE DE SÉCURITÉ ---
    if (chat_id != CHAT_ID_AUTORISE) {
      bot.sendMessage(chat_id, "⛔ Accès refusé. Tu n'as pas l'autorisation de contrôler ce système.", "");
      Serial.println("ALERTE : Tentative d'accès non autorisée bloquée !");
      continue;
    }

    // --- LE FILTRE DES ANCIENNES COMMANDES ---
    // Sans lui, une commande envoyée pendant que l'ESP32 était éteint lancerait la pompe au démarrage
    if (bot.messages[i].message_id < idMessageDemarrage) {
      Serial.println("Ancienne commande ignorée.");
      continue;
    }

    // --- LES COMMANDES ---
    if (texteRecu == "Jarvis") {
      String messageBienvenue = "Salut patron ! Le système est sécurisé.\n";
      messageBienvenue += "Que voulez-vous que je fasse?";
      bot.sendMessage(chat_id, messageBienvenue, "");
    }

    else if (texteRecu == "Lance l'arrosage") {
      bool peutDemarrer = false;
      portENTER_CRITICAL(&mux);
      // On vérifie qu'un arrosage n'est pas DÉJÀ en cours
      if (!arrosageEnCours) {
        arrosageEnCours = true;
        tempsDebutArrosage = millis();
        finAAnnoncer = false;
        peutDemarrer = true;
      }
      portEXIT_CRITICAL(&mux);

      if (peutDemarrer) bot.sendMessage(chat_id, "Arrosage lancé 💧...", "");
      else bot.sendMessage(chat_id, "L'arrosage est déjà en cours ! ⏳", "");
    }

    else if (texteRecu == "Arrête l'arrosage") {
      portENTER_CRITICAL(&mux);
      bool etaitEnCours = arrosageEnCours;
      arrosageEnCours = false;
      portEXIT_CRITICAL(&mux);

      if (etaitEnCours) bot.sendMessage(chat_id, "Arrosage arrêté 🛑.", "");
      else bot.sendMessage(chat_id, "Aucun arrosage en cours.", "");
    }

    else {
      bot.sendMessage(chat_id, "Commande inconnue..", "");
    }
  }
}

// =========================================================================
// 6. INITIALISATION
// =========================================================================
void setup() {
  Serial.begin(115200);

  pinMode(brocheRelais, OUTPUT);
  digitalWrite(brocheRelais, HIGH);  // Pompe éteinte au démarrage

  // La pompe a sa propre tâche, sur le Cœur 0. La boucle loop() tourne sur le Cœur 1.
  xTaskCreatePinnedToCore(tachePompe, "Pompe", 4096, NULL, 2, NULL, 0);

  Serial.println("Connexion au Wi-Fi...");
  WiFi.begin(ssid, password);
  clientSecurise.setInsecure();
}

// =========================================================================
// 7. BOUCLE PRINCIPALE (CŒUR 1) — Wi-Fi et Telegram
// =========================================================================
void loop() {

  // 1. CONNEXION WI-FI
  if (WiFi.status() != WL_CONNECTED) {
    wifiConnecte = false;
    if (millis() - dernierEssaiWifi >= delaiReconnexion) {
      Serial.println("Wi-Fi absent, nouvel essai de connexion...");
      WiFi.reconnect();
      dernierEssaiWifi = millis();
    }
    delay(100);
    return;  // Sans Wi-Fi, inutile d'essayer Telegram
  }
  if (!wifiConnecte) {
    wifiConnecte = true;
    Serial.println("Wi-Fi connecté !");
  }

  // 2. MESSAGES À ENVOYER (renvoyés 5 secondes plus tard en cas d'échec)
  if (envoiRate && millis() - dernierEchecEnvoi >= delaiNouvelEnvoi) envoiRate = false;

  if (!demarrageAnnonce && !envoiRate) {
    demarrageAnnonce = bot.sendMessage(CHAT_ID_AUTORISE, "🌱 Jarvis est en ligne.", "");
    if (demarrageAnnonce) idMessageDemarrage = bot.last_sent_message_id;
    else {
      Serial.println("Telegram ne répond pas : vérifiez Internet, le token et l'identifiant.");
      envoiRate = true;
      dernierEchecEnvoi = millis();
    }
  }
  else if (finAAnnoncer && !envoiRate) {
    finAAnnoncer = false;
    if (!bot.sendMessage(CHAT_ID_AUTORISE, "Arrosage terminé ✅!", "")) {
      finAAnnoncer = true;
      envoiRate = true;
      dernierEchecEnvoi = millis();
    }
  }

  // 3. MESSAGES REÇUS
  if (demarrageAnnonce && millis() - derniereVerification > delaiVerification) {
    int nombreDeMessages = bot.getUpdates(bot.last_message_received + 1);

    while (nombreDeMessages) {
      Serial.println("Nouveau message !");
      traiterNouveauxMessages(nombreDeMessages);
      nombreDeMessages = bot.getUpdates(bot.last_message_received + 1);
    }
    derniereVerification = millis();
  }

  delay(10);
}
