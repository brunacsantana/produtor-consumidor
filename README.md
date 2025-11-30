# Produtor/Consumidor no ESP32 com FreeRTOS

Este projeto demonstra um padrão clássico de concorrência (produtor/consumidor) implementado em um ESP32 usando FreeRTOS com:

- Buffer circular protegido por mutex
- Semáforos de contagem para espaços vazios e preenchidos
- Semáforo binário para sincronização de passagem de parâmetros na criação de tarefas
- LEDs indicando eventos de produção, consumo e estado de buffer cheio
- Botão físico para iniciar a execução (controle de início)

## Sumário

- Objetivos
- Visão Geral da Arquitetura
- Componentes e Recursos Utilizados
- Fluxo de Execução
- Mapeamento de Pinos (Hardware)
- Ajustes no `platformio.ini`
- Como Compilar e Fazer Upload
- Como Monitorar a Saída Serial
- Explicação das Tarefas FreeRTOS
- Referências

## Objetivos

Demonstrar de forma clara:

1. Criação de múltiplas tarefas produtoras e consumidoras no FreeRTOS.
2. Uso correto de mecanismos de sincronização (mutex + semáforos de contagem + semáforo binário).
3. Controle de buffer circular com prevenção de condições de corrida.
4. Sinalização visual via LEDs e controle de início via botão.

## Visão Geral da Arquitetura

O firmware cria:

- 5 tarefas produtoras (cada uma produz seu próprio índice 0..4, 3 vezes cada).
- 2 tarefas consumidoras (leem valores do buffer circular até esvaziarem ou continuarem indefinidamente).
- Um buffer circular de tamanho fixo (`BUF_SIZE = 5`).
- Semáforos de contagem:
  - `sem_empty`: indica espaços livres; inicia com `BUF_SIZE`.
  - `sem_filled`: indica itens produzidos; inicia em 0.
- Um `mutex` para proteger seções críticas (Serial, índices `head`/`tail`, contador e LEDs correlatos).
- Um semáforo binário (`bin_sem`) para garantir que cada tarefa produtora copie corretamente o parâmetro de criação antes de o laço do `for` avançar (evitando que todas enxerguem o mesmo valor de `i`).

## Componentes e Recursos Utilizados

- Placa: ESP32 DevKit (env: `esp32doit-devkit-v1`).
- Framework: Arduino (sobre FreeRTOS nativo do ESP32).
- FreeRTOS API: `xTaskCreatePinnedToCore`, `xSemaphoreCreateCounting`, `xSemaphoreTake`, `xSemaphoreGive`, `vTaskDelay`, etc.
- Hardware:
  - 3 LEDs (produção, consumo, buffer cheio)
  - 1 botão (início)
  - Interface Serial (115200 baud)

## Fluxo de Execução

1. Inicialização de Serial, semáforos e pinos.
2. Aguardar o usuário pressionar e soltar o botão de início.
3. Criar tarefas produtoras (uma para cada índice). Cada produtora:
   - Aguarda espaço (`sem_empty`).
   - Entra no mutex, escreve valor, atualiza índice e contador.
   - Sinaliza "cheio" se atingir capacidade.
   - Pisca LED de produção.
   - Libera `sem_filled`.
4. Criar tarefas consumidoras. Cada consumidora:
   - Aguarda item (`sem_filled`).
   - Entra no mutex, lê item, atualiza índice e contador.
   - Pisca LED de consumo.
   - Libera `sem_empty`.
5. Quando uma produtora termina suas 3 gravações, ela se deleta (`vTaskDelete(NULL)`). Consumidores continuam enquanto houver itens.

## Mapeamento de Pinos (padrão do código)

| Função                  | Pino ESP32 |
| ----------------------- | ---------- |
| LED Produção            | GPIO2      |
| LED Consumo             | GPIO14     |
| LED Buffer Cheio        | GPIO27     |
| Botão Start (ativo LOW) | GPIO33     |

Ajuste conforme seu hardware. Certifique-se de adicionar resistores quando necessário (botão e LEDs se não houverem embarcados).

## Ajustes no `platformio.ini`

Arquivo atual:

```ini
[env:esp32doit-devkit-v1]
platform = espressif32
board = esp32doit-devkit-v1
framework = arduino
monitor_speed = 115200
```

## Como Compilar e Fazer Upload

Na raiz do projeto (onde está `platformio.ini`):

```bash
pio run
pio run -t upload
```

Ou use os botões (Check / Arrow) da extensão PlatformIO no VS Code.

## Como Monitorar a Saída Serial

```bash
pio device monitor
```

Ou no VS Code: PlatformIO > Serial Monitor. Ajuste baud (115200) se mudar a configuração.

Você deve ver algo como:

```
---FreeRTOS Semaphore Solution---
Press the start button to begin...
---Producer---
0
---Producer---
1
... (eventos alternando com consumidores) ...
---Consumer---
0
Full buffer!
```

## Explicação das Tarefas FreeRTOS

- Producer (`producer`): produz `num_writes` vezes o índice recebido, respeitando disponibilidade (`sem_empty`) e protegendo região crítica via `mutex`.
- Consumer (`consumer`): consome indefinidamente, aguardando itens (`sem_filled`), atualizando índices e contador.
- Coordenação de parâmetros: `bin_sem` garante que o valor de `i` usado pela produtora seja capturado antes de ser modificado pelo loop no `setup`.
- Buffer cheio: estado detectado quando `buf_count >= BUF_SIZE` e ainda não notificado; aciona LED e mensagem.

## Referências

- Digikey: https://www.digikey.com/en/maker/projects/introduction-to-rtos-solution-to-part-7-freertos-semaphore-example/
- PlatformIO: https://platformio.org/
- FreeRTOS API: https://www.freertos.org/a00106.html
- Espressif: https://docs.espressif.com/projects/esp-idf/en/v4.3/esp32/api-reference/system/freertos.html
