/*
 * =====================================================================
 *  SYSTEME D'ARROSAGE AUTOMATIQUE INTELLIGENT
 *  Carte : STM32 NUCLEO-C031C6 (Wokwi) - FreeRTOS (STM32duino)
 * =====================================================================
 *  Tâches (6) :
 *   - TaskSensor    : lit les 2 capteurs toutes les 5 s, envoie les
 *                     demandes d'arrosage dans valveQueue (sol sec)
 *   - TaskValve     : lit valveQueue, ouvre/ferme les vannes (LED),
 *                     durée configurable (10 s par défaut)
 *   - TaskButton    : surveille le bouton d'arrêt d'urgence (anti-rebond)
 *                     et donne le sémaphore binaire emergencySem
 *   - TaskEmergency : attend emergencySem, ferme toutes les vannes,
 *                     allume la LED rouge (priorité la plus haute)
 *   - TaskThreshold : lit le potentiomètre toutes les 500 ms et met à
 *                     jour le seuil (protégé par mutex)
 *   - TaskLogger    : seule tâche qui écrit sur l'UART (via logQueue)
 *
 *  Mécanismes de synchronisation :
 *   - valveQueue      (queue)    : TaskSensor -> TaskValve
 *   - logQueue        (queue)    : toutes les tâches -> TaskLogger
 *   - emergencySem    (binaire)  : TaskButton -> TaskEmergency
 *   - thresholdMutex  (mutex)    : protège moistureThreshold
 *   - historyMutex    (mutex)    : protège l'historique d'humidité
 *                                  (écrit par TaskSensor ; aucune tâche
 *                                  ne le relit dans cette version)
 *   - adcMutex        (mutex)    : protège l'accès à l'ADC (analogRead)
 *
 *  Choix de conception :
 *   - L'arrêt d'urgence est VERROUILLE : une fois activé, le système
 *     reste en urgence jusqu'au redémarrage de la simulation.
 *   - Le seuil est lu une première fois dans setup(), avant le démarrage
 *     des tâches, puis mis à jour toutes les 500 ms par TaskThreshold.
 *   - Les valeurs d'humidité et de seuil sont des valeurs ADC brutes
 *     (0..4095, ADC 12 bits). Humidité < seuil => sol sec => arrosage.
 * =====================================================================
 */
#include <Arduino.h>
#include <STM32FreeRTOS.h>
#include <queue.h>
#include <semphr.h>

// ----------------------------- BROCHES -------------------------------
#define PIN_SENSOR1    PA0   // capteur d'humidité zone 1 (analogique)
#define PIN_SENSOR2    PA1   // capteur d'humidité zone 2 (analogique)
#define PIN_THRESHOLD  PA4   // potentiomètre du seuil (analogique)
#define PIN_VALVE1     PA5   // LED vanne zone 1
#define PIN_VALVE2     PA6   // LED vanne zone 2
#define PIN_EMERG_BTN  PA7   // bouton d'arrêt d'urgence (actif à LOW)
#define PIN_EMERG_LED  PA8   // LED rouge d'urgence

// ----------------------------- PARAMETRES ----------------------------
#define NB_ZONES             2
#define SENSOR_PERIOD_MS     5000   // lecture des capteurs
#define THRESHOLD_PERIOD_MS  500    // lecture du potentiomètre
#define VALVE_POLL_MS        50     // surveillance des durées d'ouverture
#define BUTTON_POLL_MS       20     // échantillonnage du bouton
#define THRESHOLD_DEADBAND   30     // évite les mises à jour pour du bruit
#define THRESHOLD_DEFAULT    2048   // seuil initial (ADC 12 bits)
#define HISTORY_LENGTH       16     // nombre de mesures gardées
#define VALVE_QUEUE_LENGTH   4      // demandes d'arrosage en attente
#define LOG_QUEUE_LENGTH     12     // messages de journal en attente

// Durée d'ouverture d'une vanne : CONFIGURABLE (10 s par défaut)
static volatile uint32_t valveDurationMs = 10000;

