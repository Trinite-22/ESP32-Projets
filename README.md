# Projets ESP32

Tous mes projets à base d'ESP32, réunis dans un seul dépôt. Chaque dossier est un projet indépendant, avec son code et son README détaillé (câblage, installation, explications).

| Projet | Description | Matériel | Bibliothèques |
| :--- | :--- | :--- | :--- |
| [Détecteur de flammes](Esp32-Detecteur-de-flammes/) | Alarme incendie avec alertes et contrôle par Telegram (FreeRTOS, deux cœurs) | Capteur infrarouge, buzzer actif | `UniversalTelegramBot`, `ArduinoJson` |
| [Système d'arrosage](Esp32-system-d-arrosage/) | Arrosage de 5 secondes déclenché à distance par Telegram | Module relais, pompe ou électrovanne | `UniversalTelegramBot`, `ArduinoJson` |
| [Système anti-intrusion](Esp32-Systeme-anti-intruision/) | Alarme anti-intrusion avec alertes et contrôle par Telegram (FreeRTOS, deux cœurs) | Capteur infrarouge, buzzer actif | `UniversalTelegramBot`, `ArduinoJson` |
| [Bras robot sans fil](ESP32-Wireless-Robot-Arm/) | Bras robotique à 4 axes télécommandé en ESP-NOW, sans routeur Wi-Fi | 2 ESP32, 4 potentiomètres, 4 servomoteurs | `ESP32Servo` |
| [Chambre connectée](Ma-chambre-connecte/) | Tableau de bord web hébergé par l'ESP32 pour piloter 4 lampes et suivre la température et l'humidité, sans Internet | Module 4 relais, capteur DHT22, 4 lampes | `DHT sensor library`, `Adafruit Unified Sensor` |
| [Gâteau électronique](Le_Gateau_Electronique/) | Gâteau d'anniversaire interactif : on souffle la flamme, l'écran s'anime et la mélodie se lance (compatible aussi Arduino Uno/Nano) | Écran OLED SH1106, capteur de flamme, buzzer passif | `Adafruit GFX`, `Adafruit SH110X` |

## Utilisation

1. Clonez ce dépôt :

   ```bash
   git clone https://github.com/Trinite-22/ESP32-Projets.git
   ```

2. Ouvrez le fichier `.ino` du projet voulu dans l'Arduino IDE.
3. Suivez le README du projet pour le câblage et la configuration.

> **Attention :** ne publiez jamais votre mot de passe Wi-Fi ni le token de votre bot Telegram dans un dépôt.

## Licence

Ces projets sont distribués sous [licence MIT](LICENSE).
