# Bras robot sans fil

![Platform: ESP32](https://img.shields.io/badge/Platform-ESP32-blue?style=for-the-badge&logo=espressif)
![Protocol: ESP-NOW](https://img.shields.io/badge/Protocol-ESP--NOW-orange?style=for-the-badge)
![Language: C++](https://img.shields.io/badge/Language-C++-green?style=for-the-badge&logo=c%2B%2B)

Un bras robotique à 4 servomoteurs, commandé à distance par 4 potentiomètres. Les deux ESP32 communiquent directement entre eux grâce à **ESP-NOW**, une technologie d'Espressif : pas besoin de box, de routeur ni d'Internet.

## Sommaire

- [Fonctionnalités](#fonctionnalités)
- [Matériel et câblage](#matériel-et-câblage)
- [Installation](#installation)
- [Utilisation](#utilisation)
- [Le code expliqué pas à pas](#le-code-expliqué-pas-à-pas)
- [Personnaliser le projet](#personnaliser-le-projet)
- [En cas de problème](#en-cas-de-problème)
- [Licence](#licence)

---

## Fonctionnalités

- **Liaison directe** entre la télécommande et le bras, 20 fois par seconde.
- **Mouvements fluides :** un filtre supprime les tremblements des potentiomètres.
- **Démarrage en douceur :** le bras rejoint lentement la position de la télécommande.
- **Limites de sécurité :** le bras ne dépasse jamais les angles autorisés, quel que soit le message reçu.
- **Code commun :** le bras ignore les messages des autres télécommandes.
- **Perte de signal :** si la télécommande s'éteint, le bras garde sa position.

---

## Matériel et câblage

- **2x** ESP32
- **4x** Potentiomètres linéaires (10 kΩ par exemple)
- **4x** Servomoteurs et un bras robotique
- **1x** Alimentation 5 V, d'au moins 2 A, pour les servomoteurs
- Breadboards et fils de connexion

### 1. La télécommande (émetteur)

| Potentiomètre | Broche du milieu | Les deux autres broches |
| :--- | :--- | :--- |
| **1** | `GPIO 32` | `3.3V` et `GND` |
| **2** | `GPIO 33` | `3.3V` et `GND` |
| **3** | `GPIO 34` | `3.3V` et `GND` |
| **4** | `GPIO 35` | `3.3V` et `GND` |

> **NB :** Branchez les potentiomètres sur **3,3 V** et non sur 5 V : les broches de l'ESP32 ne supportent pas 5 V.

### 2. Le bras (récepteur)

| Servomoteur | Signal | Angles autorisés |
| :--- | :--- | :--- |
| **1** | `GPIO 13` | 10° à 90° |
| **2** | `GPIO 12` | 0° à 180° |
| **3** | `GPIO 14` | 0° à 170° |
| **4** | `GPIO 26` | 0° à 180° |

Pour chaque servomoteur, reliez aussi le fil `+` au **+5 V de l'alimentation**, et le fil `-` au **GND de l'alimentation**.

> **Attention :**
> - **N'alimentez pas les servomoteurs avec l'ESP32 :** ils demandent trop de courant et le feraient redémarrer.
> - **Reliez le GND de l'alimentation au GND de l'ESP32.** Sans cette masse commune, les servomoteurs bougent n'importe comment.

---

## Installation

### Étape 1 : Préparer l'Arduino IDE

1. Installez le support des cartes **esp32** (par Espressif Systems) depuis le gestionnaire de cartes, en version 3 ou plus récente.
2. Installez la bibliothèque `ESP32Servo` depuis le gestionnaire de bibliothèques.

Le projet contient trois programmes. Quand vous en ouvrez un, l'IDE propose de créer un dossier du même nom : acceptez.

### Étape 2 : Trouver l'adresse MAC du bras

L'adresse MAC est le numéro unique de chaque ESP32. La télécommande en a besoin pour savoir à qui parler.

1. Téléversez `Esp32_MacAddress.ino` sur l'ESP32 **du bras**.
2. Ouvrez le moniteur série à **115200 bauds** et notez l'adresse affichée, par exemple `24:6F:28:AB:CD:EF`.

### Étape 3 : Préparer la télécommande

1. Ouvrez `Bras_robot_emetteur.ino`.
2. Remplacez les zéros par l'adresse de votre bras, en ajoutant `0x` devant chaque paire :

   ```cpp
   uint8_t broadcastAddress[] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
   ```

   Pour `24:6F:28:AB:CD:EF`, on écrit `{0x24, 0x6F, 0x28, 0xAB, 0xCD, 0xEF}`.
3. Choisissez votre code, un nombre de votre choix :

   ```cpp
   const int CODE_TELECOMMANDE = 2026;
   ```

4. Téléversez le programme sur l'ESP32 **de la télécommande**.

### Étape 4 : Préparer le bras

1. Ouvrez `Bras_robot_Recepteur.ino` et mettez **le même code** dans `CODE_TELECOMMANDE`.
2. Téléversez le programme sur l'ESP32 **du bras**.

> **NB :** Les deux programmes vont ensemble. Si vous mettez l'un à jour, téléversez aussi l'autre.

> Le code compile avec le support esp32 4.0.0 et ESP32Servo 6.0.0.

---

## Utilisation

1. Éloignez vos mains et les objets fragiles du bras.
2. Alimentez le bras : il se place dans sa position de départ. Ce premier mouvement peut être rapide.
3. Alimentez la télécommande : la LED du bras clignote, et il rejoint lentement la position des potentiomètres.
4. Tournez les potentiomètres : le bras vous suit.

---

## Le code expliqué pas à pas

### Vue d'ensemble

```mermaid
flowchart LR
  A["4 potentiomètres"] --> B["ESP32 télécommande"]
  B -- "ESP-NOW" --> C["ESP32 du bras"]
  C --> D["4 servomoteurs"]
```

### 1. Le message échangé

```cpp
typedef struct struct_message {
  int code;
  int angles[NB_SERVOS];
} struct_message;
```

Une `struct` regroupe plusieurs valeurs dans une même boîte : ici, le code et les 4 angles. La radio n'envoie que des octets, sans explication. Les deux programmes doivent donc utiliser **exactement le même moule** pour s'y retrouver.

`angles[NB_SERVOS]` est un **tableau** : une rangée de 4 cases, numérotées de 0 à 3. Une boucle `for` permet alors de traiter les 4 servomoteurs avec les mêmes lignes.

### 2. La télécommande

**Supprimer les tremblements**

```cpp
valFiltree[i] = (LISSAGE * brut) + ((1.0 - LISSAGE) * valFiltree[i]);
```

La lecture d'un potentiomètre varie toujours un peu, et le bras tremblerait. On mélange donc la nouvelle lecture avec l'ancienne. Avec `LISSAGE` à `0.5`, on prend la moitié de chacune. Plus le nombre est petit, plus le mouvement est doux, mais lent.

**Transformer la lecture en angle**

```cpp
brasData.angles[i] = map((int)valFiltree[i], 0, 4095, ANGLE_MIN[i], ANGLE_MAX[i]);
```

L'ESP32 lit une valeur entre 0 et 4095. `map` la convertit en angle : pour le servomoteur 1, 0 devient 10° et 4095 devient 90°.

**Envoyer, et savoir si le message est arrivé**

```cpp
esp_now_send(broadcastAddress, (uint8_t *) &brasData, sizeof(brasData));
```

Après chaque envoi, ESP-NOW indique si le bras a bien reçu le message. Sinon, le moniteur série affiche `Le bras ne répond pas`.

### 3. Le bras : recevoir un message

La fonction `OnDataRecv` n'est jamais appelée dans `loop()` : le Wi-Fi l'exécute tout seul dès qu'un message arrive. Elle commence par deux vérifications.

```cpp
if (len != sizeof(recu)) return;
```

Le message n'a pas la bonne taille ? Il ne vient pas de notre télécommande, et `return` sort de la fonction.

```cpp
if (recu.code != CODE_TELECOMMANDE) return;
```

Le code n'est pas le bon ? On l'ignore aussi.

```cpp
anglesDemandes[i] = constrain(recu.angles[i], ANGLE_MIN[i], ANGLE_MAX[i]);
```

`constrain` garde l'angle entre les deux limites. Même si un message demande 500°, le servomoteur 1 ne dépassera pas 90°.

* Cette fonction doit rester **très courte**, sinon elle ralentit le Wi-Fi. Elle note seulement les angles, et c'est `loop()` qui fait bouger le bras.
* `mux` est un verrou, fermé par `portENTER_CRITICAL` et ouvert par `portEXIT_CRITICAL`. Il empêche `loop()` de lire les angles pendant qu'ils sont en train de changer.

> **NB :** Le code évite les mélanges entre deux télécommandes, mais ce n'est pas un vrai mot de passe : il circule sans être chiffré.

### 4. Le bras : bouger en douceur

```cpp
int pas = rattrapage ? 1 : 180;
```

Cette ligne se lit : « si on est en rattrapage, avancer d'1 degré à la fois, sinon jusqu'à 180 ».

```cpp
int ecart = cibles[i] - positions[i];
positions[i] += constrain(ecart, -pas, pas);
servos[i].write(positions[i]);
```

* On calcule l'écart entre l'angle voulu et l'angle actuel, puis on avance sans dépasser le pas autorisé.
* **Pendant le rattrapage**, le bras rejoint lentement la télécommande. C'est le cas à la première connexion, et après une perte de signal.
* **Ensuite**, il suit vos gestes sans attendre.

### 5. Le bras : surveiller la télécommande

```cpp
else if (signalPresent && millis() - dernierMessage > DELAI_PERTE_SIGNAL) {
```

Si aucun message n'arrive pendant 1 seconde, le signal est perdu. Le bras garde sa position, et la LED s'éteint.

### 6. Le signal des servomoteurs

```cpp
servos[i].setPeriodHertz(50);
servos[i].attach(brochesServo[i], 500, 2400);
```

Un servomoteur attend une impulsion 50 fois par seconde, et la durée de cette impulsion donne l'angle : 500 microsecondes pour 0°, 2400 pour 180°. L'ESP32 possède des circuits spécialisés pour fabriquer ce signal, ce qui le rend très régulier.

---

## Personnaliser le projet

| Pour changer... | Modifiez... | Dans |
| :--- | :--- | :--- |
| La douceur des mouvements | `LISSAGE` | L'émetteur |
| Les angles minimum et maximum | `ANGLE_MIN` et `ANGLE_MAX` | **Les deux programmes** |
| La position de départ | `ANGLE_DEPART` | Le récepteur |
| La vitesse de rattrapage | `1` dans `rattrapage ? 1 : 180` | Le récepteur |
| Le code commun | `CODE_TELECOMMANDE` | **Les deux programmes** |

---

## En cas de problème

| Problème | Solution |
| :--- | :--- |
| `remplissez broadcastAddress` s'affiche | L'adresse MAC du bras n'a pas été mise dans l'émetteur : voir l'étape 3. |
| `Le bras ne répond pas` s'affiche | Vérifiez l'adresse MAC, et que le bras est allumé et assez proche. |
| La télécommande n'affiche aucune erreur, mais le bras ne bouge pas | Vérifiez que `CODE_TELECOMMANDE` est le même dans les deux programmes, et que les deux sont à jour. |
| Les servomoteurs tremblent ou bougent au hasard | Vérifiez la masse commune et la puissance de l'alimentation, puis diminuez `LISSAGE`. |
| L'ESP32 du bras ne démarre pas, ou seulement sans le servomoteur 2 | Le `GPIO 12` joue un rôle au démarrage de l'ESP32. Déplacez ce fil sur le `GPIO 27` et changez `12` en `27` dans `brochesServo`. |
| Une erreur parle de `esp_now_recv_info` à la compilation | Votre support esp32 est trop ancien : installez la version 3 ou plus récente. |

---

## Licence

Ce projet est distribué sous [licence MIT](LICENSE). Vous êtes libre de le cloner, de l'adapter et de l'améliorer !
