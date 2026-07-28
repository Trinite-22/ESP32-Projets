# ESP32: Système d'Arrosage Connecté 

![Platform: ESP32](https://img.shields.io/badge/Platform-ESP32-blue?style=for-the-badge&logo=espressif)
![API: Telegram](https://img.shields.io/badge/API-Telegram-2CA5E0?style=for-the-badge&logo=telegram)
![Language: C++](https://img.shields.io/badge/Language-C++-green?style=for-the-badge&logo=c%2B%2B)
![Status: Stable](https://img.shields.io/badge/Status-Stable-brightgreen?style=for-the-badge)

Ce projet transforme un microcontrôleur ESP32 en un assistant d'arrosage intelligent nommé **Jarvis**. Connecté à l'API Telegram via une liaison Wi-Fi sécurisée, le système permet de déclencher une pompe ou une électrovanne à distance. 

L'avantage principal de ce projet réside dans le fait que l'Esp32 fonction en STA mode donc il se connecte à internete ce qui fait que tant que le système est connecté à internete, peut importe votre position dans le monde, vous pouvez lancer un arrosage.

## Fonctionnalités

- **Interface Interactive "Jarvis" :** Répond de manière personnalisée aux commandes de l'utilisateur.
- **Arrosage Temporisé Non Bloquant :** Utilisation de la fonction native `millis()` pour gérer un cycle d'arrosage de 5 secondes sans jamais geler le microcontrôleur.
- **Filtre de Sécurité Avancé :** Seul l'administrateur possédant l'identifiant unique (`CHAT_ID_AUTORISE`) peut interagir avec le système. Les tentatives extérieures sont immédiatement bloquées et logguées sur le port série.
- **Protection Anti-Spam :** Empêche le lancement d'un second cycle d'arrosage si un est déjà en cours d'exécution.

---

## Configuration Matérielle

| Composant | Broche ESP32 (GPIO) | Mode | État par Défaut | Description |
| :--- | :--- | :--- | :--- | :--- |
| **Module Relais** | `GPIO 26` | Sortie (`OUTPUT`) | `HIGH` (Éteint) | Commande la pompe à eau ou l'électrovanne. |

---

## Configuration du Bot Telegram

Pour l'initialisation du système, vous devez générer des identifiants uniques auprès des services de Telegram :

### Étape 1 : Créer le Bot (Obtenir le `BOT_TOKEN`)
1. Ouvrez Telegram et lancez une discussion avec le compte officiel **@BotFather**.
2. Envoyez la commande `/newbot` et suivez les instructions pas à pas.
3. Copiez le **Token d'accès API** fourni à la fin du processus (ex: `123456789:ABCdefGhIJKlmNo...`).
4. Collez cette valeur dans le code au niveau de la variable `BOT_TOKEN`.

### Étape 2 : Récupérer votre identifiant (Obtenir le `CHAT_ID_AUTORISE`)
1. Sur Telegram, ouvrez une discussion avec le bot **@userinfobot** (ou **@RawDataBot**) et cliquez sur *Démarrer*.
2. Notez la suite de chiffres affichée sous la ligne `Id:`.
3. Collez cet identifiant dans votre code au niveau de la variable `CHAT_ID_AUTORISE`.
4. **Important :** Cherchez ensuite votre propre bot créé à l'étape 1 et envoyez-lui le message `/start` pour lui donner l'autorisation de vous écrire.

---

## Explication du Code (Lignes Essentielles)
Voici l'explication détaillée, bloc par bloc et ligne par ligne, de votre code.

### Bloc 1 : Configuration du réseau et du Bot

```cpp
const char* ssid = "";
const char* password = "";

const String BOT_TOKEN = "";
const String CHAT_ID_AUTORISE = "";

```

**Explication :**

* Ce bloc sert à stocker vos "clés d'accès". On utilise le mot-clé `const` (constante) car ces informations ne changeront jamais pendant l'exécution du programme.
* `ssid` et `password` : Ce sont le nom et le mot de passe de votre box Wi-Fi. Le format `const char*` est très utilisé en C++ pour stocker du texte léger.
* `BOT_TOKEN` : C'est le mot de passe de votre bot Telegram (obtenu via BotFather).
* `CHAT_ID_AUTORISE` : C'est votre "identifiant" sur Telegram. Il empêche n'importe qui de contrôler votre système d'arrosage.

---

### Bloc 2 : Configuration du matériel (Broches / GPIO)

```cpp
const int brocheRelais = 26;

```

**Explication :**

* Cette ligne indique au microcontrôleur (l'ESP32) sur quelle broche (pin) physique le relais est branché. Ici, c'est la broche **GPIO 26**.
* Si vous changez le fil de place physiquement, c'est le seul numéro que vous aurez à modifier dans tout le code.

---

### Bloc 3 : Objets de communication et Variables globales

```cpp
WiFiClientSecure clientSecurise;
UniversalTelegramBot bot(BOT_TOKEN, clientSecurise);

unsigned long derniereVerification = 0;
const int delaiVerification = 1000;

bool arrosageEnCours = false;
unsigned long tempsDebutArrosage = 0;
const unsigned long dureeArrosage = 5000; 

```

**Explication :**

* **Les objets de communication :** `clientSecurise` prépare une connexion internet cryptée (HTTPS), ce qui est obligatoire pour parler aux serveurs de Telegram. `bot` est l'outil qui va utiliser cette connexion sécurisée avec votre `BOT_TOKEN`.
* **Le chronomètre des messages :** `delaiVerification` (1000 ms) et `derniereVerification` vont servir à demander à Telegram "As-tu des nouveaux messages ?" toutes les secondes, sans bloquer la carte. (On utilise `unsigned long` car la fonction `millis()` retourne un très grand nombre).
* **Le gestionnaire d'arrosage :**
* `arrosageEnCours` : Une variable booléenne (Vrai ou Faux) qui sert de "mémoire". Elle dit au programme si l'eau coule en ce moment ou non.
* `tempsDebutArrosage` : Gardera en mémoire le moment exact (en millisecondes) où le relais a été allumé.
* `dureeArrosage` : Le temps que doit durer l'arrosage (5000 ms = 5 secondes).



---

### Bloc 4 : Fonction pour traiter les messages reçus

```cpp
void traiterNouveauxMessages(int nombreDeMessages) {
  for (int i = 0; i < nombreDeMessages; i++) {
    // ... (Extraction des données du message : ID, Texte, Nom) ...

```

**Explication :**

* Dès qu'un ou plusieurs messages arrivent, on fait une boucle `for` pour les lire un par un. On extrait l'ID de la personne (`chat_id`) et ce qu'elle a écrit (`texteRecu`).

```cpp
    // --- LE FILTRE DE SÉCURITÉ ---
    if (chat_id != CHAT_ID_AUTORISE) {
      bot.sendMessage(chat_id, "⛔ Accès refusé...", "");
      continue;
    }

```

* **La sécurité :** C'est l'étape la plus importante. Si l'ID de la personne qui parle au bot est différent (`!=`) de votre ID autorisé, le bot envoie "Accès refusé" et utilise `continue` pour ignorer le reste du code et passer au message suivant.

```cpp
    // --- GESTION DES COMMANDES ---
    if (texteRecu == "Lance l'arrosage") {
      if (!arrosageEnCours) {
        bot.sendMessage(chat_id, "Arrosage lancé 💧...", "");
        digitalWrite(brocheRelais, LOW);
        arrosageEnCours = true;
        tempsDebutArrosage = millis();
      } else {
        bot.sendMessage(chat_id, "L'arrosage est déjà en cours ! ⏳", "");
      }
    }

```

* **L'action :** Si on reçoit "Lance l'arrosage", le code vérifie d'abord que `!arrosageEnCours` (le `!` veut dire "NON", donc "Si l'arrosage n'est PAS en cours").
* Si c'est bon, on confirme sur Telegram, on allume le relais avec `LOW` (sur beaucoup de modules relais, `LOW` = Allumé et `HIGH` = Éteint), on passe la mémoire d'arrosage sur `true` (Vrai) et on déclenche le chronomètre interne (`millis()`).

---

### Bloc 5 : Initialisation (`setup()`)

```cpp
void setup() {
  Serial.begin(115200);

  pinMode(brocheRelais, OUTPUT);
  digitalWrite(brocheRelais, HIGH);

  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
  }
  
  clientSecurise.setInsecure();
}

```

**Explication :**
Cette partie s'exécute **une seule fois** quand l'ESP32 s'allume.

* `Serial.begin(115200);` : Ouvre le canal de discussion avec l'ordinateur pour voir les bugs (Moniteur Série).
* `pinMode` / `digitalWrite` : On configure la broche 26 comme une sortie de courant (`OUTPUT`) et on force son état à `HIGH` (Éteint) pour éviter que l'arrosage ne s'allume tout seul au démarrage.
* `WiFi.begin` / `while` : Le programme tente de se connecter au Wi-Fi. Tant qu'il n'y arrive pas, il attend (`delay(500)`) en boucle.
* `clientSecurise.setInsecure();` : C'est une astuce technique. Elle dit à la carte de ne pas vérifier la date d'expiration des certificats de sécurité de Telegram, ce qui allège le travail du petit processeur de l'ESP32.

---

### Bloc 6 : Boucle principale (`loop()`)

La fonction `loop()` tourne à l'infini, des milliers de fois par seconde. Elle fait deux choses en parallèle.

**Tâche 1 : Vérifier Telegram (sans bloquer)**

```cpp
  if (millis() - derniereVerification > delaiVerification) {
    int nombreDeMessages = bot.getUpdates(bot.last_message_received + 1);
    // ... traitement s'il y a un message ...
    derniereVerification = millis();
  }

```

* On soustrait le temps actuel (`millis()`) au moment de la dernière vérification. Si le résultat est supérieur à 1000 millisecondes, alors on interroge Telegram. Ensuite, on remet le chronomètre à zéro. C'est infiniment mieux qu'un `delay(1000)` qui paralyserait la carte.

**Tâche 2 : Arrêter l'arrosage automatiquement**

```cpp
  if (arrosageEnCours && (millis() - tempsDebutArrosage >= dureeArrosage)) {
    digitalWrite(brocheRelais, HIGH);  // On coupe l'eau
    bot.sendMessage(CHAT_ID_AUTORISE, "Arrosage terminé ✅!", "");
    arrosageEnCours = false;
  }

```

* Le système vérifie deux conditions en même temps (le `&&` veut dire "ET") : "Est-ce qu'on est en train d'arroser ?" ET "Est-ce que le temps actuel moins le temps de départ est supérieur ou égal à 5 secondes ?".
* Si oui : Il coupe le relais (`HIGH`), prévient le patron sur Telegram, et remet la variable `arrosageEnCours` à `false` pour que vous puissiez relancer un arrosage plus tard.



## Commandes Utilisateur

Envoyez les mots-clés suivants depuis votre application Telegram :

* `Jarvis` : Permet de tester la liaison et de recevoir un message de bienvenue de votre assistant.
* `Lance l'arrosage` : Déclenche le cycle d'arrosage automatique de 5 secondes.

---
