# Système d'arrosage automatique intelligent — STM32 NUCLEO-C031C6 / FreeRTOS

Simulation Wokwi : **[COLLER ICI LE LIEN DU PROJET WOKWI]**

## 1. Description
Système d'arrosage pour deux zones de jardin. Il mesure l'humidité du sol, ouvre
la vanne d'une zone si l'humidité est inférieure au seuil réglable, et dispose
d'un arrêt d'urgence prioritaire. Chaque événement est journalisé sur l'UART.

## 2. Matériel simulé
| Élément | Broche |
|---|---|
| Capteur d'humidité zone 1 / zone 2 | PA0 / PA1 (analogique) |
| Potentiomètre de seuil | PA4 (analogique) |
| LED vanne zone 1 / zone 2 | PA5 / PA6 |
| Bouton d'arrêt d'urgence (pull-up, actif à l'état bas) | PA7 |
| LED rouge d'urgence | PA8 |
| UART2 (115200 bauds) | PA2 / PA3 |

ADC configuré en 12 bits (0–4095). Une zone est « sèche » si humidité < seuil.

## 3. Architecture multitâche
| Tâche | Priorité | Rôle |
|---|---|---|
| EmergencyTask | 4 | Bloquée sur `emergencySem`. Ferme les vannes, allume la LED rouge, vide `valveQueue`. |
| ValveTask | 3 | Lit `valveQueue`, ouvre la vanne de la zone, la ferme après la durée configurée (10 s par défaut). Timers indépendants par zone. |
| ButtonTask | 3 | Lit le bouton toutes les 20 ms avec anti-rebond, donne `emergencySem`. |
| SensorTask | 2 | Toutes les 5 s : lit les capteurs, stocke l'historique, envoie les demandes d'arrosage. |
| ThresholdTask | 2 | Toutes les 500 ms : lit le potentiomètre et met à jour le seuil (zone morte de 30 points). |
| LoggerTask | 1 | Seule tâche qui écrit sur l'UART. |

Le diagramme des tâches se trouve dans `task_diagram.png`.

## 4. Mécanismes de synchronisation
| Objet | Type | Rôle | Pourquoi |
|---|---|---|---|
| `valveQueue` (4) | Queue | SensorTask → ValveTask (zone, humidité, seuil) | Transmet les données sans variable globale et découple les deux tâches. |
| `logQueue` (12) | Queue | Toutes les tâches → LoggerTask | Un seul écrivain sur l'UART, donc aucun mutex UART nécessaire. |
| `emergencySem` | Sémaphore binaire | ButtonTask → EmergencyTask | Signale un événement critique. EmergencyTask dort sans consommer de CPU jusqu'à l'appui. |
| `thresholdMutex` | Mutex | Protège `moistureThreshold` | Écrit par ThresholdTask, lu par SensorTask. L'héritage de priorité évite l'inversion de priorité. |
| `historyMutex` | Mutex | Protège le tampon circulaire de 16 mesures | Évite qu'une lecture ou une écriture soit interrompue en plein milieu. |
| `adcMutex` | Mutex | Protège `analogRead()` | SensorTask et ThresholdTask utilisent le même ADC. |

## 5. Logique de fonctionnement
1. Au démarrage : sorties à zéro, création des objets puis des tâches, lancement du scheduler.
2. SensorTask lit les capteurs toutes les 5 s (`vTaskDelayUntil`, période précise). Si humidité < seuil, elle envoie une demande dans `valveQueue`.
3. ValveTask ouvre la vanne de la zone concernée. Si elle est déjà ouverte, la demande est ignorée. Elle la ferme après la durée configurée (`valveDurationMs`).
4. ThresholdTask met à jour le seuil sous mutex. Les variations de moins de 30 points sont ignorées.
5. Arrêt d'urgence : ButtonTask détecte l'appui et donne `emergencySem`. EmergencyTask, de priorité maximale, préempte les autres tâches. Elle verrouille `emergencyActive`, ferme les deux vannes, allume la LED rouge et annule les demandes en attente.
6. Après l'urgence, le système reste verrouillé jusqu'au reset de la carte. C'est un choix de sécurité.
7. La fonction `setValve()` utilise une section critique. Aucune tâche ne peut donc rouvrir une vanne après le déclenchement de l'urgence.

## 6. Exemple de journal série
```
[0 ms] Systeme demarre
[5200 ms] Capteurs: Z1=900 Z2=3000 Seuil=2048
[5201 ms] Vanne zone 1 OUVERTE (humidite=900 < seuil=2048)
[15250 ms] Vanne zone 1 FERMEE (duree ecoulee)
[21000 ms] !!! ARRET D'URGENCE ACTIVE !!!
[21001 ms] Toutes les vannes FERMEES (urgence), LED rouge allumee
```

## 7. Scénarios de test (Wokwi)
| Test | Action | Résultat attendu |
|---|---|---|
| Zone sèche | Capteur 1 en dessous du seuil | LED verte allumée 10 s puis éteinte |
| Zones indépendantes | Capteur 2 sec, capteur 1 humide | Seule la LED de la zone 2 s'allume |
| Seuil | Tourner le potentiomètre | Message « Seuil mis à jour » |
| Urgence | Appuyer sur le bouton pendant un arrosage | Vannes fermées, LED rouge, message d'urgence |

## 8. Limites
- Les durées d'ouverture sont gérées par ValveTask avec une précision de 50 ms.
- L'arrêt d'urgence est verrouillé jusqu'au reset.
- Le firmware tourne sur la couche Arduino STM32duino + FreeRTOS, qui est ce que supporte Wokwi.