// Priorités (plus grand = plus prioritaire)
#define PRIO_LOGGER     1
#define PRIO_SENSOR     2
#define PRIO_THRESHOLD  2
#define PRIO_VALVE      3
#define PRIO_BUTTON     3
#define PRIO_EMERGENCY  4   // l'arrêt d'urgence passe avant tout

// Piles (en mots de 32 bits). A réduire si la RAM manque (12 Ko).
#define STACK_SMALL   128
#define STACK_LOGGER  160

// ----------------------------- TYPES ---------------------------------
typedef struct {            // message TaskSensor -> TaskValve
  uint8_t  zone;            // 0 ou 1
  uint16_t moisture;        // humidité mesurée (ADC brut)
  uint16_t threshold;       // seuil utilisé pour la décision
} IrrigationRequest_t;

typedef struct {            // enregistrement de l'historique
  uint32_t tick_ms;
  uint16_t moisture[NB_ZONES];
} MoistureSample_t;

typedef enum {              // types d'événements journalisés
  LOG_BOOT, LOG_SENSORS, LOG_VALVE_OPEN, LOG_VALVE_CLOSE_TIMEOUT,
  LOG_VALVE_ALREADY_OPEN, LOG_EMERGENCY, LOG_VALVES_CLOSED_EMERG,
  LOG_THRESHOLD, LOG_QUEUE_FULL, LOG_ADC_ERROR
} LogEvent_t;

typedef struct {            // message vers TaskLogger
  uint32_t   tick_ms;       // horodatage en ms
  LogEvent_t event;         // type d'événement
  int32_t    a, b, c;       // paramètres (selon l'événement)
} LogMsg_t;

// ----------------------- OBJETS FREERTOS -----------------------------
static QueueHandle_t     valveQueue     = NULL;
static QueueHandle_t     logQueue       = NULL;
static SemaphoreHandle_t emergencySem   = NULL;  // sémaphore binaire
static SemaphoreHandle_t thresholdMutex = NULL;
static SemaphoreHandle_t historyMutex   = NULL;
static SemaphoreHandle_t adcMutex       = NULL;

// ------------------------ DONNEES PARTAGEES --------------------------
static volatile bool emergencyActive = false;        // verrouillé jusqu'au reset
static uint16_t moistureThreshold = THRESHOLD_DEFAULT; // protégé: thresholdMutex
static MoistureSample_t history[HISTORY_LENGTH];       // protégé: historyMutex
static uint8_t historyIndex = 0;
static uint8_t historyCount = 0;

static const uint32_t VALVE_PIN[NB_ZONES] = { PIN_VALVE1, PIN_VALVE2 };

// =====================================================================
//  OUTILS
// =====================================================================

// Envoie un événement au logger (non bloquant). Aucune tâche autre que
// TaskLogger n'écrit sur l'UART : pas besoin de mutex UART.
static void logEvent(LogEvent_t ev, int32_t a = 0, int32_t b = 0, int32_t c = 0) {
  LogMsg_t m;
  m.tick_ms = (uint32_t)(xTaskGetTickCount() * portTICK_PERIOD_MS);
  m.event = ev; m.a = a; m.b = b; m.c = c;
  if (logQueue != NULL) xQueueSend(logQueue, &m, 0);   // timeout 0 : ne bloque jamais
}

// Commande d'une vanne. La section critique garantit qu'aucune tâche ne
// peut rouvrir une vanne après l'activation de l'urgence : le test de
// emergencyActive et l'écriture de la broche sont faits ensemble.
static void setValve(uint8_t zone, bool open) {
  taskENTER_CRITICAL();
  digitalWrite(VALVE_PIN[zone], (open && !emergencyActive) ? HIGH : LOW);
  taskEXIT_CRITICAL();
}

// Lecture d'un canal ADC protégée par adcMutex. Retourne false si échec.
static bool readAdc(uint32_t pin, uint16_t *value) {
  if (xSemaphoreTake(adcMutex, pdMS_TO_TICKS(100)) != pdTRUE) return false;
  *value = (uint16_t)analogRead(pin);
  xSemaphoreGive(adcMutex);
  return true;
}

