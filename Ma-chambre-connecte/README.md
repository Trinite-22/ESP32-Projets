# Ma chambre connectée

![Platform: ESP32](https://img.shields.io/badge/Platform-ESP32-blue?style=for-the-badge&logo=espressif)
![Language: C++](https://img.shields.io/badge/Language-C++-green?style=for-the-badge&logo=c%2B%2B)
![Protocol: HTTP](https://img.shields.io/badge/Protocol-HTTP-orange?style=for-the-badge)

Ce projet permet de commander 4 lampes et de suivre la température et l'humidité de votre chambre depuis un téléphone. L'ESP32 crée **son propre réseau Wi-Fi** et affiche une page web : pas besoin de box, d'Internet ni d'application à installer.

<img width="600" alt="Page web de la chambre connectée : boutons des 4 lampes, température, humidité et journal d'activité" src="images/tableau-de-bord.jpg" />

*La page web, avec des valeurs d'exemple. Le bouton entouré indique l'état réel de chaque lampe.*

## Sommaire

- [Fonctionnalités](#fonctionnalités)
- [Sécurité électrique](#sécurité-électrique)
- [Matériel et câblage](#matériel-et-câblage)
- [Installation](#installation)
- [Utilisation](#utilisation)
- [Le code expliqué pas à pas](#le-code-expliqué-pas-à-pas)
- [Personnaliser le projet](#personnaliser-le-projet)
- [En cas de problème](#en-cas-de-problème)
- [Auteur](#auteur)
- [Licence](#licence)

---

## Fonctionnalités

- **Réseau Wi-Fi privé**, protégé par un mot de passe obligatoire.
- **4 lampes** commandées par des relais.
- **État réel des lampes** affiché sur tous les téléphones connectés.
- **Température et humidité** mises à jour toutes les 5 secondes.
- **Journal d'activité** avec les commandes, les pannes du capteur et les pertes de connexion.

---

## Sécurité électrique

> ⚠️ **Le 230 V peut tuer.** Si vous n'avez pas l'habitude de l'électricité, faites ce projet avec des lampes basse tension (5 V ou 12 V), ou demandez l'aide d'un électricien.

Si vous utilisez des lampes sur secteur :

- **Coupez le disjoncteur ou débranchez la prise** avant de toucher au moindre fil, à chaque fois.
- **Coupez la phase, pas le neutre.** C'est le fil de phase qui passe par le relais.
- **Enfermez les relais dans un boîtier isolant.** Le dessous du module porte du 230 V à nu.
- **Séparez bien** les fils 230 V des fils de l'ESP32.
- **Vérifiez la puissance** que votre module relais peut supporter.

---

## Matériel et câblage

- **1x** ESP32
- **1x** Module relais 4 canaux 5 V, qui s'active avec un signal `LOW`
- **1x** Capteur DHT22, de préférence en module à 3 broches
- **4x** Lampes
- Des fils de connexion

| Composant | Broche du composant | Broche ESP32 |
| :--- | :--- | :--- |
| **Capteur DHT22** | `VCC` | `3.3V` |
| | `GND` | `GND` |
| | `DATA` | `GPIO 4` |
| **Module relais** | `VCC` | `5V` (ou `VIN`) |
| | `GND` | `GND` |
| | `IN1` (lampe 1) | `GPIO 26` |
| | `IN2` (lampe 2) | `GPIO 27` |
| | `IN3` (lampe 3) | `GPIO 25` |
| | `IN4` (lampe 4) | `GPIO 33` |

> **NB :**
> - Les premières versions du projet utilisaient les GPIO 14 et 12 pour les lampes 3 et 4. Si vous mettez le programme à jour, **déplacez ces deux fils** sur les GPIO 25 et 33.
> - Un DHT22 seul, à 4 broches, a besoin d'une résistance de 10 kΩ entre `VCC` et `DATA`. Les modules à 3 broches l'ont déjà.

Le document Word de ce dossier explique aussi le rôle de chaque composant et le branchement des lampes sur les relais.

---

## Installation

1. Téléchargez ou clonez ce dépôt, puis ouvrez `Esp32_4_Relais_DHT22_Ap_Mode.ino` dans l'**Arduino IDE**. S'il propose de créer un dossier du même nom que le fichier, acceptez.
2. Installez le support des cartes **esp32** (par Espressif Systems) depuis le gestionnaire de cartes.
3. Installez ces bibliothèques depuis le gestionnaire de bibliothèques :
   - `DHT sensor library` par Adafruit
   - `Adafruit Unified Sensor`
4. Choisissez le mot de passe de votre réseau, **d'au moins 8 caractères**, et écrivez-le entre les guillemets :

   ```cpp
   const char* passwordAP = "";
   ```

5. Sélectionnez votre carte ESP32 et son port, puis téléversez.
6. Ouvrez le **moniteur série** à **115200 bauds** : vous devez voir `Réseau Wi-Fi local créé avec succès !`.

> Le code compile avec le support esp32 4.0.0, DHT sensor library 1.4.7 et Adafruit Unified Sensor 1.1.15.

---

## Utilisation

1. Sur votre téléphone, connectez-vous au Wi-Fi **`Mon_ESP32_Dashboard`** avec votre mot de passe.
2. Si le téléphone signale que ce réseau n'a pas Internet, choisissez de rester connecté : c'est normal.
3. Ouvrez votre navigateur et tapez `http://192.168.4.1`.
4. Appuyez sur **ON** ou **OFF**. Le bouton entouré indique l'état réel de la lampe.

Au démarrage, et après une coupure de courant, toutes les lampes sont éteintes.

---

## Le code expliqué pas à pas

### Vue d'ensemble

```mermaid
flowchart LR
  A["Téléphone : page web"] <--> B["ESP32 : serveur web"]
  B --> C["4 relais et lampes"]
  D["Capteur DHT22"] --> B
```

L'ESP32 joue deux rôles : il crée le réseau Wi-Fi, et il sert la page web. Cette page, une fois affichée sur votre téléphone, continue de discuter avec lui en lui demandant des **adresses** :

| Adresse | Fonction appelée | Ce qu'elle fait |
| :--- | :--- | :--- |
| `/` | `handleRoot` | Envoie la page web |
| `/api/lampe?id=1&etat=ON` | `handleLampe` | Allume ou éteint une lampe |
| `/api/etat` | `handleEtat` | Donne l'état des 4 lampes |
| `/api/capteurs` | `handleCapteurs` | Donne la température et l'humidité |

### 1. Les broches et la mémoire des lampes

```cpp
const int brochesRelais[4] = {26, 27, 25, 33};
bool etatLampes[4] = {false, false, false, false};
```

* Ce sont deux **tableaux** : des rangées de 4 cases, numérotées de **0 à 3**. La lampe 1 utilise donc la case 0.
* `etatLampes` retient si chaque lampe est allumée. C'est ce qui permet à la page d'afficher la réalité, même si vous la rechargez ou utilisez un autre téléphone.

**Pourquoi pas les GPIO 12 et 14 ?** Au démarrage, l'ESP32 lit le GPIO 12 pour régler sa mémoire, et un module relais peut l'empêcher de démarrer. Le GPIO 14, lui, envoie un signal au démarrage qui peut faire clignoter une lampe.

### 2. Commander une lampe

```cpp
void commanderLampe(int index, bool allumer) {
  etatLampes[index] = allumer;
  digitalWrite(brochesRelais[index], allumer ? LOW : HIGH);
}
```

* On retient d'abord le nouvel état, puis on agit sur le relais.
* `allumer ? LOW : HIGH` se lit « si on veut allumer, alors `LOW`, sinon `HIGH` ». Ce type de relais s'active avec `LOW`.

### 3. Vérifier la demande

La fonction `handleLampe` ne fait jamais confiance à ce qu'elle reçoit :

```cpp
if (indexTableau < 0 || indexTableau >= 4) {
```

`||` veut dire « OU ». Si quelqu'un demande la lampe 7, l'ESP32 répond par une erreur au lieu de lire une case qui n'existe pas. Il refuse aussi tout autre mot que `ON` et `OFF`.

### 4. Répondre en JSON

Le JSON est une façon simple d'écrire des données, que JavaScript comprend directement. La réponse pour les lampes ressemble à ceci :

```json
{"lampes": [true, false, false, false]}
```

Et celle du capteur à ceci :

```json
{"temperature": 24.60, "humidite": 58.30}
```

### 5. Lire le capteur

```cpp
if (isnan(h) || isnan(t)) {
```

`isnan` veut dire « is not a number » : « ce n'est pas un nombre ». C'est ce que renvoie la bibliothèque quand le capteur ne répond pas. La page affiche alors « erreur » au lieu d'une fausse température.

### 6. La page web

La page est écrite directement dans le programme, et `PROGMEM` la range dans la mémoire Flash, bien plus grande que la mémoire vive.

**Envoyer un ordre**

```js
fetch('/api/lampe?id=' + numeroLampe + '&etat=' + etat)
```

`fetch` envoie la demande à l'ESP32 sans recharger la page. La ligne n'est ajoutée au journal que **si l'ESP32 confirme**.

**Se mettre à jour toute seule**

```js
setInterval(actualiser, 5000);
```

Toutes les 5 secondes, la page redemande l'état des lampes et les mesures du capteur. Si l'ESP32 ne répond plus, aucun bouton n'est entouré, car on ne connaît plus l'état des lampes.

### 7. Le démarrage : `setup()`

```cpp
if (strlen(passwordAP) < 8) {
  bloquer("ERREUR : choisissez un mot de passe d'au moins 8 caractères dans passwordAP.");
}
```

`strlen` compte les caractères du mot de passe. S'il est vide ou trop court, le programme s'arrête et répète le message d'erreur. Sans cette vérification, un mot de passe oublié créerait un réseau **ouvert à tous** : un voisin pourrait commander vos lampes.

```cpp
server.on("/api/etat", handleEtat);
```

`server.on` associe une adresse à une fonction : « quand on te demande ceci, exécute cela ».

### 8. La boucle : `loop()`

```cpp
server.handleClient();
```

Une seule ligne suffit : l'ESP32 vérifie sans arrêt si un téléphone lui demande quelque chose, et y répond.

---

## Personnaliser le projet

| Pour changer... | Modifiez... | Valeur actuelle |
| :--- | :--- | :--- |
| Le nom du réseau Wi-Fi | `ssidAP` | `Mon_ESP32_Dashboard` |
| Le mot de passe | `passwordAP` | À choisir |
| Les broches des relais | `brochesRelais` | `26, 27, 25, 33` |
| La broche du capteur | `DHTPIN` | `4` |
| Le modèle du capteur | `DHTTYPE` | `DHT22` (ou `DHT11`) |
| Le nom des lampes | Les mots `Lampe1` à `Lampe4` dans la page | |

---

## En cas de problème

| Problème | Solution |
| :--- | :--- |
| `choisissez un mot de passe` s'affiche dans le moniteur série | Remplissez `passwordAP` avec au moins 8 caractères. |
| Le réseau n'apparaît pas sur le téléphone | Vérifiez le moniteur série, et rapprochez-vous de l'ESP32. |
| La page ne s'ouvre pas | Tapez bien `http://192.168.4.1`, avec `http://`. Coupez les données mobiles si le téléphone quitte le réseau. |
| La température affiche « erreur » | Vérifiez le câblage du DHT22 et attendez quelques secondes. |
| Les boutons sont inversés | Votre relais s'active avec `HIGH` : inversez `LOW` et `HIGH` dans `commanderLampe`. |
| Un relais reste toujours allumé | Certains modules 5 V ne s'éteignent pas bien avec le signal 3,3 V de l'ESP32. Choisissez un module compatible 3,3 V. |
| L'ESP32 ne démarre pas quand les relais sont branchés | Vérifiez qu'aucun relais n'est resté sur le GPIO 12. |

---

## Auteur

**Bignon Codjia**

---

## Licence

Ce projet est distribué sous [licence MIT](LICENSE). Vous êtes libre de le cloner, de l'adapter et de l'améliorer !
