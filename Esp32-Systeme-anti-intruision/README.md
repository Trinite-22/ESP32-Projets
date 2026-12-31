# Système anti-intrusion connecté

![Platform: ESP32](https://img.shields.io/badge/Platform-ESP32-blue?style=for-the-badge&logo=espressif)
![Framework: FreeRTOS](https://img.shields.io/badge/Framework-FreeRTOS-violet?style=for-the-badge)
![API: Telegram](https://img.shields.io/badge/API-Telegram-2CA5E0?style=for-the-badge&logo=telegram)
![Language: C++](https://img.shields.io/badge/Language-C++-green?style=for-the-badge&logo=c%2B%2B)

Une alarme basée sur un ESP32 : quand le capteur détecte quelqu'un, une sirène se déclenche et vous recevez un message sur votre téléphone via Telegram. Vous pouvez aussi activer, désactiver et consulter l'alarme à distance.

Le programme utilise les **deux cœurs** de l'ESP32 : l'un surveille la pièce, l'autre s'occupe d'Internet. Une connexion lente ou coupée n'empêche donc pas la sirène de sonner.

> **Attention :** ce montage est un projet d'apprentissage. Il ne remplace pas une alarme professionnelle.

## Sommaire

- [Fonctionnalités](#fonctionnalités)
- [Choisir son capteur](#choisir-son-capteur)
- [Matériel et câblage](#matériel-et-câblage)
- [Configuration du bot Telegram](#configuration-du-bot-telegram)
- [Installation](#installation)
- [Commandes Telegram](#commandes-telegram)
- [Le code expliqué pas à pas](#le-code-expliqué-pas-à-pas)
- [Personnaliser le projet](#personnaliser-le-projet)
- [En cas de problème](#en-cas-de-problème)
- [Licence](#licence)

---

## Fonctionnalités

- **Surveillance sans Internet :** la détection et la sirène fonctionnent même sans Wi-Fi.
- **Alerte sur le téléphone :** un seul message par intrusion, renvoyé automatiquement si l'envoi échoue.
- **Contrôle à distance :** trois commandes Telegram pour connaître l'état, activer ou désactiver l'alarme.
- **Accès réservé :** le bot n'obéit qu'à votre compte Telegram.
- **Délai de 15 secondes :** au démarrage et à chaque activation, vous avez le temps de quitter la pièce.

---

## Choisir son capteur

Deux types de capteurs conviennent, mais ils fonctionnent à l'inverse l'un de l'autre :

| | Capteur d'obstacle infrarouge (ex : FC-51) | Capteur de mouvement PIR (ex : HC-SR501) |
| :--- | :--- | :--- |
| **Ce qu'il détecte** | Un objet juste devant lui | Le mouvement d'une personne |
| **Portée** | Quelques centimètres à quelques dizaines de centimètres | Plusieurs mètres |
| **Idéal pour** | Une porte, un tiroir, un passage étroit | Une pièce entière |
| **Signal en cas de détection** | `LOW` | `HIGH` |
| **Réglage dans le code** | `SIGNAL_DETECTION = LOW` (déjà réglé) | `SIGNAL_DETECTION = HIGH` |

> **NB :** Si vous utilisez un PIR sans changer ce réglage, la sirène sonnera alors qu'il n'y a personne.

---

## Matériel et câblage

- **1x** ESP32
- **1x** Capteur d'obstacle infrarouge **ou** capteur PIR
- **1x** Buzzer actif
- Une breadboard et des fils de connexion

| Composant | Broche du composant | Broche ESP32 |
| :--- | :--- | :--- |
| **Capteur** | `VCC` | `3.3V` pour un FC-51, `5V` (ou `VIN`) pour un HC-SR501 |
| | `GND` | `GND` |
| | `OUT` | `GPIO 27` |
| **Buzzer actif** | `+` (ou `S`) | `GPIO 26` |
| | `-` | `GND` |

> **NB :** Les broches de l'ESP32 ne supportent pas un signal de 5 V. Alimentez donc le FC-51 en **3,3 V**. Le HC-SR501 a besoin de 5 V pour fonctionner, mais son signal de sortie est de 3,3 V : il ne présente pas de danger pour l'ESP32.

---

## Configuration du bot Telegram

1. **Créez le bot :** dans Telegram, cherchez **@BotFather**, envoyez `/newbot` et suivez les instructions. Son nom d'utilisateur doit finir par `bot` (ex : `MonAlarmeMaison_bot`). Vous recevez un **token** (ex : `123456789:ABCdef...`).
2. **Trouvez votre identifiant :** cherchez **@userinfobot**, envoyez `/start` et notez votre `Id` (ex : `123456789`).
3. **Ouvrez la conversation :** cherchez votre nouveau bot et envoyez-lui `/start`. Sans cette étape, il ne peut pas vous écrire.

> **Attention :** le token est le mot de passe de votre bot. Une personne qui le possède peut lire vos commandes et envoyer des messages à la place du bot. Ne le publiez jamais sur GitHub.

---

## Installation

1. Téléchargez ou clonez ce dépôt, puis ouvrez `Esp32_System_de_Securite_connecte.ino` dans l'**Arduino IDE**. S'il propose de créer un dossier du même nom que le fichier, acceptez.
2. Installez le support des cartes **esp32** (par Espressif Systems) depuis le gestionnaire de cartes.
3. Installez ces bibliothèques depuis le gestionnaire de bibliothèques :
   - `UniversalTelegramBot` par Brian Lough
   - `ArduinoJson` par Benoit Blanchon
4. Remplissez la section **Configuration** au début du code :

   ```cpp
   const char* ssid = "VOTRE_SSID";
   const char* mot_de_passe = "VOTRE_MOT_DE_PASSE";
   const String TOKEN_BOT = "VOTRE_TOKEN_BOT";
   const String ID_CHAT_AUTORISE = "VOTRE_ID_CHAT";
   ```

5. Vérifiez le réglage du capteur, juste en dessous :

   ```cpp
   const int SIGNAL_DETECTION = LOW;
   ```

   Gardez `LOW` pour un capteur d'obstacle, et écrivez `HIGH` pour un PIR.
6. Sélectionnez votre carte ESP32 et son port, puis téléversez.
7. Ouvrez le **moniteur série** à **115200 bauds** : vous devez voir `Connexion au Wi-Fi...`, `Wi-Fi connecté !`, et `Système ARMÉ.` au bout de 15 secondes.

Votre bot vous envoie aussi « 🔌 Système en ligne. ».

> Le code compile avec le support esp32 4.0.0, UniversalTelegramBot 1.3.0 et ArduinoJson 7.4.3.

---

## Commandes Telegram

| Commande | Effet |
| :--- | :--- |
| `Statut` | Indique si le système est armé et si une alarme est en cours. |
| `Activer l'alarme` | Arme le système après 15 secondes, le temps de quitter la pièce. |
| `Désactiver l'alarme` | Coupe la sirène, met le système en veille et annule un armement en attente. |

Bon à savoir :
- **La sirène ne s'arrête pas toute seule**, même si l'intrus est parti. Envoyez `Désactiver l'alarme`, puis `Activer l'alarme` pour surveiller à nouveau.
- **Le système s'arme tout seul au démarrage**, y compris après une coupure de courant.
- **Attendez le message « 🔌 Système en ligne. »** après un démarrage : les commandes envoyées avant sont ignorées.
- **Tapez les commandes exactement comme ici**, avec les majuscules et l'apostrophe droite `'`. Certains téléphones la remplacent par `’`, et le bot ne répond pas : copiez alors la commande depuis ce tableau.

---

## Le code expliqué pas à pas

### Vue d'ensemble

```mermaid
flowchart LR
  A["Capteur"] --> B["Cœur 0 : détection"]
  B --> C["Sirène (buzzer)"]
  B --> D["Cœur 1 : Wi-Fi et Telegram"]
  D <--> E["Votre téléphone"]
```

Un programme Arduino classique fait une chose à la fois. Or, envoyer un message Telegram peut prendre plusieurs secondes : pendant ce temps, quelqu'un pourrait passer sans être vu.

L'ESP32 possède deux cœurs, c'est-à-dire deux processeurs qui travaillent en même temps. Avec **FreeRTOS**, le petit système intégré à l'ESP32, on donne une **tâche** à chacun :

| Tâche | Cœur | Rôle |
| :--- | :--- | :--- |
| `tacheDetection` | 0 | Lire le capteur et faire sonner la sirène |
| `tacheTelegram` | 1 | Gérer le Wi-Fi, envoyer l'alerte et lire vos commandes |

### 1. Les réglages

```cpp
const int SIGNAL_DETECTION = LOW;
const unsigned long DELAI_ARMEMENT_MS = 15000;
```

* `SIGNAL_DETECTION` indique au programme quel signal signifie « il y a quelqu'un ». Tout le reste du code s'y adapte : c'est la seule ligne à changer quand vous changez de capteur.
* `DELAI_ARMEMENT_MS` est le temps pour quitter la pièce, en millisecondes : 15000 ms = 15 secondes.

### 2. Les variables partagées

Les deux tâches communiquent grâce à des variables qu'elles peuvent lire et modifier toutes les deux :

```cpp
volatile bool systemeArme = false;
volatile bool alarmeActive = false;
volatile bool alerteAEnvoyer = false;
volatile bool armementEnAttente = false;
volatile unsigned long heureArmementPrevue = 0;
portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
```

| Variable | Question à laquelle elle répond |
| :--- | :--- |
| `systemeArme` | Le système surveille-t-il ? |
| `alarmeActive` | La sirène doit-elle sonner ? |
| `alerteAEnvoyer` | Reste-t-il un message d'alerte à envoyer ? |
| `armementEnAttente` | Le délai de 15 secondes est-il en cours ? |
| `heureArmementPrevue` | À quel moment faut-il armer le système ? |

* **`volatile`** prévient le compilateur que la variable peut changer à tout moment, à cause de l'autre tâche. Le programme la relit donc à chaque fois.
* **`mux`** est un verrou. Quand une tâche modifie plusieurs variables d'un coup, elle ferme le verrou avec `portENTER_CRITICAL(&mux)`, puis le rouvre avec `portEXIT_CRITICAL(&mux)`. L'autre tâche attend quelques instants et ne voit jamais un état à moitié modifié.

### 3. La détection (cœur 0)

Cette tâche tourne sans arrêt, environ 1000 fois par seconde.

**L'anti-rebond**

```cpp
if (lectureIR != dernierEtatIR) tempsAntiRebond = maintenant;

if ((maintenant - tempsAntiRebond) > DELAI_ANTI_REBOND_MS) {
```

À chaque changement du capteur, on remet un chrono à zéro. On ne tient compte du signal que s'il est resté stable plus de 50 millisecondes. Un simple parasite ne déclenche donc pas la sirène.

**Le déclenchement**

```cpp
portENTER_CRITICAL(&mux);
if (systemeArme && !alarmeActive) {
  alarmeActive = true;
  alerteAEnvoyer = true;
  nouvelleAlerte = true;
}
portEXIT_CRITICAL(&mux);

if (nouvelleAlerte) Serial.println(">>> INTRUSION DÉTECTÉE <<<");
```

* Si le système est armé (`systemeArme`) **et** que l'alarme ne sonne pas déjà (`!alarmeActive`), on déclenche l'alarme.
* `alerteAEnvoyer = true` fonctionne comme un drapeau levé : « il y a un message à envoyer ». C'est l'autre cœur qui s'en charge, pour ne pas ralentir la détection.
* `Serial.println` est placé **après** la réouverture du verrou. Entre les deux lignes `portENTER_CRITICAL` et `portEXIT_CRITICAL`, il faut faire très vite et ne jamais rien attendre, sinon l'ESP32 peut se bloquer ou redémarrer.

**L'armement différé**

```cpp
if (armementEnAttente && maintenant >= heureArmementPrevue) {
  systemeArme = true;
  alarmeActive = false;
  armementEnAttente = false;
```

Un `delay(15000)` bloquerait la tâche pendant 15 secondes. À la place, on note l'heure prévue, et on regarde à chaque tour si elle est arrivée. C'est comme surveiller l'horloge au lieu de s'endormir.

**La sirène**

```cpp
if (maintenant - dernierBip > 300) {
  etatBuzzer = !etatBuzzer;
  digitalWrite(brocheBuzzer, etatBuzzer ? HIGH : LOW);
  dernierBip = maintenant;
}
```

Toutes les 300 millisecondes, `!etatBuzzer` inverse l'état du buzzer : allumé, éteint, allumé... C'est ce qui donne le « bip bip ».

**La pause**

```cpp
vTaskDelay(1);
```

Cette pause de 1 milliseconde laisse l'ESP32 faire ses autres travaux. Sans elle, une sécurité interne, le « chien de garde », ferait redémarrer la carte.

### 4. Le Wi-Fi et Telegram (cœur 1)

**La connexion Wi-Fi**

```cpp
if (WiFi.status() != WL_CONNECTED) {
```

Sans Wi-Fi, la tâche relance la connexion toutes les 15 secondes, puis `continue` la fait revenir au début de la boucle. Pendant ce temps, le cœur 0 continue de surveiller.

**L'envoi de l'alerte**

```cpp
if (alerteAEnvoyer && envoiPossible) {
  alerteAEnvoyer = false;
  if (!bot.sendMessage(ID_CHAT_AUTORISE, "🚨 Alerte : Intrusion détectée ! 🚨", "")) {
    alerteAEnvoyer = true;
    dernierEchecEnvoi = millis();
  }
}
```

* On baisse le drapeau, puis on envoie le message. Vous recevez ainsi **un seul message par intrusion**, et non des centaines.
* `sendMessage` répond `true` si le message est parti et `false` sinon. En cas d'échec, on relève le drapeau et on réessaie 5 secondes plus tard.
* Si la réponse de Telegram se perd en route, vous pouvez recevoir l'alerte deux fois. C'est voulu : mieux vaut un doublon qu'une alerte perdue.

**La lecture de vos messages**

```cpp
if (demarrageAnnonce && maintenant - derniereVerification > 2000) {
  int nbNouveauxMessages = bot.getUpdates(bot.last_message_received + 1);
```

Toutes les 2 secondes, l'ESP32 demande à Telegram s'il y a du nouveau. `last_message_received + 1` signifie « seulement les messages que je n'ai pas encore lus ».

### 5. Les commandes

La fonction `gererNouveauxMessages` lit les messages un par un.

**Le filtre de sécurité**

```cpp
if (chat_id != ID_CHAT_AUTORISE) {
  bot.sendMessage(chat_id, "⛔ Accès refusé.", "");
  continue;
}
```

Si le message ne vient pas de vous, le bot répond « Accès refusé » et `continue` passe directement au message suivant. Un inconnu ne peut donc pas désactiver votre alarme.

**Le filtre des anciennes commandes**

```cpp
if (bot.messages[i].message_id < idMessageDemarrage) {
  Serial.println("Ancienne commande ignorée.");
  continue;
}
```

Telegram garde les messages envoyés pendant que l'ESP32 était éteint, puis les lui donne tous au démarrage. Sans ce filtre, un vieux `Désactiver l'alarme` mettrait le système en veille à son retour, sans que vous le sachiez.

Telegram numérote les messages dans l'ordre. On retient donc le numéro du message « Système en ligne », et on ignore tous ceux qui ont un numéro plus petit.

**Un exemple de commande**

```cpp
else if (texte == "Désactiver l'alarme") {
  portENTER_CRITICAL(&mux);
  alarmeActive = false;
  systemeArme = false;
  alerteAEnvoyer = false;
  armementEnAttente = false;
  portEXIT_CRITICAL(&mux);
```

Les quatre variables changent ensemble, à l'abri du verrou : la sirène s'arrête, le système passe en veille, et l'alerte ou l'armement en attente sont annulés.

### 6. Le démarrage : `setup()` et `loop()`

```cpp
heureArmementPrevue = millis() + DELAI_ARMEMENT_MS;
armementEnAttente = true;
```

Au démarrage, on lance le délai de 15 secondes : vous pouvez brancher la carte et sortir sans déclencher la sirène.

```cpp
xTaskCreatePinnedToCore(tacheDetection, "Detection", 4096, NULL, 2, NULL, 0);
xTaskCreatePinnedToCore(tacheTelegram, "Telegram", 8192, NULL, 1, NULL, 1);
```

Chaque ligne lance une tâche. Voici ce que signifient les valeurs de la première :

| Valeur | Signification |
| :--- | :--- |
| `tacheDetection` | La fonction à exécuter |
| `"Detection"` | Un nom, utile pour chercher une erreur |
| `4096` | La mémoire réservée à la tâche, en octets |
| `NULL` | Aucune donnée à transmettre à la tâche |
| `2` | La priorité : plus elle est grande, plus la tâche est prioritaire sur son cœur |
| `NULL` | Pas besoin de garder une référence vers la tâche |
| `0` | Le cœur utilisé |

* La détection est lancée **avant** la connexion Wi-Fi : le système s'arme donc même si votre box est éteinte.
* `clientSecurise.setInsecure()` garde la connexion chiffrée, mais sans vérifier que le serveur est bien celui de Telegram. C'est plus simple pour un projet d'apprentissage, mais moins sûr.
* `loop()` ne fait presque rien, car les deux tâches s'occupent de tout.

### Résumé : que se passe-t-il lors d'une intrusion ?

1. Le capteur change d'état et le reste plus de 50 ms.
2. Le cœur 0 active la sirène et lève le drapeau `alerteAEnvoyer`.
3. Le cœur 1 voit le drapeau et vous envoie le message.
4. Vous répondez `Désactiver l'alarme` : la sirène s'arrête et le système passe en veille.

---

## Personnaliser le projet

| Pour changer... | Modifiez... | Valeur actuelle |
| :--- | :--- | :--- |
| Le type de capteur | `SIGNAL_DETECTION` | `LOW` (capteur d'obstacle) |
| Le temps pour quitter la pièce | `DELAI_ARMEMENT_MS` | `15000` (15 s) |
| La broche du capteur | `brocheIR` | `27` |
| La broche du buzzer | `brocheBuzzer` | `26` |
| La durée minimale du signal | `DELAI_ANTI_REBOND_MS` | `50` ms |
| La vitesse des bips | `300` dans `maintenant - dernierBip > 300` | 300 ms |

---

## En cas de problème

| Problème | Solution |
| :--- | :--- |
| La sirène sonne alors qu'il n'y a personne | Vérifiez `SIGNAL_DETECTION` : `LOW` pour un capteur d'obstacle, `HIGH` pour un PIR. |
| Avec un PIR, la sirène sonne peu après le démarrage | Ce capteur met jusqu'à une minute à se stabiliser. Augmentez `DELAI_ARMEMENT_MS`, par exemple à `60000`. |
| Avec un PIR, la sirène sonne juste après votre départ | Le PIR garde son signal quelques instants après un mouvement. Réduisez cette durée avec son potentiomètre de temps, ou augmentez `DELAI_ARMEMENT_MS`. |
| Le capteur d'obstacle ne voit rien, ou se déclenche tout le temps | Réglez sa distance avec le petit potentiomètre, et évitez le soleil direct. |
| `Wi-Fi absent` s'affiche dans le moniteur série | Vérifiez le nom et le mot de passe du réseau. La plupart des ESP32 ne captent que le Wi-Fi **2,4 GHz**. |
| Le Wi-Fi fonctionne, mais aucun message n'arrive | Vérifiez le token et l'identifiant, et envoyez `/start` à votre bot. |
| Le bot ne réagit pas à une commande | Vérifiez les majuscules et l'apostrophe droite `'`. |

---

## Licence

Ce projet est distribué sous [licence MIT](LICENSE). Vous êtes libre de le cloner, de l'adapter et de l'améliorer !
