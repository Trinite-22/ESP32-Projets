# Le gâteau électronique

![Platform: ESP32](https://img.shields.io/badge/Platform-ESP32-blue?style=for-the-badge&logo=espressif)
![Arduino Compatible](https://img.shields.io/badge/Arduino-Compatible-00979D?style=for-the-badge&logo=arduino&logoColor=white)
![License](https://img.shields.io/badge/Licence-MIT-blue?style=for-the-badge)

Bienvenue dans le futur de la fête ! Ce projet transforme un ESP32 (ou un Arduino) en **gâteau d'anniversaire interactif**.

Allumez une bougie devant le capteur, faites un vœu, puis soufflez : un gâteau en pixel-art apparaît sur l'écran et la mélodie *« Joyeux anniversaire »* se lance. Rallumez la bougie pour recommencer !

> **Attention :** ce projet utilise une vraie flamme. Restez à côté, gardez-la à au moins 10 cm des composants et des fils, et ne laissez jamais un enfant seul avec.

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

- **Détection d'une vraie flamme** avec un capteur infrarouge.
- **Pas de fausse alerte :** une flamme qui vacille n'est pas considérée comme soufflée.
- **Écran animé :** un message d'accueil, le vœu, puis le gâteau avec sa petite flamme qui clignote.
- **Musique :** la mélodie complète, jouée par un buzzer.
- **Rejouable :** il suffit de rallumer la bougie, sans redémarrer la carte.

---

## Matériel et câblage

- **1x** ESP32, ou un Arduino Uno / Nano
- **1x** Écran OLED 1,3 pouce SH1106 (128x64, communication I2C)
- **1x** Capteur de flamme infrarouge avec une sortie numérique (`DO`)
- **1x** Buzzer **passif**
- **1x** Bougie, et des fils de connexion

| Composant | Broche du composant | ESP32 | Arduino Uno / Nano |
| :--- | :--- | :--- | :--- |
| **Écran OLED** | `VCC` | `3.3V` | `5V` ou `3.3V` |
| | `GND` | `GND` | `GND` |
| | `SDA` | `GPIO 21` | `A4` |
| | `SCL` | `GPIO 22` | `A5` |
| **Capteur de flamme** | `VCC` | `3.3V` | `5V` |
| | `GND` | `GND` | `GND` |
| | `DO` | `GPIO 14` | `7` |
| **Buzzer passif** | `+` | `GPIO 26` | `6` |
| | `-` | `GND` | `GND` |

> **NB :**
> - Avec un **ESP32**, alimentez le capteur en **3,3 V** et non en 5 V : ses broches ne supportent pas un signal de 5 V.
> - Avec un **Arduino**, changez les deux numéros de broche au début du code : voir [Personnaliser le projet](#personnaliser-le-projet).
> - Un buzzer **actif** ne convient pas : il ne sait faire qu'un seul son.

---

## Installation

1. Téléchargez ou clonez ce dépôt, puis ouvrez `Hbd_Project.ino` dans l'**Arduino IDE**. S'il propose de créer un dossier du même nom que le fichier, acceptez.
2. Avec un ESP32, installez le support des cartes **esp32** (par Espressif Systems) depuis le gestionnaire de cartes.
3. Installez ces bibliothèques depuis le gestionnaire de bibliothèques, en acceptant leurs dépendances :
   - `Adafruit GFX Library` : pour dessiner
   - `Adafruit SH110X` : pour piloter l'écran OLED
4. Sélectionnez votre carte et son port, puis téléversez.

> Le code compile avec le support esp32 4.0.0, Adafruit GFX 2.0.0 et Adafruit SH110X 2.1.15.

---

## Utilisation

1. Alimentez la carte : l'écran affiche « Allume la bougie pour commencer ».
2. Allumez la bougie devant le capteur : l'écran affiche « Fais un voeu, et souffle ta bougie! ».
3. Soufflez : le gâteau apparaît et la musique démarre.
4. Pour recommencer, rallumez la bougie.

---

## Le code expliqué pas à pas

### Vue d'ensemble

Le programme passe d'un écran à l'autre selon ce que voit le capteur :

```mermaid
flowchart LR
  A["Accueil"] -- "flamme allumée" --> B["Fais un voeu"]
  B -- "flamme soufflée" --> C["Gâteau et musique"]
  C -- "flamme rallumée" --> B
```

### 1. La mémoire du programme

```cpp
bool flammeConfirmee = false;
bool bougieAllumee = false;
bool bougieSoufflee = false;
```

Un `bool` est une variable qui ne connaît que deux valeurs : `true` (vrai) ou `false` (faux).

| Variable | Question à laquelle elle répond |
| :--- | :--- |
| `flammeConfirmee` | Le capteur voit-il une flamme, de façon certaine ? |
| `bougieAllumee` | La bougie a-t-elle été allumée ? |
| `bougieSoufflee` | La bougie a-t-elle été soufflée ? |

Pourquoi trois variables ? Parce que « je ne vois pas de flamme » peut vouloir dire deux choses : la bougie vient d'être soufflée, ou elle n'a jamais été allumée. Sans `bougieAllumee`, la musique se lancerait dès la mise sous tension.

### 2. Lire le capteur : `lireFlamme()`

Une flamme vacille tout le temps, et le capteur la perd parfois de vue pendant un court instant.

```cpp
bool flammeVue = (digitalRead(FLAME_SENSOR_PIN) == LOW);

if (flammeVue == flammeConfirmee) {
  debutChangement = millis();
}
else if (millis() - debutChangement >= DUREE_CONFIRMATION) {
  flammeConfirmee = flammeVue;
}
```

* Le capteur envoie `LOW` quand il voit du feu.
* `millis()` donne le temps écoulé depuis l'allumage de la carte, en millisecondes. C'est notre montre.
* Tant que rien ne change, on remet le chrono à zéro. Si un changement dure au moins 500 ms, on y croit. S'il est plus court, on l'ignore.

### 3. Les étapes du jeu : `loop()`

**Étape 1 : la bougie s'allume**

```cpp
if (flammeConfirmee && !bougieAllumee) {
  bougieAllumee = true;
  bougieSoufflee = false;
  afficherMessageVoeu();
}
```

`&&` veut dire « ET », et `!` veut dire « PAS ». On lit donc : « si une flamme est là ET que la bougie n'était pas déjà allumée ». Le message ne s'affiche ainsi qu'une seule fois.

**Étape 2 : la bougie est soufflée**

```cpp
else if (!flammeConfirmee && bougieAllumee) {
  bougieAllumee = false;
  bougieSoufflee = true;
  afficherGateau();
  jouerMusique();
```

La flamme a disparu **alors que** la bougie était allumée : quelqu'un a soufflé ! On dessine le gâteau et on joue la musique.

**Étape 3 : la petite flamme clignote**

```cpp
if (bougieSoufflee) {
  animerFlammeOLED();
}
```

### 4. Dessiner le gâteau : `afficherGateau()`

L'écran est une grille de 128 points de large et 64 de haut. Le point (0, 0) est en haut à gauche.

```cpp
display.fillRect(34, 45, 60, 15, SH110X_WHITE);
display.drawLine(34, 52, 94, 52, SH110X_BLACK);
```

* `fillRect(x, y, largeur, hauteur, couleur)` dessine un rectangle plein : c'est la base du gâteau.
* `drawLine(x1, y1, x2, y2, couleur)` trace la ligne noire qui sert de décoration.
* Rien n'apparaît tant qu'on n'appelle pas `display.display()`, qui envoie le dessin à l'écran.

### 5. Jouer la musique : `jouerMusique()`

La mélodie est rangée dans deux tableaux : l'un contient les notes, l'autre leur durée.

```cpp
int duree = 1000 / dureeNotes[i];
```

`4` représente une noire et `8` une croche. Plus le nombre est grand, plus la note est courte : une noire dure 1000 / 4 = 250 ms, et une croche 125 ms.

```cpp
tone(BUZZER_PIN, melodie[i], duree);
```

`tone` fait vibrer le buzzer à la fréquence de la note. Le *la*, par exemple, correspond à 440 vibrations par seconde (440 Hz).

### 6. Animer sans bloquer : `animerFlammeOLED()`

```cpp
if (millis() - dernierClignotement < DUREE_CLIGNOTEMENT) return;

dernierClignotement = millis();
flammeDessinee = !flammeDessinee;
```

* Avec `delay`, la carte s'arrêterait complètement et ne verrait pas qu'on rallume la bougie. À la place, on regarde l'heure : si c'est trop tôt, `return` sort de la fonction.
* `!flammeDessinee` inverse l'état : visible, cachée, visible...

---

## Personnaliser le projet

| Pour changer... | Modifiez... | Valeur actuelle |
| :--- | :--- | :--- |
| La broche du buzzer | `BUZZER_PIN` | `26` (mettez `6` pour un Arduino) |
| La broche du capteur | `FLAME_SENSOR_PIN` | `14` (mettez `7` pour un Arduino) |
| La durée avant de croire à un changement | `DUREE_CONFIRMATION` | `500` ms |
| La vitesse de la petite flamme | `DUREE_CLIGNOTEMENT` | `400` ms |
| La vitesse de la musique | `1000` dans `1000 / dureeNotes[i]` | Plus grand = plus lent |
| Les textes | Les lignes `display.println(...)` | 21 caractères par ligne au maximum |

---

## En cas de problème

| Problème | Solution |
| :--- | :--- |
| L'écran reste noir et `Échec OLED` s'affiche dans le moniteur série (115200 bauds) | Vérifiez `SDA` et `SCL`, puis essayez `0x3D` à la place de `0x3C` dans `SCREEN_ADDRESS`. |
| L'image est décalée ou brouillée | Votre écran utilise peut-être un autre contrôleur, comme le SSD1306. Il faut alors la bibliothèque `Adafruit SSD1306`. |
| « Fais un voeu » s'affiche sans bougie | Le capteur voit le soleil ou une lampe chaude. Éloignez-le, ou réglez sa sensibilité avec le petit potentiomètre, s'il en a un. |
| La bougie n'est pas détectée | Rapprochez-la un peu en la plaçant bien en face du capteur, et réglez la sensibilité. |
| Le message et le gâteau sont inversés | Votre capteur envoie `HIGH` quand il voit du feu : remplacez `LOW` par `HIGH` dans `lireFlamme()`. |
| Le buzzer fait toujours le même son | C'est un buzzer actif. Il faut un buzzer passif. |

---

## Licence

Ce projet est distribué sous [licence MIT](LICENSE).

Développé avec le ❤️ pour rendre les anniversaires un peu plus *geek*. Si ce projet vous a plu, n'hésitez pas à laisser une ⭐️ sur ce dépôt !