// Ajout d'une mesure dans l'historique circulaire (protégé par mutex).
static void historyAdd(uint16_t m1, uint16_t m2) {
  if (xSemaphoreTake(historyMutex, pdMS_TO_TICKS(50)) == pdTRUE) {
    history[historyIndex].tick_ms = (uint32_t)(xTaskGetTickCount() * portTICK_PERIOD_MS);
    history[historyIndex].moisture[0] = m1;
    history[historyIndex].moisture[1] = m2;
    historyIndex = (historyIndex + 1) % HISTORY_LENGTH;
    if (historyCount < HISTORY_LENGTH) historyCount++;
    xSemaphoreGive(historyMutex);
  }
}

// =====================================================================
//  TACHE CAPTEURS : lecture toutes les 5 s, demandes d'arrosage
// =====================================================================
static void TaskSensor(void *arg) {
  (void)arg;
  TickType_t lastWake = xTaskGetTickCount();

  for (;;) {
    if (!emergencyActive) {
      uint16_t m[NB_ZONES];
      bool ok = readAdc(PIN_SENSOR1, &m[0]) && readAdc(PIN_SENSOR2, &m[1]);

      if (ok) {
        // Lecture du seuil partagé (mutex)
        uint16_t threshold = THRESHOLD_DEFAULT;
        if (xSemaphoreTake(thresholdMutex, pdMS_TO_TICKS(50)) == pdTRUE) {
          threshold = moistureThreshold;
          xSemaphoreGive(thresholdMutex);
        }

        historyAdd(m[0], m[1]);
        logEvent(LOG_SENSORS, m[0], m[1], threshold);

        // Sol sec (humidité < seuil) => demande d'arrosage dans la queue
        for (uint8_t z = 0; z < NB_ZONES; z++) {
          if (m[z] < threshold) {
            IrrigationRequest_t req = { z, m[z], threshold };
            if (xQueueSend(valveQueue, &req, 0) != pdPASS) {
              logEvent(LOG_QUEUE_FULL, z + 1);
            }
          }
        }
      } else {
        logEvent(LOG_ADC_ERROR);
      }
    }
    // Période exacte de 5 s, indépendante du temps d'exécution
    vTaskDelayUntil(&lastWake, pdMS_TO_TICKS(SENSOR_PERIOD_MS));
  }
}

// =====================================================================
//  TACHE VANNES : lit valveQueue, gère la durée d'ouverture par zone
// =====================================================================
static void TaskValve(void *arg) {
  (void)arg;
  bool      active[NB_ZONES]  = { false, false };   // vanne ouverte ?
  TickType_t start[NB_ZONES]  = { 0, 0 };           // instant d'ouverture
  IrrigationRequest_t req;

  for (;;) {
    // Attente d'une demande (50 ms max) : permet aussi de surveiller
    // régulièrement les durées d'ouverture.
    if (xQueueReceive(valveQueue, &req, pdMS_TO_TICKS(VALVE_POLL_MS)) == pdTRUE
        && !emergencyActive && req.zone < NB_ZONES) {
      if (!active[req.zone]) {
        active[req.zone] = true;
        start[req.zone]  = xTaskGetTickCount();
        setValve(req.zone, true);
        logEvent(LOG_VALVE_OPEN, req.zone + 1, req.moisture, req.threshold);
      } else {
        // Demande en double pendant que la vanne est déjà ouverte
        logEvent(LOG_VALVE_ALREADY_OPEN, req.zone + 1);
      }
    }

    // En urgence, la vanne est déjà fermée par TaskEmergency : on reste
    // inactif. Le délai ci-dessous est une précaution supplémentaire
    // (xQueueReceive bloque déjà jusqu'à 50 ms) ; il cède le processeur
    // aux tâches de priorité inférieure.
    if (emergencyActive) {
      active[0] = false;
      active[1] = false;
      vTaskDelay(pdMS_TO_TICKS(VALVE_POLL_MS));
      continue;
    }

    // Fermeture après la durée configurée (chaque zone a son propre chrono)
    TickType_t now = xTaskGetTickCount();
    for (uint8_t z = 0; z < NB_ZONES; z++) {
      if (active[z] && (TickType_t)(now - start[z]) >= pdMS_TO_TICKS(valveDurationMs)) {
        active[z] = false;
        setValve(z, false);
        logEvent(LOG_VALVE_CLOSE_TIMEOUT, z + 1);
      }
    }
  }
}

