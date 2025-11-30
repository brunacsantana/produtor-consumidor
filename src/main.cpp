// Produtor/Consumidor com FreeRTOS
// Descrição do comportamento desejado: cada número (0..4) deve ser produzido 3 vezes e consumido exatamente 3 vezes

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/semphr.h>

// Seleção de core para ESP32
#if CONFIG_FREERTOS_UNICORE
static const BaseType_t app_cpu = 0;
#else
static const BaseType_t app_cpu = 1;
#endif

enum
{
  BUF_SIZE = 5
};

static const int num_prod_tasks = 5;
static const int num_cons_tasks = 2;
static const int num_writes = 3;

const int PROD_LED_PIN = 2;
const int CONS_LED_PIN = 14;
const int FULL_LED_PIN = 27;

const int START_BUTTON_PIN = 33;
const int TASK_START_DELAY_MS = 500;

static bool full_notified = false;

static int buf_count = 0;

static int buf[BUF_SIZE];
static int head = 0;
static int tail = 0;
static SemaphoreHandle_t bin_sem;
static SemaphoreHandle_t mutex;
static SemaphoreHandle_t sem_empty;
static SemaphoreHandle_t sem_filled;

// Função da task produtora
void producer(void *parameters)
{

  // Copia o parâmetro passado para uma variável local
  int num = *(int *)parameters; // Interpreta o ponteiro como int*

  // Libera o semáforo binário para sinalizar que parâmetro foi lido
  xSemaphoreGive(bin_sem);

  // Laço que escreve no buffer num_writes vezes
  for (int i = 0; i < num_writes; i++)
  {

    // Aguarda até existir um espaço vazio
    xSemaphoreTake(sem_empty, portMAX_DELAY);

    // Entra na seção crítica protegida pelo mutex
    xSemaphoreTake(mutex, portMAX_DELAY);
    buf[head] = num;              // Escreve o número da tarefa na posição head
    head = (head + 1) % BUF_SIZE; // Avança head de forma circular
    buf_count++;                  // Incrementa contador de itens no buffer
    Serial.println("---Producer---");
    Serial.println(num);

    // Verifica, dentro do mutex, se o buffer ficou cheio
    bool notify = false; // Variável local para controlar notificação fora do mutex
    if (!full_notified && buf_count >= BUF_SIZE)
    {
      full_notified = true;
      notify = true; // Sinaliza que deve notificar fora do mutex
    }

    // Pisca LED de produção para indicar evento
    digitalWrite(PROD_LED_PIN, HIGH);
    vTaskDelay(500 / portTICK_PERIOD_MS);
    digitalWrite(PROD_LED_PIN, LOW);
    vTaskDelay(100 / portTICK_PERIOD_MS);
    xSemaphoreGive(mutex); // Sai da seção crítica liberando o mutex

    // Se ficou cheio, notifica e pisca LED especial
    if (notify)
    {
      xSemaphoreTake(mutex, portMAX_DELAY); // Reentra no mutex para prints/leds protegidos
      Serial.println("Full buffer!");
      digitalWrite(FULL_LED_PIN, HIGH);
      vTaskDelay(500 / portTICK_PERIOD_MS);
      digitalWrite(FULL_LED_PIN, LOW);
      vTaskDelay(100 / portTICK_PERIOD_MS);
      xSemaphoreGive(mutex); // Libera o mutex
    }

    // Libera o semáforo de preenchidos para avisar consumidores
    xSemaphoreGive(sem_filled);
  }

  // Deleta a própria tarefa quando terminar
  vTaskDelete(NULL);
}

// Função da task consumidora
void consumer(void *parameters)
{

  int val;

  // Laço infinito de consumo
  while (1)
  {

    // Aguarda até haver ao menos um item preenchido
    xSemaphoreTake(sem_filled, portMAX_DELAY);

    // Entra na seção crítica para acessar o buffer com segurança
    xSemaphoreTake(mutex, portMAX_DELAY);
    val = buf[tail];              // Lê o valor na posição tail
    tail = (tail + 1) % BUF_SIZE; // Avança tail de forma circular
    buf_count--;                  // Decrementa contador de itens no buffer
    Serial.println("---Consumer---");
    Serial.println(val);

    // Pisca LED de consumo para indicar evento
    digitalWrite(CONS_LED_PIN, HIGH);
    vTaskDelay(500 / portTICK_PERIOD_MS);
    digitalWrite(CONS_LED_PIN, LOW);
    vTaskDelay(100 / portTICK_PERIOD_MS);
    xSemaphoreGive(mutex); // Sai da seção crítica liberando o mutex

    // Sinaliza produtores que há um espaço livre
    xSemaphoreGive(sem_empty);
  }
}

void setup()
{

  char task_name[12]; // Buffer para nome das tarefas

  // Inicializa a comunicação serial
  Serial.begin(115200); // Define baud rate para 115200

  // Pequeno delay para não perder mensagens iniciais
  vTaskDelay(1000 / portTICK_PERIOD_MS);
  Serial.println();
  Serial.println("---FreeRTOS Semaphore Solution---");

  // Cria os semáforos e mutex necessários
  bin_sem = xSemaphoreCreateBinary();
  mutex = xSemaphoreCreateMutex();
  sem_empty = xSemaphoreCreateCounting(BUF_SIZE, BUF_SIZE);
  sem_filled = xSemaphoreCreateCounting(BUF_SIZE, 0);

  // Configura pinos de saída dos LEDs
  pinMode(PROD_LED_PIN, OUTPUT);
  pinMode(CONS_LED_PIN, OUTPUT);
  pinMode(FULL_LED_PIN, OUTPUT);
  digitalWrite(PROD_LED_PIN, LOW);
  digitalWrite(CONS_LED_PIN, LOW);
  digitalWrite(FULL_LED_PIN, LOW);

  // Configura botão de início com pull-up interno
  pinMode(START_BUTTON_PIN, INPUT_PULLUP);
  Serial.println("Press the start button to begin...");
  // Aguarda pressionar o botão (ativo em LOW)
  while (digitalRead(START_BUTTON_PIN) == HIGH)
  {
    vTaskDelay(10 / portTICK_PERIOD_MS);
  }
  // Debounce (espera liberação do botão)
  vTaskDelay(50 / portTICK_PERIOD_MS);
  while (digitalRead(START_BUTTON_PIN) == LOW)
  {
    vTaskDelay(10 / portTICK_PERIOD_MS);
  }

  // Cria tarefas produtoras e sincroniza leitura do parâmetro
  for (int i = 0; i < num_prod_tasks; i++)
  {
    sprintf(task_name, "Producer %i", i);
    xTaskCreatePinnedToCore(producer,
                            task_name,
                            1024,
                            (void *)&i,
                            1,
                            NULL,
                            app_cpu);
    // Aguarda semáforo binário indicando que o parâmetro foi lido pela tarefa
    xSemaphoreTake(bin_sem, portMAX_DELAY);
  }

  // Cria tarefas consumidoras
  for (int i = 0; i < num_cons_tasks; i++)
  {
    sprintf(task_name, "Consumer %i", i);
    xTaskCreatePinnedToCore(consumer,
                            task_name,
                            1024,
                            NULL,
                            1,
                            NULL,
                            app_cpu);
  }
}

void loop()
{
  // Loop principal vazio que cede CPU para tarefas do FreeRTOS
  vTaskDelay(1000 / portTICK_PERIOD_MS);
}