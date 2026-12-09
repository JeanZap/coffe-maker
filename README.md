# Cafeteira automática (ESP32 + Alexa)

Automatiza uma Mondial Dolce Crema (ou outra cafeteira "não smart") com um ESP32
e dois transistores (ou optoacopladores) ligados **em paralelo** com os botões de
LIGAR e de CAFÉ.

> "Alexa, ligar cafeteira" → aperta LIGAR → espera *N* minutos → aperta CAFÉ.

## Como funciona

| Comando | O que acontece |
|---|---|
| "Alexa, ligar cafeteira" | Pulsa LIGAR, espera o tempo configurado e pulsa CAFÉ. No fim, a Alexa volta a mostrar "desligado", pronta para a próxima vez. |
| "Alexa, desligar cafeteira" durante a espera | Cancela a sequência e pulsa LIGAR de novo para desligar a máquina. |
| Página web `http://cafeteira.local` (ou o IP) | Estado, contagem regressiva, iniciar/cancelar, configurar espera e duração do aperto, e botões de teste de cada GPIO. |
| `GET /status` | Estado em JSON (para outras automações). |

A integração com a Alexa usa a biblioteca [Espalexa](https://github.com/Aircoookie/Espalexa),
que emula uma lâmpada Philips Hue na rede local: não precisa de skill nem de nuvem.
Depois de gravar o firmware, peça "Alexa, descobrir dispositivos" (ou use o app
Alexa → Adicionar dispositivo → Outro). O ESP32 e o Echo precisam estar na mesma rede.

Configurações (espera em minutos e duração do pulso) ficam salvas na flash e
sobrevivem a reinícios. Os valores padrão estão em `include/config.h`.

## Gravando

1. Instale o [PlatformIO](https://platformio.org/) (VS Code ou CLI).
2. Copie `include/secrets.example.h` para `include/secrets.h` e coloque o SSID e a senha do Wi-Fi (rede 2,4 GHz).
3. `pio run -t upload && pio device monitor`
4. O monitor serial mostra o IP. Abra a página e use **Apertar LIGAR / Apertar CAFÉ** para testar o hardware antes de usar a Alexa.

Pinos padrão (mude em `include/config.h`): **GPIO 25** = LIGAR, **GPIO 26** = CAFÉ.
Evite GPIOs de boot (0, 2, 12, 15) e os só-entrada (34–39).

## Hardware

### ⚠️ Antes de tudo: segurança

A cafeteira é ligada na tomada. Muitas placas de eletrodomésticos usam fonte
**sem transformador** (capacitiva), e nesse caso o "GND" da placa pode estar no
potencial da rede elétrica. Por isso:

- Faça todas as medições e soldas com a cafeteira **desligada da tomada**.
- **Nunca** conecte o ESP32 ao computador por USB enquanto ele estiver ligado a
  uma cafeteira energizada, a não ser que você já tenha confirmado o isolamento
  (use optoacoplador, veja abaixo).
- Na dúvida, use **optoacoplador**. É a opção recomendada.

### 1. Descubra como são os botões

Com a placa exposta e a cafeteira desligada da tomada, identifique os dois
terminais de cada botão. Depois, com a máquina energizada e **com cuidado**
(multímetro, sem tocar na placa), meça:

- A tensão entre os dois terminais de cada botão com ele solto (tipicamente 3,3 V ou 5 V, vindos de um pull-up do microcontrolador).
- Qual terminal vai para o GND da placa (normalmente um dos lados de todos os botões é comum).
- Se os botões são **mecânicos** (tácteis). Se forem **capacitivos/touch**, transistor em paralelo não funciona e o projeto precisa de outra abordagem.

Anote a polaridade: o terminal "+" (lado do pull-up) e o "−" (lado do GND).

### 2a. Opção recomendada: optoacoplador (PC817 ou similar)

Isola totalmente o ESP32 da cafeteira; não precisa de GND comum.

```
ESP32 GPIO25 ──[ 330 Ω ]──► PC817 pino 1 (ânodo do LED)
ESP32 GND    ─────────────► PC817 pino 2 (cátodo)
                            PC817 pino 4 (coletor) ──► terminal "+" do botão LIGAR
                            PC817 pino 3 (emissor) ──► terminal "−" do botão LIGAR
```

Repita para o botão CAFÉ no GPIO26. Pontos de atenção:

- **Polaridade importa:** o coletor vai no lado positivo do botão. Invertido, não aciona.
- 330 Ω com 3,3 V dá uns 6–7 mA no LED, suficiente para o PC817 fechar o botão (que só puxa um pull-up, corrente de µA a poucos mA).
- O ESP32 é alimentado por uma fonte própria (USB 5 V), separada da cafeteira.

### 2b. Alternativa: transistor NPN (2N2222, BC547…)

Só use se você confirmou que o GND da placa é seguro (fonte com transformador
ou fonte isolada) **e** que um lado dos botões é o GND.

```
ESP32 GPIO25 ──[ 1 kΩ a 4,7 kΩ ]──► base do NPN
                                    coletor ──► terminal "+" do botão LIGAR
                                    emissor ──► terminal "−" (GND) do botão
ESP32 GND ◄────────── GND da placa da cafeteira (GND comum obrigatório)
```

- **Resistor de base obrigatório** (1 kΩ é um bom valor; protege o GPIO e o transistor).
- **GND comum obrigatório:** sem ligar o GND do ESP32 ao GND da placa, o transistor não tem referência e não funciona.
- Confira a polaridade: emissor no lado do GND.
- A tensão no botão deve ser baixa (≤ 5 V é o esperado). Se medir algo muito maior, pare e use optoacoplador.
- Opcional: resistor de 10 kΩ entre base e emissor para garantir o transistor cortado durante o boot do ESP32.

### 3. Ajuste fino

- **Duração do aperto:** 300 ms por padrão. Se a máquina não reconhecer, aumente na página web (até 3 s). Se o botão de café tiver função de "segurar para dose longa", mantenha o pulso curto.
- **Tempo de espera:** 2 minutos por padrão. Cronometre quanto a sua máquina leva até a luz de "pronto" e ajuste na página.
- O firmware nunca aciona os dois botões ao mesmo tempo, e no boot os dois pinos ficam em repouso antes do Wi-Fi subir.

## Limitações

- O firmware não lê o estado real da cafeteira (se está ligada ou não). Se ela já estiver ligada quando você pedir café, o pulso em LIGAR vai **desligá-la**. Uma melhoria futura é ler o LED de "ligada" da placa (por optoacoplador) para saber o estado.
- Lembre de deixar água no reservatório e a cápsula colocada antes de pedir o café.

## Estrutura

```
platformio.ini            configuração do build (ESP32 DevKit, Arduino, Espalexa)
include/config.h          pinos, tempos padrão, nome na Alexa
include/secrets.example.h modelo das credenciais Wi-Fi
src/main.cpp              firmware
```
