#pragma once

// ---- Pinos ----
// Cada pino aciona (via resistor de base) o transistor/optoacoplador que fica
// em paralelo com o botão correspondente da cafeteira.
#define PIN_POWER_BUTTON   25   // botão de ligar
#define PIN_COFFEE_BUTTON  26   // botão de fazer café
#define PIN_STATUS_LED     2    // LED onboard da maioria das placas ESP32 DevKit

// Nível que "aperta" o botão. HIGH para NPN/optoacoplador acionado por nível alto.
#define BUTTON_ACTIVE_LEVEL HIGH

// ---- Valores padrão (podem ser alterados pela página web e ficam salvos) ----
#define DEFAULT_WARMUP_MINUTES   2      // espera entre ligar e apertar o café
#define DEFAULT_PULSE_MS         300    // duração do "aperto" de cada botão

// Limites aceitos pela página de configuração
#define MAX_WARMUP_MINUTES       30
#define MIN_PULSE_MS             50
#define MAX_PULSE_MS             3000

// Nome do dispositivo na Alexa ("Alexa, ligar cafeteira")
#define ALEXA_DEVICE_NAME "Cafeteira"

// Hostname na rede (http://cafeteira.local)
#define HOSTNAME "cafeteira"
