# **Mire ESP32 ATV**

Ce générateur de mires est basé sur un ESP32 DEVKIT V1.
Le modèle que j’utilise est un ELEGOO ESP32-WROOM-32.

![Exemple_FUBK](pictures/Exemple_FUBK.jpg)

## FONCTIONNALITE :

Sortie Vidéo PAL composite : GPIO 25 (D25)
Sortie Audio : GPIO 26 (D26) via pont diviseur 10 kΩ / 1 kΩ
Bouton 1 (Mires) : entre GPIO 18 (D18) et GND
Bouton 2 (Audio) : entre GPIO 19 (D19) et GND

Les préférences sont sauvegardé dans la mémoire Flash et peuvent être mises à jours via un page HTML locale (liaison USB).

### 11 mires utilisables avec possibilité de superposer un texte :

1. Noir
2. Blanc
3. PM5544 (4:3)
4. PM5644 (16:9)
5. SMPTE
6. EBU
7. FuBK
8. FuBK PALplus (16:9)
9. Points blancs
10. Points noirs
11. Barres dégradé N&B

### Texte paramètrable du type : 

F1UBL#JN08XS#144.750MHz

Le # sert à forcer un retour à la ligne

### Quatre modes de son :

1. Muet
2. Morse CW (tonalité et vitesse ajustable)
3. Tonalité 1 (tonalité ajustable)
4. Tonalité 2 (tonalité ajustable)

## INSTALLATION :

Voici la marche à suivre pour compiler et téléverser le programme sur la carte ESP32 dans l’IDE Arduino :

1. Installer le support ESP32

• Ouvrir Outils > Type de carte > Gestionnaire de cartes...

• Recherche esp32 (par Espressif Systems).

• Important : Choisir impérativement la version 2.0.14 (ou 2.0.17) dans le menu déroulant avant de cliquer sur Installer (ne pas prendre la version 3.x, incompatible avec le pilote vidéo).

• Sélectionner ensuite la carte dans Outils > Type de carte > esp32 > DOIT ESP32 DEVKIT V1 (fonctionne aussi bien pour la version 30 broches que 38 broches).

2. Installer la bibliothèque vidéo couleur PAL : 
[https://github.com/stefaon/ESP32CompositeColorVideoATV](https://github.com/stefaon/ESP32CompositeColorVideoATV)

• Télécharger l'archive ZIP de la bibliothèque sur GitHub (bouton vert <> Code > Download ZIP).

• Dans l’IDE Arduino, allez dans Croquis > Inclure une bibliothèque > Ajouter la bibliothèque .ZIP... et sélectionner le fichier téléchargé.

## HARDWARE :

Schéma de principe sur ESP avec 30 et 38 broches :

![Cablage_ESP32_DEVKIT_1_30_broches](pictures/Cablage_ESP32_DEVKIT_1_30_broches.jpg)

![Cablage_ESP32_DEVKIT_1_38_broches](pictures/Cablage_ESP32_DEVKIT_1_38_broches.jpg)

Montage sur plaque d’essai type veroboard : 

![Veroboard_avec_composants](pictures/Veroboard_avec_composants.png)

Préparation de la plaque :

![Veroboard_sans_composants](pictures/Veroboard_sans_composants.png)

## UTILISATION :
La mire et le son doivent se générer dès la connexion de l'ESP.

Le premier bouton permet de basculer d'une mire à l'autre, avec un appui long sur ce bouton, on peut afficher ou masquer le texte paramètrable.

Le second bouton permet de sélectionnez le mode de son souhaité.

Pour le paramétrage, il est possible de le faire directement dans le fichier .ino, ou une fois l’ordinateur connecté à l’ESP32, en lançant la page config_atv.html avec un navigateur de type Chrome.

On lance le fichier HTML : 

![MireHTML1](pictures/MireHTML1.png)

On connecte l’ESP32 :

![MireHTML2](pictures/MireHTML2.png)

Puis on fait le changement et on clique sur envoyer et sauvegarder.

![MireHTML3](pictures/MireHTML3.png)