// =====================================================================
//  TACHE BOUTON : détecte l'appui (anti-rebond) et signale l'urgence
// =====================================================================
static void TaskButton(void *arg) {
  (void)arg;
  uint8_t lowCount = 0;

  for (;;) {
    if (!emergencyActive) {
      if (digitalRead(PIN_EMERG_BTN) == LOW) {
        if (++lowCount >= 2) {                    // ~40 ms stable => appui valide
          xSemaphoreGive(emergencySem);           // réveille TaskEmergency
          lowCount = 0;
        }
      } else {
        lowCount = 0;
      }
    }
    vTaskDelay(pdMS_TO_TICKS(BUTTON_POLL_MS));
  }
}

// =====================================================================
//  TACHE URGENCE : bloquée sur emergencySem, priorité maximale
// =====================================================================
static void TaskEmergency(void *arg) {
  (void)arg;
  for (;;) {
    if (xSemaphoreTake(emergencySem, portMAX_DELAY) == pdTRUE) {
      emergencyActive = true;                      // verrouille tout le système
      for (uint8_t z = 0; z < NB_ZONES; z++) setValve(z, false);
      digitalWrite(PIN_EMERG_LED, HIGH);           // LED rouge
      xQueueReset(valveQueue);                     // annule les demandes en attente
      logEvent(LOG_EMERGENCY);
      logEvent(LOG_VALVES_CLOSED_EMERG);
    }
  }
}

// =====================================================================
//  TACHE SEUIL : lit le potentiomètre toutes les 500 ms
// =====================================================================
static void TaskThreshold(void *arg) {
  (void)arg;
  for (;;) {
    if (!emergencyActive) {
      uint16_t value;
      if (readAdc(PIN_THRESHOLD, &value)) {
        bool changed = false;
        if (xSemaphoreTake(thresholdMutex, pdMS_TO_TICKS(50)) == pdTRUE) {
          uint16_t diff = (value > moistureThreshold) ? (value - moistureThreshold)
                                                      : (moistureThreshold - value);
          if (diff >= THRESHOLD_DEADBAND) {        // ignore le bruit
            moistureThreshold = value;
            changed = true;
          }
          xSemaphoreGive(thresholdMutex);
        }
        if (changed) logEvent(LOG_THRESHOLD, value);
      } else {
        logEvent(LOG_ADC_ERROR);
      }
    }
    vTaskDelay(pdMS_TO_TICKS(THRESHOLD_PERIOD_MS));
  }
}

// =====================================================================
//  TACHE LOGGER : seule tâche qui utilise l'UART
// =====================================================================
static void TaskLogger(void *arg) {
  (void)arg;
  LogMsg_t m;
  for (;;) {
    if (xQueueReceive(logQueue, &m, portMAX_DELAY) == pdTRUE) {
      Serial.print("[");
      Serial.print(m.tick_ms);
      Serial.print(" ms] ");
      switch (m.event) {
        case LOG_BOOT:
          Serial.println("Systeme demarre"); break;
        case LOG_SENSORS:
          Serial.print("Capteurs: Z1="); Serial.print(m.a);
          Serial.print(" Z2=");          Serial.print(m.b);
          Serial.print(" Seuil=");       Serial.println(m.c); break;
        case LOG_VALVE_OPEN:
          Serial.print("Vanne zone "); Serial.print(m.a);
          Serial.print(" OUVERTE (humidite="); Serial.print(m.b);
          Serial.print(" < seuil="); Serial.print(m.c); Serial.println(")"); break;
        case LOG_VALVE_CLOSE_TIMEOUT:
          Serial.print("Vanne zone "); Serial.print(m.a);
          Serial.println(" FERMEE (duree ecoulee)"); break;
        case LOG_VALVE_ALREADY_OPEN:
          Serial.print("Zone "); Serial.print(m.a);
          Serial.println(": vanne deja ouverte, demande ignoree"); break;
        case LOG_EMERGENCY:
          Serial.println("!!! ARRET D'URGENCE ACTIVE !!!"); break;
        case LOG_VALVES_CLOSED_EMERG:
          Serial.println("Toutes les vannes FERMEES (urgence), LED rouge allumee"); break;
        case LOG_THRESHOLD:
          Serial.print("Seuil mis a jour: "); Serial.println(m.a); break;
        case LOG_QUEUE_FULL:
          Serial.print("ATTENTION: queue pleine (zone "); Serial.print(m.a); Serial.println(")"); break;
        case LOG_ADC_ERROR:
          Serial.println("ERREUR: lecture ADC impossible"); break;
      }
    }
  }
}

