
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>
#include <atomic>

LiquidCrystal_I2C lcd(0x27, 16, 2);

// ---- Broches du joystick ----
const int VRX = 34;
const int VRY = 35;
const int SW = 32;
const int CAPTEUR_TACTILE = 27;
const int CAPTEUR_SONORE = 26;

const int SEUIL_BAS = 400;
const int SEUIL_HAUT = 3200;
const int CENTRE_JOYSTICK = 1800;

const unsigned long STABILISATION = 100;
const unsigned long DELAI_TACTILE = 150;
const unsigned long DELAI_SON = 300;

// ---- Broches des actionneurs ----
const int DEL_VERTE = 25;
const int DEL_ROUGE = 33;
const int BUZZER = 23;

const int FREQUENCE_BON = 2500;
const int FREQUENCE_MAUVAIS = 1800;
const int FREQUENCE_SEQUENCE = 2200;
const int FREQUENCE_FIN = 1500;

const unsigned long DUREE_BIP = 120;
const unsigned long DUREE_BIP_FINAL = 200;
const unsigned long DUREE_DEL = 350;

// ---- Configuration Bluetooth ----
const char* NOM_ESP32 = "JeuMemoire";

#define UUID_SERVICE "6e400001-b5a3-f393-e0a9-e50e24dcca9e"
#define UUID_ACTION  "6e400003-b5a3-f393-e0a9-e50e24dcca9e"
#define UUID_ETAT    "6e400002-b5a3-f393-e0a9-e50e24dcca9e"

BLECharacteristic* caracteristiqueAction;

std::atomic<bool> connecte(false);

// ---- Etat du jeu ----
int score = 0;
int vies = 3;
int niveau = 1;

bool dernierTactile = false;
unsigned long dernierToucher = 0;

volatile bool sonDetecte = false;
portMUX_TYPE verrouSon = portMUX_INITIALIZER_UNLOCKED;
unsigned long dernierSon = 0;

String derniereAction = "CENTRE";
String actionCandidate = "CENTRE";
unsigned long debutCandidate = 0;

bool retourActif = false;
bool buzzerActif = false;
bool bipEffectue = false;
unsigned long debutRetour = 0;
unsigned long dernierBip = 0;
unsigned long dureeBipActuel = 0;

// File contenant le dernier etat recu
struct EtatJeu {
  int score;
  int vies;
  int niveau;
};

QueueHandle_t fileEtat;
QueueHandle_t fileRetour;

// ---- Interruption du capteur sonore ----
void IRAM_ATTR detecterSon() {
  portENTER_CRITICAL_ISR(&verrouSon);
  sonDetecte = true;
  portEXIT_CRITICAL_ISR(&verrouSon);
}

// ---- Affichage LCD ----
void afficherEtatJeu() {
  lcd.clear();

  lcd.setCursor(0, 0);
  lcd.print("Score:");
  lcd.print(score);

  lcd.setCursor(0, 1);
  lcd.print("Vies:");
  lcd.print(vies);
  lcd.print(" Niv:");
  lcd.print(niveau);
}

// ---- Lecture du joystick ----
String lireJoystick() {
  int x = analogRead(VRX);
  int y = analogRead(VRY);

  if (digitalRead(SW) == LOW) {
    return "APPUI";
  }

  // Ignorer les lectures simultanement tres basses
  if (x < 100 && y < 100) {
    return "ZONE";
  }

  bool horizontal = x < SEUIL_BAS || x > SEUIL_HAUT;
  bool vertical = y < SEUIL_BAS || y > SEUIL_HAUT;

  if (horizontal && (!vertical ||
      abs(x - CENTRE_JOYSTICK) >= abs(y - CENTRE_JOYSTICK))) {

    return x < SEUIL_BAS ? "GAUCHE" : "DROITE";
  }

  if (vertical) {
    return y < SEUIL_BAS ? "BAS" : "HAUT";
  }

  if (x > 1200 && x < 2800 &&
      y > 1200 && y < 2800) {

    return "CENTRE";
  }

  return "ZONE";
}

// ---- Connexion Bluetooth ----
class ConnexionCallbacks : public BLEServerCallbacks {

  void onConnect(BLEServer* serveur) override {
    connecte = true;
  }

  void onDisconnect(BLEServer* serveur) override {
    connecte = false;
    BLEDevice::startAdvertising();
  }
};

// ---- Reception de l'etat du jeu ----
class EtatCallbacks : public BLECharacteristicCallbacks {

  void onWrite(BLECharacteristic* caracteristique) override {

    String message = caracteristique->getValue().c_str();

    int retour = 0;

    if (message == "BON") {
      retour = 1;

    } else if (message == "MAUVAIS") {
      retour = 2;

    } else if (message == "SEQUENCE_REUSSIE") {
      retour = 3;

    } else if (message == "FIN_PARTIE") {
      retour = 4;
    }

    if (retour != 0) {
      xQueueOverwrite(fileRetour, &retour);
      return;
    }

    EtatJeu etat;

    if (sscanf(message.c_str(), "%d|%d|%d",
               &etat.score,
               &etat.vies,
               &etat.niveau) == 3) {

      xQueueOverwrite(fileEtat, &etat);
    }
  }
};

