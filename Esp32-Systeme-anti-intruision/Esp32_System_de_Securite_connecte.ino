#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <UniversalTelegramBot.h>
#include <ArduinoJson.h>

// --- Configuration ---
const char* ssid = "VOTRE_SSID";
const char* mot_de_passe = "VOTRE_MOT_DE_PASSE";
const String TOKEN_BOT = "VOTRE_TOKEN_BOT";
const String ID_CHAT_AUTORISE = "VOTRE_ID_CHAT";

// --- Broches Matérielles ---
const int brocheIR = 27;
const int brocheBuzzer = 26;

// --- Réglages ---
// Signal envoyé par le capteur quand il détecte quelqu'un :
//   LOW  = capteur d'obstacle infrarouge (ex : FC-51)
//   HIGH = capteur de mouvement PIR (ex : HC-SR501)
const int SIGNAL_DETECTION = LOW;

// Temps pour quitter la pièce avant l'armement (15000 = 15 secondes)
const unsigned long DELAI_ARMEMENT_MS = 15000;

// --- État Partagé (Multicœur) ---
volatile bool systemeArme = false;    // S'arme tout seul après le délai, au démarrage
volatile bool alarmeActive = false;
volatile bool alerteAEnvoyer = false; // Levé par la détection, baissé une fois le message parti
volatile bool armementEnAttente = false;
volatile unsigned long heureArmementPrevue = 0;
portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;

WiFiClientSecure clientSecurise;
UniversalTelegramBot bot(TOKEN_BOT, clientSecurise);
int idMessageDemarrage = 0; // Numéro du message de démarrage : les messages plus anciens sont ignorés

void gererNouveauxMessages(int nbNouveauxMessages) {
  for (int i = 0; i < nbNouveauxMessages; i++) {
    String chat_id = bot.messages[i].chat_id;
    String texte = bot.messages[i].text;

    // Vérification de sécurité pour ignorer les messages provenant d'inconnus
    if (chat_id != ID_CHAT_AUTORISE) {
      bot.sendMessage(chat_id, "⛔ Accès refusé.", "");
      continue;
    }

    // Ignore les commandes envoyées avant le démarrage (ex : pendant une coupure de courant)
    if (bot.messages[i].message_id < idMessageDemarrage) {
      Serial.println("Ancienne commande ignorée.");
      continue;
    }

    if (texte == "Statut") {
      String statut = "Statut du Système :\n";
      statut += systemeArme ? "🛡️ ARMÉ\n" : "💤 MODE VEILLE\n";
      statut += alarmeActive ? "🚨 ALARME ACTIVE !" : "✅ SÉCURISÉ";
      bot.sendMessage(chat_id, statut, "");
    } 
    else if (texte == "Désactiver l'alarme") {
      portENTER_CRITICAL(&mux);
      alarmeActive = false;
      systemeArme = false;
      alerteAEnvoyer = false;
      armementEnAttente = false; // Annule aussi un armement en cours
      portEXIT_CRITICAL(&mux);
      digitalWrite(brocheBuzzer, LOW);
      bot.sendMessage(chat_id, "🔇 Alarme désactivée. Système en mode veille.", "");
    } 
    else if (texte == "Activer l'alarme") {
      bot.sendMessage(chat_id, "🛡️ Activation dans " + String(DELAI_ARMEMENT_MS / 1000) + "s... Veuillez quitter la pièce.", "");
      portENTER_CRITICAL(&mux);
      heureArmementPrevue = millis() + DELAI_ARMEMENT_MS;
      armementEnAttente = true;
      portEXIT_CRITICAL(&mux);
    }
  }
}

// --- Cœur 0 : Détection en Temps Réel et Buzzer ---
void tacheDetection(void* param) {
  unsigned long dernierBip = 0;
  bool etatBuzzer = false;
  bool dernierEtatIR = !SIGNAL_DETECTION; // Au départ, on suppose qu'il n'y a personne
  unsigned long tempsAntiRebond = 0;
  const int DELAI_ANTI_REBOND_MS = 50;

  while (true) {
    bool lectureIR = digitalRead(brocheIR);
    unsigned long maintenant = millis();

    // Gestion de l'anti-rebond du capteur infrarouge
    if (lectureIR != dernierEtatIR) tempsAntiRebond = maintenant;

    if ((maintenant - tempsAntiRebond) > DELAI_ANTI_REBOND_MS) {
      if (lectureIR == SIGNAL_DETECTION) {
        bool nouvelleAlerte = false;
        portENTER_CRITICAL(&mux);
        if (systemeArme && !alarmeActive) {
          alarmeActive = true;
          alerteAEnvoyer = true; // La tâche Telegram enverra le message
          nouvelleAlerte = true;
        }
        portEXIT_CRITICAL(&mux);

        // Affichage hors du verrou : Serial peut attendre, ce qui est interdit à l'intérieur
        if (nouvelleAlerte) Serial.println(">>> INTRUSION DÉTECTÉE <<<");
      }
    }
    dernierEtatIR = lectureIR;

    // Gestion du délai d'armement
    bool vientDeSArmer = false;
    portENTER_CRITICAL(&mux);
    if (armementEnAttente && maintenant >= heureArmementPrevue) {
      systemeArme = true;
      alarmeActive = false;
      armementEnAttente = false;
      vientDeSArmer = true;
    }
    portEXIT_CRITICAL(&mux);
    if (vientDeSArmer) Serial.println("Système ARMÉ.");

    // Gestion du clignotement/sonnerie du buzzer en cas d'alerte
    if (alarmeActive) {
      if (maintenant - dernierBip > 300) {
        etatBuzzer = !etatBuzzer;
        digitalWrite(brocheBuzzer, etatBuzzer ? HIGH : LOW);
        dernierBip = maintenant;
      }
    } else {
      digitalWrite(brocheBuzzer, LOW);
    }

    vTaskDelay(1); // Laisse le processeur respirer
  }
}