// =====================================================================
//  INITIALISATION
// =====================================================================

// Crée une tâche ; en cas d'échec (mémoire), affiche l'erreur et s'arrête.
static void createTask(TaskFunction_t fn, const char *name, uint16_t stack, UBaseType_t prio) {
  if (xTaskCreate(fn, name, stack, NULL, prio, NULL) != pdPASS) {
    Serial.print("ERREUR: creation de la tache "); Serial.println(name);
    while (1) {}
  }
}

void setup() {
  Serial.begin(115200);
  analogReadResolution(12);                    // ADC 12 bits : 0..4095

  pinMode(PIN_VALVE1, OUTPUT);  digitalWrite(PIN_VALVE1, LOW);
  pinMode(PIN_VALVE2, OUTPUT);  digitalWrite(PIN_VALVE2, LOW);
  pinMode(PIN_EMERG_LED, OUTPUT); digitalWrite(PIN_EMERG_LED, LOW);
  pinMode(PIN_EMERG_BTN, INPUT_PULLUP);

  // Lecture initiale du seuil AVANT le démarrage des tâches : la première
  // mesure des capteurs utilise ainsi le vrai réglage du potentiomètre
  // (et non la valeur par défaut). Aucun mutex n'est nécessaire ici car
  // le scheduler n'est pas encore démarré.
  moistureThreshold = (uint16_t)analogRead(PIN_THRESHOLD);

  // Création des objets de synchronisation
  valveQueue     = xQueueCreate(VALVE_QUEUE_LENGTH, sizeof(IrrigationRequest_t));
  logQueue       = xQueueCreate(LOG_QUEUE_LENGTH, sizeof(LogMsg_t));
  emergencySem   = xSemaphoreCreateBinary();
  thresholdMutex = xSemaphoreCreateMutex();
  historyMutex   = xSemaphoreCreateMutex();
  adcMutex       = xSemaphoreCreateMutex();

  if (!valveQueue || !logQueue || !emergencySem ||
      !thresholdMutex || !historyMutex || !adcMutex) {
    Serial.println("ERREUR: creation des objets FreeRTOS (memoire insuffisante)");
    while (1) {}
  }

  logEvent(LOG_BOOT);

  // Création des tâches (les objets ci-dessus existent déjà)
  createTask(TaskEmergency, "Emergency", STACK_SMALL,  PRIO_EMERGENCY);
  createTask(TaskValve,     "Valve",     STACK_SMALL,  PRIO_VALVE);
  createTask(TaskButton,    "Button",    STACK_SMALL,  PRIO_BUTTON);
  createTask(TaskSensor,    "Sensor",    STACK_SMALL,  PRIO_SENSOR);
  createTask(TaskThreshold, "Threshold", STACK_SMALL,  PRIO_THRESHOLD);
  createTask(TaskLogger,    "Logger",    STACK_LOGGER, PRIO_LOGGER);

  vTaskStartScheduler();                       // ne retourne jamais
}

void loop() { /* inutilisé : le scheduler FreeRTOS exécute les tâches */ }