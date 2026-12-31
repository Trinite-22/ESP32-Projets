#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <UniversalTelegramBot.h>
#include <ArduinoJson.h>

// =========================================================================
// 1. CONFIGURATION
// =========================================================================
const char* ssid = "Votre_SSID_Wifi";
const char* mot_de_passe = "Votre_mot_de_passe_Wifi";

// Remplacez ceci par le Token donné par @BotFather sur Telegram
const String TOKEN_BOT = "Votre_token_bot";

// Ajoutez votre ID de Chat ici (gardez les guillemets)
const String ID_CHAT_AUTORISE = "Votre_ID_chat";

// =========================================================================
// 2. MATÉRIEL
// =========================================================================
const int brocheIR     = 27;
const int brocheBuzzer = 26;

// =========================================================================
// 3. ÉTAT PARTAGÉ ENTRE LES DEUX CŒURS (volatile + Mutex)
// =========================================================================
volatile bool systemeArme      = true;
volatile bool alarmeActive     = false;
volatile bool alerteAEnvoyer   = false; // Levé par la détection, baissé par Telegram une fois le message parti
volatile bool armementEnAttente = false;
volatile unsigned long heureArmementPrevue = 0;
portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED; // Verrou pour l'accès simultané (concurrence)

// =========================================================================
// 4. COMMUNICATION
// =========================================================================
WiFiClientSecure clientSecurise;
UniversalTelegramBot bot(TOKEN_BOT, clientSecurise);
int idMessageDemarrage = 0; // Numéro du message de démarrage : les messages plus anciens sont ignorés

// =========================================================================
// 5. GESTIONNAIRE DE MESSAGES TELEGRAM
// =========================================================================
void gererNouveauxMessages(int nbNouveauxMessages) {
  for (int i = 0; i < nbNouveauxMessages; i++) {
    String chat_id = bot.messages[i].chat_id;
    String texte   = bot.messages[i].text;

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
      statut += systemeArme  ? "🛡️ SYSTÈME ARMÉ\n"    : "💤 SYSTÈME EN MODE VEILLE\n";
      statut += alarmeActive ? "🚨 ALARME EN COURS !\n" : "✅ PAS DE FLAMME.\n";
      bot.sendMessage(chat_id, statut, "");
    }

    else if (texte == "Désactiver l'alarme") {
      portENTER_CRITICAL(&mux);
        alarmeActive      = false;
        systemeArme       = false;
        alerteAEnvoyer    = false;
        armementEnAttente = false; // Annule aussi un armement en cours (délai de 15s)
      portEXIT_CRITICAL(&mux);
      digitalWrite(brocheBuzzer, LOW);
      bot.sendMessage(chat_id, "🔥 Alarme désactivée. Système en mode veille.", "");
    }

    else if (texte == "Activer l'alarme") {
      // Envoie le message AVANT d'armer, sans utiliser de delay() bloquant
      bot.sendMessage(chat_id, "🛡️ Activation dans 15s.......", "");
      
      // Minuterie non bloquante : enregistre l'heure d'armement future
      // Le cœur de détection vérifiera cette valeur
      portENTER_CRITICAL(&mux);
        heureArmementPrevue = millis() + 15000;
        armementEnAttente   = true;
      portEXIT_CRITICAL(&mux);
    }
  }
}

// =========================================================================
// 6. TÂCHE DU CŒUR 0 — Détection IR + Buzzer (Temps réel)
// =========================================================================
void tacheDetection(void* param) {
  unsigned long dernierBip      = 0;
  bool          etatBuzzer      = false;
  bool          dernierEtatIR   = HIGH;  // Pour l'anti-rebond
  unsigned long tempsAntiRebond = 0;
  const int     DELAI_ANTI_REBOND_MS = 50; // Ignore les transitions < 50ms

  while (true) {
    bool lectureIR = digitalRead(brocheIR);
    unsigned long maintenant = millis();

    // --- Anti-rebond du capteur IR ---
    if (lectureIR != dernierEtatIR) {
      tempsAntiRebond = maintenant; // Réinitialise le chrono à chaque changement
    }
    if ((maintenant - tempsAntiRebond) > DELAI_ANTI_REBOND_MS) {
      // Signal stable pendant DELAI_ANTI_REBOND_MS -> on le traite
      if (lectureIR == LOW) {  // Obstacle / Flamme détecté(e)
        bool nouvelleAlerte = false;
        portENTER_CRITICAL(&mux);
          if (systemeArme && !alarmeActive) {
            alarmeActive   = true;
            alerteAEnvoyer = true; // On lève juste le drapeau (flag), la tâche Telegram enverra le message
            nouvelleAlerte = true;
          }
        portEXIT_CRITICAL(&mux);

        // Note : pas de sendMessage ici, l'envoi peut durer plusieurs secondes et bloquerait la détection
        if (nouvelleAlerte) Serial.println(">>> FLAMME DÉTECTÉE <<<");
      }
    }
    dernierEtatIR = lectureIR;

    // --- Armement Différé (Remplace delay(15000)) ---
    bool vientDeSArmer = false;
    portENTER_CRITICAL(&mux);
      if (armementEnAttente && maintenant >= heureArmementPrevue) {
        systemeArme        = true;
        alarmeActive       = false;
        armementEnAttente  = false;
        vientDeSArmer      = true;
      }
    portEXIT_CRITICAL(&mux);
    if (vientDeSArmer) Serial.println("Système ARMÉ.");

    // --- Buzzer Non-bloquant ---
    portENTER_CRITICAL(&mux);
    bool statutAlarmeActuel = alarmeActive;
    portEXIT_CRITICAL(&mux);

    if (statutAlarmeActuel) {
      if (maintenant - dernierBip > 300) {
        etatBuzzer = !etatBuzzer;
        digitalWrite(brocheBuzzer, etatBuzzer ? HIGH : LOW);
        dernierBip = maintenant;
      }
    } else {
      // S'assure que le buzzer est ÉTEINT si l'alarme est arrêtée
      if (etatBuzzer) {
        etatBuzzer = false;
        digitalWrite(brocheBuzzer, LOW);
      }
    }

    vTaskDelay(1); // Cède 1ms au planificateur FreeRTOS (évite le déclenchement du chien de garde / watchdog)
  }
}

