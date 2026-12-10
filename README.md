# VoltCare — Torre de Carregamento Inteligente para Baterias LEGO Mindstorms EV3

Protótipo desenvolvido para a disciplina de Prototipagem (2026.2). O VoltCare é um carregador microcontrolado para a bateria recarregável LEGO EV3 45501 (Li-ion 2S, 7,4 V, 2050 mAh), com monitoramento contínuo de tensão, corrente e temperatura e proteções de segurança implementadas em firmware.

<p align="center">
  <img src="images/gabinete-render.png" alt="Modelo 3D do gabinete da torre de carregamento" width="480">
</p>
<p align="center"><sub>Modelo 3D do gabinete da torre de carregamento.</sub></p>

## Funcionalidades

- Carga em corrente constante com dois modos selecionáveis: moderado (0,60 A) e rápido (1,20 A).
- Detecção automática de presença da bateria.
- Detecção de fim de carga por tensão (≥ 8,30 V) e corrente de cauda (≤ 0,11 A) mantidas por 3 s.
- Estimativa de estado de carga (SoC) por contagem de coulombs e cálculo do tempo restante.
- Proteções contra sobretemperatura, subtemperatura, sobretensão, subtensão, sobrecorrente, tempo excessivo de carga e falha de sensor.
- Exibição de estado e telemetria em display OLED 20×4 e alarme sonoro em caso de falha.
- Saída de log via UART para depuração e execução de testes.

## Hardware

| Componente | Função |
|---|---|
| STM32F411CEU6 (Black Pill) | Microcontrolador principal |
| INA219 (I²C, 0x40, shunt 0,1 Ω) | Medição de tensão e corrente da bateria |
| Termistor NTC 103AT-2 + divisor 10 kΩ (ADC1, canal 2) | Medição de temperatura |
| Display OLED NHD-0420 (controlador US2066, I²C, 0x3C) | Interface com o usuário |
| Buzzer | Sinalização de falhas |

Mapeamento de pinos:

| Sinal | Pino | Descrição |
|---|---|---|
| `PACK_ID` | PA0 | Detecção de bateria |
| `MODE_N` | PA3 | Seleção do modo rápido (ativo em nível baixo) |
| `OLED_RST` | PA7 | Reset do display |
| `CHG_EN` | PB0 | Habilita a saída de carga |
| `FAST_EN` | PB1 | Habilita a corrente de carga rápida |
| `BUZZ_EN` | PB8 | Aciona o buzzer |
| I2C1 | — | Barramento compartilhado entre INA219 e OLED |
| USART1 | — | Log serial, 115200 bps, 8N1 |

O esquemático da alimentação está em [`hardware/EsquematicoAlimentacao.pdf`](hardware/EsquematicoAlimentacao.pdf).
O esquemático do controlador, sensores e atuadores está em [`hardware/EsquematicoControlador.pdf`](hardware/EsquematicoControlador.pdf).

### Gabinete

O gabinete é composto por um corpo único com aberturas frontais para o display e para a bateria, fechado por uma tampa traseira parafusada.

<p align="center">
  <img src="images/gabinete-explodida.png" alt="Vista explodida do gabinete" width="420">
  &nbsp;
  <img src="images/gabinete-frontal.png" alt="Vista frontal do gabinete" width="380">
</p>

| Item (vista explodida) | Descrição |
|---|---|
| 1 | Corpo do gabinete |
| 2 | Tampa traseira |
| 3 | Parafusos de fixação da tampa |
| 4 | Compartimento da bateria |
| 5 | Abertura do display OLED |
| 6 | Furo para o buzzer |

| Item (vista frontal) | Descrição |
|---|---|
| 1 | Furos de fixação do display |
| 2 | Passagem do conector de carga |
| 3 | Contato de detecção da bateria (`PACK_ID`) |

## Perfil de carga (LEGO EV3 45501)

O carregador oferece dois modos, selecionados pelo pino `MODE_N` (PA3). Os limites de segurança são os mesmos nos dois modos; só a corrente de carga muda.

| Parâmetro | Modo moderado | Modo rápido |
|---|---|---|
| Corrente de carga | 0,60 A (≈ 0,3 C) | 1,20 A (≈ 0,6 C) |
| Tempo estimado de carga completa* | ≈ 3,5 h | ≈ 1,8 h |
| Tensão máxima (CV) | 8,40 V | 8,40 V |
| Corrente de término | 0,11 A | 0,11 A |
| Tempo máximo de carga | 4 h | 4 h |