// --- Cœur 1 : Connectivité et Notifications ---
void tacheTelegram(void* param) {
  const unsigned long DELAI_RECONNEXION_MS = 15000; // Attente entre deux essais de connexion Wi-Fi
  const unsigned long DELAI_NOUVEL_ENVOI_MS = 5000; // Attente après un envoi raté

  unsigned long derniereVerification = 0;
  unsigned long dernierEssaiWifi = millis();
  unsigned long dernierEchecEnvoi = millis() - DELAI_NOUVEL_ENVOI_MS; // Le premier envoi est immédiat
  bool wifiConnecte = false;
  bool demarrageAnnonce = false;

  while (true) {
    // Connexion Wi-Fi : la détection continue sur le Cœur 0 pendant ce temps
    if (WiFi.status() != WL_CONNECTED) {
      wifiConnecte = false;
      if (millis() - dernierEssaiWifi >= DELAI_RECONNEXION_MS) {
        Serial.println("Wi-Fi absent, nouvel essai de connexion...");
        WiFi.reconnect();
        dernierEssaiWifi = millis();
      }
      vTaskDelay(100);
      continue; // Sans Wi-Fi, inutile d'essayer Telegram
    }
    if (!wifiConnecte) {
      wifiConnecte = true;
      Serial.println("Wi-Fi connecté !");
    }

    unsigned long maintenant = millis();
    bool envoiPossible = (maintenant - dernierEchecEnvoi >= DELAI_NOUVEL_ENVOI_MS);

    // Envoi de l'alerte : un seul message par intrusion, renvoyé s'il échoue
    if (alerteAEnvoyer && envoiPossible) {
      alerteAEnvoyer = false; // Baissé avant l'envoi, pour ne pas effacer une nouvelle alerte
      if (!bot.sendMessage(ID_CHAT_AUTORISE, "🚨 Alerte : Intrusion détectée ! 🚨", "")) {
        alerteAEnvoyer = true; // L'envoi a échoué : on réessaiera
        dernierEchecEnvoi = millis();
      }
    }
    // Message de démarrage, envoyé dès que Telegram répond
    else if (!demarrageAnnonce && envoiPossible) {
      demarrageAnnonce = bot.sendMessage(ID_CHAT_AUTORISE, "🔌 Système en ligne.", "");
      if (demarrageAnnonce) idMessageDemarrage = bot.last_sent_message_id;
      else dernierEchecEnvoi = millis();
    }

    // Vérification des nouveaux messages Telegram toutes les 2 secondes
    if (demarrageAnnonce && maintenant - derniereVerification > 2000) {
      int nbNouveauxMessages = bot.getUpdates(bot.last_message_received + 1);
      while (nbNouveauxMessages) {
        gererNouveauxMessages(nbNouveauxMessages);
        nbNouveauxMessages = bot.getUpdates(bot.last_message_received + 1);
      }
      derniereVerification = maintenant;
    }
    vTaskDelay(10);
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(brocheIR, INPUT);
  pinMode(brocheBuzzer, OUTPUT);
  digitalWrite(brocheBuzzer, LOW);

  // Le système s'arme après le délai, pour laisser le temps de quitter la pièce
  heureArmementPrevue = millis() + DELAI_ARMEMENT_MS;
  armementEnAttente = true;

  // La détection démarre en premier : elle protège même sans Wi-Fi
  xTaskCreatePinnedToCore(tacheDetection, "Detection", 4096, NULL, 2, NULL, 0); // Exécuté sur le Cœur 0

  // Lance la connexion Wi-Fi sans l'attendre : la tâche Telegram s'en occupe
  Serial.println("Connexion au Wi-Fi...");
  WiFi.begin(ssid, mot_de_passe);
  clientSecurise.setInsecure(); // Configuration requise pour l'API Telegram
  xTaskCreatePinnedToCore(tacheTelegram, "Telegram", 8192, NULL, 1, NULL, 1);   // Exécuté sur le Cœur 1
}

void loop() {
  // Le loop principal reste vide, FreeRTOS s'occupe de gérer les tâches
  vTaskDelay(1000);
}