// =========================================================================
// 7. TÂCHE DU CŒUR 1 — Wi-Fi + Telegram + Notification d'Alarme
// =========================================================================
void tacheTelegram(void* param) {
  const unsigned long DELAI_RECONNEXION_MS  = 15000; // Attente entre deux essais de connexion Wi-Fi
  const unsigned long DELAI_NOUVEL_ENVOI_MS = 5000;  // Attente après un envoi raté

  unsigned long derniereVerification = 0;
  unsigned long dernierEssaiWifi     = millis();
  unsigned long dernierEchecEnvoi    = millis() - DELAI_NOUVEL_ENVOI_MS; // Le premier envoi est immédiat
  bool          wifiConnecte         = false; // Pour afficher l'état une seule fois
  bool          demarrageAnnonce     = false;
  bool          confirmArmementEnvoyee = false;

  while (true) {
    // --- Connexion Wi-Fi (la détection continue sur le Cœur 0 pendant ce temps) ---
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

    // --- Notification d'Alarme (un seul message par alerte, renvoyé s'il échoue) ---
    if (alerteAEnvoyer && envoiPossible) {
      alerteAEnvoyer = false; // Baissé avant l'envoi, pour ne pas effacer une nouvelle alerte
      if (!bot.sendMessage(ID_CHAT_AUTORISE, "🚨 Alerte : Flamme détectée par le capteur ! 🚨", "")) {
        alerteAEnvoyer    = true; // L'envoi a échoué : on réessaiera
        dernierEchecEnvoi = millis();
      }
    }

    // --- Message de démarrage (envoyé dès que Telegram répond) ---
    else if (!demarrageAnnonce && envoiPossible) {
      demarrageAnnonce = bot.sendMessage(ID_CHAT_AUTORISE, "🔌 Système en ligne et Armé.", "");
      if (demarrageAnnonce) idMessageDemarrage = bot.last_sent_message_id;
      else dernierEchecEnvoi = millis();
    }

    // --- Notification de Confirmation d'Armement ---
    if (!armementEnAttente && confirmArmementEnvoyee == false && systemeArme) {
      // Logique pour une confirmation unique après l'armement
    }

    // --- Interrogation de Telegram (Toutes les 2s, moins agressif) ---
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

// =========================================================================
// 8. INITIALISATION (SETUP)
// =========================================================================
void setup() {
  Serial.begin(115200);
  pinMode(brocheIR, INPUT);
  pinMode(brocheBuzzer, OUTPUT);
  digitalWrite(brocheBuzzer, LOW);

  // La détection démarre en premier : elle protège même sans Wi-Fi
  xTaskCreatePinnedToCore(tacheDetection, "Detection", 4096, NULL, 2, NULL, 0); // Cœur 0, Priorité 2

  // Lance la connexion Wi-Fi sans l'attendre : la tâche Telegram s'en occupe
  Serial.println("Connexion au Wi-Fi...");
  WiFi.begin(ssid, mot_de_passe);
  clientSecurise.setInsecure();
  xTaskCreatePinnedToCore(tacheTelegram,  "Telegram",  8192, NULL, 1, NULL, 1); // Cœur 1, Priorité 1
}

// =========================================================================
// 9. BOUCLE (Vide — Les tâches FreeRTOS gèrent tout)
// =========================================================================
void loop() {
  vTaskDelay(1000);
}