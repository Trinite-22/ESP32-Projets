# Système d'arrosage connecté

![Platform: ESP32](https://img.shields.io/badge/Platform-ESP32-blue?style=for-the-badge&logo=espressif)
![Framework: FreeRTOS](https://img.shields.io/badge/Framework-FreeRTOS-violet?style=for-the-badge)
![API: Telegram](https://img.shields.io/badge/API-Telegram-2CA5E0?style=for-the-badge&logo=telegram)
![Language: C++](https://img.shields.io/badge/Language-C++-green?style=for-the-badge&logo=c%2B%2B)

Ce projet transforme un ESP32 en assistant d'arrosage nommé **Jarvis**. Vous lui envoyez un message sur Telegram, et il met une pompe en marche pendant 5 secondes. Tant que l'ESP32 est connecté à Internet, vous pouvez arroser vos plantes depuis n'importe où.

Le programme utilise les **deux cœurs** de l'ESP32 : l'un surveille la pompe, l'autre s'occupe d'Internet. L'eau s'arrête donc à l'heure, même si la connexion est coupée pendant l'arrosage.

## Sommaire

- [Fonctionnalités](#fonctionnalités)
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

- **Arrosage à distance :** une commande Telegram lance la pompe pendant 5 secondes.
- **Arrêt automatique :** une tâche séparée coupe la pompe à l'heure, même sans Internet.
- **Arrêt à la demande :** une commande coupe l'eau avant la fin.
- **Accès réservé :** le bot n'obéit qu'à votre compte Telegram.
- **Pas d'arrosage surprise :** une commande envoyée pendant que l'ESP32 était éteint est ignorée.

---

## Matériel et câblage

- **1x** ESP32
- **1x** Module relais 1 canal, qui s'active avec un signal `LOW`
- **1x** Petite pompe à eau basse tension (5 V ou 12 V)
- **1x** Alimentation séparée pour la pompe, de la même tension qu'elle
- Un tuyau, un réservoir et des fils de connexion

### 1. Le relais et l'ESP32

| Module relais | ESP32 |
| :--- | :--- |
| `VCC` | `5V` (ou `VIN`) |
| `GND` | `GND` |
| `IN` | `GPIO 26` |

### 2. La pompe et son alimentation

| De | Vers |
| :--- | :--- |
| `+` de l'alimentation | Borne `COM` du relais |
| Borne `NO` du relais | `+` de la pompe |
| `-` de la pompe | `-` de l'alimentation |

Le relais fonctionne comme un interrupteur : il laisse passer le courant vers la pompe, ou le coupe. `NO` signifie « normalement ouvert » : la pompe reste donc éteinte quand l'ESP32 n'est pas alimenté.

> **Attention :**
> - **N'alimentez pas la pompe avec l'ESP32.** Au démarrage, elle demande beaucoup de courant et peut faire redémarrer la carte.
> - **N'utilisez pas le 230 V.** Ce montage est prévu pour une petite pompe basse tension.
> - **Gardez l'électronique loin de l'eau**, plus haut que le réservoir si possible.

---

## Configuration du bot Telegram

1. **Créez le bot :** dans Telegram, cherchez **@BotFather**, envoyez `/newbot` et suivez les instructions. Il vous donne un **token** (ex : `123456789:ABCdef...`).
2. **Trouvez votre identifiant :** cherchez **@userinfobot**, envoyez `/start` et notez votre `Id`.
3. **Ouvrez la conversation :** cherchez votre nouveau bot et envoyez-lui `/start`. Sans cette étape, il ne peut pas vous écrire.

> **Attention :** le token est le mot de passe de votre bot. Ne le publiez jamais sur GitHub.

---

## Installation

1. Téléchargez ou clonez ce dépôt, puis ouvrez `Esp32_Systeme_d_arrosage.ino` dans l'**Arduino IDE**. S'il propose de créer un dossier du même nom que le fichier, acceptez.
2. Installez le support des cartes **esp32** (par Espressif Systems) depuis le gestionnaire de cartes.
3. Installez ces bibliothèques depuis le gestionnaire de bibliothèques :
   - `UniversalTelegramBot` par Brian Lough
   - `ArduinoJson` par Benoit Blanchon
4. Remplissez la section **Configuration** au début du code, entre les guillemets :

   ```cpp
   const char* ssid = "";
   const char* password = "";

   const String BOT_TOKEN = "";
   const String CHAT_ID_AUTORISE = "";
   ```

5. Sélectionnez votre carte ESP32 et son port, puis téléversez.
6. Ouvrez le **moniteur série** à **115200 bauds** : vous devez voir `Connexion au Wi-Fi...`, puis `Wi-Fi connecté !`.

Votre bot vous envoie ensuite « 🌱 Jarvis est en ligne. ».

> **Conseil :** faites le premier essai sans eau, en écoutant le « clic » du relais au début et à la fin.

> Le code compile avec le support esp32 4.0.0, UniversalTelegramBot 1.3.0 et ArduinoJson 7.4.3.

---

## Commandes Telegram

| Commande | Effet |
| :--- | :--- |
| `Jarvis` | Vérifie que l'assistant répond. |
| `Lance l'arrosage` | Met la pompe en marche pendant 5 secondes. |
| `Arrête l'arrosage` | Coupe l'eau avant la fin. |

Bon à savoir :
- **Attendez le message « 🌱 Jarvis est en ligne. »** après un démarrage : les commandes envoyées avant sont ignorées.
- **L'arrêt n'est pas instantané :** l'ESP32 lit vos messages environ une fois par seconde, et il lui faut Internet pour les recevoir. L'arrêt automatique, lui, fonctionne toujours.
- **Tapez les commandes exactement comme ici**, avec les majuscules, les accents et l'apostrophe droite `'`. Si votre téléphone la remplace par `’`, copiez la commande depuis ce tableau.

---

## Le code expliqué pas à pas

### Vue d'ensemble

```mermaid
flowchart LR
  A["Votre téléphone"] <--> B["Cœur 1 : Wi-Fi et Telegram"]
  B --> C["Cœur 0 : pompe"]
  C --> D["Relais"]
  D --> E["Pompe à eau"]
```

Un programme Arduino classique fait une chose à la fois. Or, une requête vers Telegram peut prendre plusieurs secondes, et jusqu'à 30 secondes ou plus si Internet est coupé. Si la même boucle devait aussi arrêter la pompe, l'eau continuerait de couler pendant tout ce temps.

L'ESP32 possède deux cœurs, c'est-à-dire deux processeurs qui travaillent en même temps. On sépare donc le travail :

| Fonction | Cœur | Rôle |
| :--- | :--- | :--- |
| `tachePompe` | 0 | Allumer la pompe et la couper à l'heure |
| `loop` | 1 | Gérer le Wi-Fi, lire vos messages et y répondre |

### 1. Les variables partagées

Les deux cœurs communiquent grâce à ces variables :

```cpp
volatile bool arrosageEnCours = false;
volatile unsigned long tempsDebutArrosage = 0;
volatile bool finAAnnoncer = false;
portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
```

| Variable | Question à laquelle elle répond |
| :--- | :--- |
| `arrosageEnCours` | L'eau doit-elle couler ? |
| `tempsDebutArrosage` | À quel moment l'arrosage a-t-il commencé ? |
| `finAAnnoncer` | Reste-t-il un message « Arrosage terminé » à envoyer ? |

* **`volatile`** prévient le compilateur que la variable peut changer à tout moment, à cause de l'autre cœur. Le programme la relit donc à chaque fois.
* **`mux`** est un verrou. Avant de toucher à ces variables, un cœur le ferme avec `portENTER_CRITICAL(&mux)`, puis le rouvre avec `portEXIT_CRITICAL(&mux)`. L'autre cœur attend quelques instants et ne voit jamais un état à moitié modifié.

### 2. La pompe (cœur 0)

La fonction `tachePompe` vérifie la pompe environ 100 fois par seconde.

**Le temps est-il écoulé ?**

```cpp
if (arrosageEnCours && (millis() - tempsDebutArrosage >= dureeArrosage)) {
  arrosageEnCours = false;
  finAAnnoncer = true;
}
bool doitCouler = arrosageEnCours;
```

* `millis()` donne le temps écoulé depuis l'allumage de l'ESP32, en millisecondes. En retirant l'heure de début, on obtient la durée de l'arrosage.
* Si elle atteint 5000 ms, l'arrosage est terminé. `finAAnnoncer = true` fonctionne comme un drapeau levé : « il y a un message à envoyer ». C'est l'autre cœur qui s'en charge.

**Allumer ou éteindre le relais**

```cpp
if (doitCouler != pompeAllumee) {
  pompeAllumee = doitCouler;
  digitalWrite(brocheRelais, pompeAllumee ? LOW : HIGH);
```

* On ne touche au relais que si l'état doit changer.
* `pompeAllumee ? LOW : HIGH` se lit « si la pompe doit être allumée, alors `LOW`, sinon `HIGH` ». Ce type de relais s'active avec `LOW`.
* Cette tâche est **la seule** à commander le relais. Le reste du programme lui dit seulement ce qu'il souhaite, avec `arrosageEnCours`.

### 3. Les filtres de messages

La fonction `traiterNouveauxMessages` lit les messages un par un, et commence par deux vérifications.

**Est-ce bien vous ?**

```cpp
if (chat_id != CHAT_ID_AUTORISE) {
```

Si le message vient d'une autre personne, le bot répond « Accès refusé », et `continue` passe au message suivant.

**La commande est-elle récente ?**

```cpp
if (bot.messages[i].message_id < idMessageDemarrage) {
  Serial.println("Ancienne commande ignorée.");
  continue;
}
```

Telegram garde les messages envoyés pendant que l'ESP32 était éteint, puis les lui donne tous au démarrage. Sans ce filtre, une commande vieille de plusieurs heures lancerait la pompe.

Telegram numérote les messages dans l'ordre. On retient donc le numéro du message « Jarvis est en ligne », et on ignore tous ceux qui ont un numéro plus petit.

Ce filtre protège aussi d'un autre piège : si la pompe faisait redémarrer la carte, la même commande serait relue sans fin et relancerait la pompe à chaque fois.

### 4. Les commandes

**Lancer l'arrosage**

```cpp
if (!arrosageEnCours) {
  arrosageEnCours = true;
  tempsDebutArrosage = millis();
  finAAnnoncer = false;
  peutDemarrer = true;
}
```

Le `!` veut dire « non » : si l'arrosage n'est **pas** déjà en cours, on le démarre et on note l'heure. Sinon, le bot répond qu'il est déjà en cours.

**Arrêter l'arrosage**

```cpp
bool etaitEnCours = arrosageEnCours;
arrosageEnCours = false;
```

Il suffit de passer `arrosageEnCours` à `false` : la tâche de la pompe le voit et coupe le relais. `etaitEnCours` permet de choisir la bonne réponse.

### 5. Le démarrage : `setup()`

```cpp
pinMode(brocheRelais, OUTPUT);
digitalWrite(brocheRelais, HIGH);

xTaskCreatePinnedToCore(tachePompe, "Pompe", 4096, NULL, 2, NULL, 0);
```

* On met d'abord le relais sur `HIGH`, c'est-à-dire éteint.
* La dernière ligne lance la tâche de la pompe. `4096` est la mémoire qui lui est réservée, en octets, `2` est sa priorité et `0` est le cœur utilisé.
* `clientSecurise.setInsecure()` garde la connexion chiffrée, mais sans vérifier que le serveur est bien celui de Telegram. C'est plus simple pour un projet d'apprentissage, mais moins sûr.

### 6. La boucle principale : `loop()` (cœur 1)

Elle fait trois choses, l'une après l'autre.

**Vérifier le Wi-Fi**

```cpp
if (WiFi.status() != WL_CONNECTED) {
```

Sans Wi-Fi, elle relance la connexion toutes les 15 secondes, et `return` la fait recommencer au début.

**Envoyer les messages en attente**

```cpp
else if (finAAnnoncer && !envoiRate) {
  finAAnnoncer = false;
  if (!bot.sendMessage(CHAT_ID_AUTORISE, "Arrosage terminé ✅!", "")) {
    finAAnnoncer = true;
```

`sendMessage` répond `true` si le message est parti et `false` sinon. En cas d'échec, on relève le drapeau, et le message repartira 5 secondes plus tard.

**Lire vos messages**

```cpp
if (demarrageAnnonce && millis() - derniereVerification > delaiVerification) {
  int nombreDeMessages = bot.getUpdates(bot.last_message_received + 1);
```

Environ une fois par seconde, l'ESP32 demande à Telegram s'il y a du nouveau. `last_message_received + 1` signifie « seulement les messages que je n'ai pas encore lus ».

### Résumé : que se passe-t-il quand vous envoyez « Lance l'arrosage » ?

1. Le cœur 1 lit le message, vérifie que c'est bien vous et passe `arrosageEnCours` à `true`.
2. Le cœur 0 le voit et allume la pompe.
3. Après 5 secondes, le cœur 0 coupe la pompe, avec ou sans Internet.
4. Le cœur 1 vous envoie « Arrosage terminé ✅! ».

---

## Personnaliser le projet

| Pour changer... | Modifiez... | Valeur actuelle |
| :--- | :--- | :--- |
| La durée de l'arrosage | `dureeArrosage` | `5000` (5 s) |
| La broche du relais | `brocheRelais` | `26` |
| Le délai entre deux lectures des messages | `delaiVerification` | `1000` (1 s) |

> **Conseil :** avant d'augmenter la durée, mesurez dans un verre la quantité d'eau versée en 5 secondes.

---

## En cas de problème

| Problème | Solution |
| :--- | :--- |
| La pompe tourne dès l'allumage et s'arrête pendant l'arrosage | Votre relais s'active avec `HIGH` : inversez `LOW` et `HIGH` dans `pompeAllumee ? LOW : HIGH`, et mettez `LOW` dans le `digitalWrite` de `setup()`. |
| Le relais reste toujours allumé | Certains modules 5 V ne s'éteignent pas bien avec le signal 3,3 V de l'ESP32. Choisissez un module relais compatible 3,3 V. |
| L'ESP32 redémarre quand la pompe se lance | Donnez à la pompe sa propre alimentation. |
| L'eau continue de couler alors que la pompe est arrêtée | C'est l'effet siphon : placez le réservoir plus bas que la sortie du tuyau. |
| `Wi-Fi absent` s'affiche dans le moniteur série | Vérifiez le nom et le mot de passe du réseau. La plupart des ESP32 ne captent que le Wi-Fi **2,4 GHz**. |
| `Telegram ne répond pas` s'affiche dans le moniteur série | Vérifiez Internet, le token et l'identifiant, et envoyez `/start` à votre bot. |
| Le bot répond « Commande inconnue.. » | Vérifiez les majuscules, les accents et l'apostrophe droite `'`. |

---

## Licence

Ce projet est distribué sous [licence MIT](LICENSE). Vous êtes libre de le cloner, de l'adapter et de l'améliorer !
