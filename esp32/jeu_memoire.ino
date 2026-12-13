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
const int CAPTEUR_SONORE = 36;
const int SEUIL_SON = 30;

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
bool sonActif = false;
unsigned long debutFenetre = 0;
unsigned long dernierSon = 0;
int minimumSon = 4095;
int maximumSon = 0;

String derniereAction = "CENTRE";

// File contenant le dernier etat recu
struct EtatJeu {
  int score;
  int vies;
  int niveau;
};

QueueHandle_t fileEtat;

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

  if (x < 1000) {
    return "GAUCHE";
  }

  if (x > 3000) {
    return "DROITE";
  }

  if (y < 1000) {
    return "BAS";
  }

  if (y > 3000) {
    return "HAUT";
  }

  return "CENTRE";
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

// ---- Initialisation ----
void setup() {
  Serial.begin(115200);
  pinMode(SW, INPUT_PULLUP);
  pinMode(CAPTEUR_TACTILE, INPUT_PULLUP);
  pinMode(CAPTEUR_SONORE, INPUT);
  dernierTactile = digitalRead(CAPTEUR_TACTILE) == HIGH;

  Wire.begin(21, 22);

  lcd.init();
  lcd.backlight();

  afficherEtatJeu();

  fileEtat = xQueueCreate(1, sizeof(EtatJeu));

  initialiserBLE();
}

// ---- Boucle principale ----
void loop() {

  String action = lireJoystick();

  if (action != "CENTRE" &&
      derniereAction == "CENTRE") {

    envoyerAction(action);
  }

  derniereAction = action;

  bool toucher = digitalRead(CAPTEUR_TACTILE) == HIGH;
  if (toucher && !dernierTactile) {
    envoyerAction("TOUCHER");
  }
  dernierTactile = toucher;

  int valeurSon = analogRead(CAPTEUR_SONORE);
  minimumSon = min(minimumSon, valeurSon);
  maximumSon = max(maximumSon, valeurSon);
  unsigned long maintenant = millis();
  if (maintenant - debutFenetre >= 30) {
    int amplitude = maximumSon - minimumSon;
    minimumSon = 4095;
    maximumSon = 0;
    debutFenetre = maintenant;
    if (amplitude > SEUIL_SON) {
      if (!sonActif && maintenant - dernierSon >= 200) {
        envoyerAction("SON");
      }
      sonActif = true;
      dernierSon = maintenant;
    } else if (maintenant - dernierSon >= 200) {
      sonActif = false;
    }
  }

  EtatJeu etat;

  if (xQueueReceive(fileEtat, &etat, 0) == pdTRUE) {
    score = etat.score;
    vies = etat.vies;
    niveau = etat.niveau;

    afficherEtatJeu();
  }

  delay(1);
}