// ---- Initialisation Bluetooth ----
void initialiserBLE() {
  BLEDevice::init(NOM_ESP32);

  BLEServer* serveur = BLEDevice::createServer();

  serveur->setCallbacks(new ConnexionCallbacks());

  BLEService* service =
      serveur->createService(UUID_SERVICE);

  caracteristiqueAction = service->createCharacteristic(
      UUID_ACTION,
      BLECharacteristic::PROPERTY_NOTIFY
  );

  caracteristiqueAction->addDescriptor(new BLE2902());

  BLECharacteristic* caracteristiqueEtat =
      service->createCharacteristic(
          UUID_ETAT,
          BLECharacteristic::PROPERTY_WRITE
      );

  caracteristiqueEtat->setCallbacks(new EtatCallbacks());

  service->start();

  BLEAdvertising* advertising = BLEDevice::getAdvertising();

  advertising->addServiceUUID(UUID_SERVICE);
  advertising->setScanResponse(true);
  advertising->start();
}

// ---- Envoi d'une action ----
void envoyerAction(String action) {

  Serial.println(action);

  if (connecte) {
    caracteristiqueAction->setValue(action.c_str());
    caracteristiqueAction->notify();
  }
}

// ---- Retroaction du joueur ----
void gererRetour() {
  int retour;
  unsigned long maintenant = millis();

  if (xQueueReceive(fileRetour, &retour, 0) == pdTRUE && connecte) {

    int frequence = 0;
    dureeBipActuel = DUREE_BIP;

    digitalWrite(DEL_VERTE, retour == 1 || retour == 3 ? HIGH : LOW);
    digitalWrite(DEL_ROUGE, retour == 2 || retour == 4 ? HIGH : LOW);

    switch (retour) {

      case 1:
        frequence = FREQUENCE_BON;
        break;

      case 2:
        frequence = FREQUENCE_MAUVAIS;
        break;

      case 3:
        frequence = FREQUENCE_SEQUENCE;
        dureeBipActuel = DUREE_BIP_FINAL;
        break;

      case 4:
        frequence = FREQUENCE_FIN;
        dureeBipActuel = DUREE_BIP_FINAL;
        break;
    }

    noTone(BUZZER);
    tone(BUZZER, frequence);

    debutRetour = maintenant;
    retourActif = true;
    buzzerActif = true;
    bipEffectue = true;
  }

  // Arret du buzzer
  if (buzzerActif &&
      (!connecte || maintenant - debutRetour >= dureeBipActuel)) {

    noTone(BUZZER);
    digitalWrite(BUZZER, LOW);

    buzzerActif = false;
    dernierBip = maintenant;
  }

  // Arret des DEL
  if (retourActif &&
      (!connecte || maintenant - debutRetour >= DUREE_DEL)) {

    digitalWrite(DEL_VERTE, LOW);
    digitalWrite(DEL_ROUGE, LOW);

    retourActif = false;
  }
}

// ---- Initialisation ----
void setup() {
  Serial.begin(115200);

  pinMode(VRX, INPUT);
  pinMode(VRY, INPUT);
  pinMode(SW, INPUT_PULLUP);
  pinMode(CAPTEUR_TACTILE, INPUT);
  pinMode(CAPTEUR_SONORE, INPUT);

  analogReadResolution(12);

  pinMode(DEL_VERTE, OUTPUT);
  pinMode(DEL_ROUGE, OUTPUT);
  pinMode(BUZZER, OUTPUT);

  digitalWrite(DEL_VERTE, LOW);
  digitalWrite(DEL_ROUGE, LOW);
  digitalWrite(BUZZER, LOW);

  dernierTactile = digitalRead(CAPTEUR_TACTILE) == HIGH;
  dernierToucher = millis();

  Wire.begin(21, 22);

  lcd.init();
  lcd.backlight();

  afficherEtatJeu();

  fileEtat = xQueueCreate(1, sizeof(EtatJeu));
  fileRetour = xQueueCreate(1, sizeof(int));

  attachInterrupt(
      digitalPinToInterrupt(CAPTEUR_SONORE),
      detecterSon,
      RISING
  );

  initialiserBLE();
}

// ---- Boucle principale ----
void loop() {

  gererRetour();

  String action = lireJoystick();
  unsigned long maintenant = millis();

  // ---- Lecture du joystick ----
  if (action != actionCandidate) {
    actionCandidate = action;
    debutCandidate = maintenant;
  }

  if (maintenant - debutCandidate >= STABILISATION &&
      action != "ZONE") {

    if (action == "CENTRE") {
      derniereAction = "CENTRE";

    } else if (derniereAction == "CENTRE") {
      envoyerAction(action);
      derniereAction = action;
    }
  }

  // ---- Lecture du capteur tactile avec anti-rebond ----
  bool toucher = digitalRead(CAPTEUR_TACTILE) == HIGH;

  if (toucher) {
    dernierToucher = maintenant;

    if (!dernierTactile) {
      dernierTactile = true;
      envoyerAction("TOUCHER");
    }

  } else if (maintenant - dernierToucher >= DELAI_TACTILE) {
    dernierTactile = false;
  }

  // ---- Lecture du capteur sonore ----
  portENTER_CRITICAL(&verrouSon);
  bool detection = sonDetecte;
  sonDetecte = false;
  portEXIT_CRITICAL(&verrouSon);

  if (!buzzerActif &&
      (!bipEffectue || maintenant - dernierBip >= 250)) {

    if (detection && maintenant - dernierSon >= DELAI_SON) {
      envoyerAction("SON");
      dernierSon = maintenant;
    }
  }

  // ---- Actualisation de l'ecran LCD ----
  EtatJeu etat;

  if (xQueueReceive(fileEtat, &etat, 0) == pdTRUE) {
    score = etat.score;
    vies = etat.vies;
    niveau = etat.niveau;

    afficherEtatJeu();
  }

  delay(1);
}