<sub>*Estimativa a partir de uma bateria descarregada, considerando a capacidade nominal e a corrente de carga, com margem para a fase final. O tempo real depende do estado inicial da bateria.</sub>

Parâmetros comuns aos dois modos:

| Parâmetro | Valor |
|---|---|
| Capacidade nominal | 2,05 Ah |
| Tensão nominal | 7,40 V |
| Corte por sobretensão | 8,50 V |
| Tensão mínima (falha) | 5,00 V |
| Faixa de temperatura permitida | 5 °C a 45 °C |

Os parâmetros são definidos em [`firmware/Core/Inc/battery_profiles.h`](firmware/Core/Inc/battery_profiles.h), o que permite adicionar outros perfis de bateria.

## Firmware

Desenvolvido no STM32CubeIDE com HAL e FreeRTOS (CMSIS-RTOS v2). O sistema é dividido em três tarefas, com acesso ao barramento I²C e aos dados de telemetria protegido por mutex:

| Tarefa | Prioridade | Período | Responsabilidade |
|---|---|---|---|
| `TaskSafety` | Alta | 50 ms | Verificação de limites e máquina de estados |
| `TaskSensors` | Normal | 200 ms | Leitura do INA219 e do NTC |
| `TaskDisplay` | Abaixo do normal | 500 ms | Atualização do OLED |

### Máquina de estados

```
AGUARDANDO ──(bateria inserida)──► CARREGANDO ──(fim de carga)──► COMPLETA
     ▲                                  │                            │
     │                           (falha detectada)                   │
     │                                  ▼                            │
     └─────────(bateria removida)───── ERRO ◄────────────────────────┘
                                                (bateria removida → AGUARDANDO)
```

Em `ERRO`, a saída de carga é desligada e o buzzer é acionado até que a bateria seja removida. A lógica está em [`voltcare_fsm.c`](firmware/Core/Src/voltcare_fsm.c), desacoplada do hardware por uma interface de HAL injetada (`VoltCare_HAL_t`), o que permite testá-la com hardware simulado.

### Compilação e gravação

1. Abra o STM32CubeIDE e importe a pasta `firmware/` como projeto existente.
2. Compile na configuração **Debug**.
3. Grave na placa via ST-Link usando a configuração `prototipo Debug.launch`.
4. Acompanhe o log pela USART1 (115200 bps) ou pelo SWV.

## Testes

O firmware inclui testes unitários dos módulos com hardware simulado e testes de integração com as três tarefas executando concorrentemente (`voltcare_tests.c`), disparados por uma tarefa `TestRunner` de baixa prioridade. Os casos de teste e os resultados estão em:

- [`tests/Casos_Testes_Torre_Carregamento.pdf`](tests/Casos_Testes_Torre_Carregamento.pdf)
- [`tests/Testes_Firmware.pdf`](tests/Testes_Firmware.pdf)
- [`tests/Resultados_Testes_Terminal.png`](tests/Resultados_Testes_Terminal.png)

## Estrutura do repositório

```
├── docs/
│   ├── Documentacao_Tecnica_Completa.pdf
│   ├── Especificacao_Requisitos.pdf
│   ├── diagramas/          # Arquitetura preliminar e diagrama conceitual
│   └── imagens/            # Modelos do gabinete e imagens do README
├── firmware/               # Projeto STM32CubeIDE (STM32F411 + FreeRTOS)
│   └── Core/
│       ├── Inc/
│       └── Src/
├── hardware/
│   └── Esquematico.pdf
└── tests/                  # Casos de teste e resultados
```

## Documentação

- [Especificação de requisitos](docs/Especificacao_Requisitos.pdf)
- [Documentação técnica completa](docs/Documentacao_Tecnica_Completa.pdf)
- [Arquitetura preliminar](docs/diagramas/Arquitetura_Preliminar.jpg)
- [Diagrama conceitual](docs/diagramas/Diagrama_Conceitual.pdf)

## Observações

<p align="center">
  <img src="images/ev3-robo.png" alt="Robô LEGO Mindstorms EV3" height="220">
  &nbsp;
  <img src="images/ev3-cobra.png" alt="Modelo LEGO Mindstorms EV3 em formato de cobra" height="220">
</p>
<p align="center"><sub>Modelos construídos com o LEGO Mindstorms EV3, plataforma cuja bateria é alvo deste carregador.</sub></p>

Este é um protótipo acadêmico. Baterias de íon-lítio podem apresentar risco de aquecimento e incêndio quando carregadas de forma inadequada; o uso deve ocorrer sob supervisão.

LEGO e Mindstorms são marcas registradas do Grupo LEGO, que não patrocina nem endossa este projeto.
