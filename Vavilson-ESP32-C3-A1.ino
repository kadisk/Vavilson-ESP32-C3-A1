#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <SparkFun_ENS160.h>
#include <Adafruit_AHTX0.h>
#include <FluxGarage_RoboEyes.h>

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET    -1
#define SCREEN_ADDRESS 0x3C

// Pino do LDR
#define LDR_PIN A3

// Pinos dos LEDs
#define LED_AZUL_PIN 5
#define LED_VERMELHO_PIN 7
#define LED_VERDE_PIN 6
#define LED_BRANCO_PIN 10

// Pino do buzzer
#define BUZZER_PIN 4

// Instâncias dos sensores
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);
SparkFun_ENS160 ens160;
Adafruit_AHTX0 aht21;
RoboEyes<Adafruit_SSD1306> eyes(display);

// Variáveis para LDR
int ldrValue = 0;

// Variáveis para timing
unsigned long lastSerialOutput = 0;
const long SERIAL_INTERVAL = 1000;
unsigned long lastSensorRead = 0;
const long SENSOR_INTERVAL = 2000;

// Variáveis para ENS160 e AHT21
int aqi = 0;
float tvoc = 0.0;
float eco2 = 0.0;
float temperature = 0.0;
float humidity = 0.0;
bool ens160Connected = false;
bool aht21Connected = false;

// Eventos para o AHT21
sensors_event_t humidity_event, temp_event;

// Modo de operação
bool eyesActive = true;
unsigned long modeStartTime = 0;
const long EYES_DURATION = 20000; // 20 segundos de olhos
const long SENSORS_DURATION = 10000; // 10 segundos de sensores

// Variáveis para controle dos olhos
unsigned long lastMoodChange = 0;
const long MOOD_CHANGE_INTERVAL = 2500; // Muda humor a cada 2.5 segundos
int currentMood = 0;
const int TOTAL_MOODS = 8; // Total de expressões
unsigned long lastEyeMovement = 0;
const long EYE_MOVEMENT_INTERVAL = 1500; // Movimento dos olhos a cada 1.5 segundos
unsigned long lastSpecialEffect = 0;
const long EFFECT_INTERVAL = 4000; // Efeitos especiais a cada 4 segundos

void setup() {
  Serial.begin(115200);
  Wire.begin(8, 9);

  // Configura o pino do LDR como entrada
  pinMode(LDR_PIN, INPUT);
  
  // Configura os pinos dos LEDs como saída
  pinMode(LED_AZUL_PIN, OUTPUT);
  pinMode(LED_VERDE_PIN, OUTPUT);
  pinMode(LED_VERMELHO_PIN, OUTPUT);
  pinMode(LED_BRANCO_PIN, OUTPUT);
  
  // Configura o pino do buzzer como saída
  pinMode(BUZZER_PIN, OUTPUT);
  
  // Inicializa todos os LEDs como desligados
  digitalWrite(LED_AZUL_PIN, LOW);
  digitalWrite(LED_VERDE_PIN, LOW);
  digitalWrite(LED_VERMELHO_PIN, LOW);
  digitalWrite(LED_BRANCO_PIN, LOW);
  
  // Desliga o buzzer
  noTone(BUZZER_PIN);

  // Inicializa o display OLED
  if (!display.begin(SSD1306_SWITCHCAPVCC, SCREEN_ADDRESS)) {
    Serial.println("Falha ao inicializar SSD1306");
    for (;;);
  }

  display.setRotation(2); // Rotação de 180 graus

  // Inicializa os olhos do robô
  eyes.begin(SCREEN_WIDTH, SCREEN_HEIGHT, 30);
  eyes.setDisplayColors(0, 1);
  eyes.setWidth(30, 30);
  eyes.setHeight(30, 30);
  eyes.setBorderradius(8, 8);
  eyes.setSpacebetween(10);
  eyes.setCyclops(false);
  eyes.setAutoblinker(true, 2, 1); // Piscar automático mais frequente

  // Inicializa o ENS160
  if (ens160.begin(0x53)) {
    ens160Connected = true;
    ens160.setOperatingMode(SFE_ENS160_STANDARD);
    Serial.println("ENS160 inicializado com sucesso");
  } else {
    Serial.println("ENS160 não encontrado");
  }

  // Inicializa o AHT21
  if (aht21.begin()) {
    aht21Connected = true;
    Serial.println("AHT21 inicializado com sucesso");
  } else {
    Serial.println("AHT21 não encontrado");
  }

  Serial.println("Sistema Iniciado - Ciclo 20s Olhos / 10s Sensores");
  Serial.println("Modo,TempoRestante,AQI,TVOC(ppb),eCO2(ppm),Temp(C),Umidade(%),LDR");
  
  modeStartTime = millis(); // Inicia com os olhos
  playStartupTune();
}

void loop() {
  // Verifica se precisa alternar entre modos
  unsigned long currentTime = millis();
  unsigned long elapsedTime = currentTime - modeStartTime;
  
  if (eyesActive && elapsedTime >= EYES_DURATION) {
    // Termina modo olhos, inicia modo sensores
    eyesActive = false;
    modeStartTime = currentTime;
    clearDisplay();
    playModeChangeTune(false);
  } 
  else if (!eyesActive && elapsedTime >= SENSORS_DURATION) {
    // Termina modo sensores, inicia modo olhos
    eyesActive = true;
    modeStartTime = currentTime;
    playModeChangeTune(true);
  }
  
  // Executa o modo atual
  if (eyesActive) {
    runEyesMode();
  } else {
    runSensorsMode();
  }
  
  // Exibe dados na serial
  if (currentTime - lastSerialOutput >= SERIAL_INTERVAL) {
    printSerialData();
    lastSerialOutput = currentTime;
  }
  
  delay(50);
}

void runEyesMode() {
  controlLEDsRandom(); // Controle aleatório dos LEDs
  controlEyes();
  eyes.update();
}

void runSensorsMode() {
  // Lê sensores a cada intervalo
  if (millis() - lastSensorRead >= SENSOR_INTERVAL) {
    readENS160();
    readAHT21();
    readLDR();
    lastSensorRead = millis();
  }
  
  // Mostra dados dos sensores no display
  displaySensorsData();
}

void controlEyes() {
  unsigned long currentTime = millis();
  
  // Muda o humor periodicamente
  if (currentTime - lastMoodChange >= MOOD_CHANGE_INTERVAL) {
    lastMoodChange = currentTime;
    changeMood();
  }
  
  // Movimenta os olhos periodicamente
  if (currentTime - lastEyeMovement >= EYE_MOVEMENT_INTERVAL) {
    lastEyeMovement = currentTime;
    moveEyes();
  }
  
  // Efeitos especiais periódicos
  if (currentTime - lastSpecialEffect >= EFFECT_INTERVAL) {
    lastSpecialEffect = currentTime;
    triggerSpecialEffect();
  }
}

void changeMood() {
  currentMood = (currentMood + 1) % TOTAL_MOODS;
  
  switch (currentMood) {
    case 0: // Feliz
      eyes.setMood(HAPPY);
      eyes.setCuriosity(true);
      happyLEDs();
      tone(BUZZER_PIN, 523, 150); // Dó agudo
      break;
      
    case 1: // Bravo
      eyes.setMood(ANGRY);
      angryLEDs();
      tone(BUZZER_PIN, 196, 200); // Sol grave
      break;
      
    case 2: // Cansado
      eyes.setMood(TIRED);
      tiredLEDs();
      break;
      
    case 3: // Neutro
      eyes.setMood(DEFAULT);
      eyes.setCuriosity(false);
      neutralLEDs();
      break;
      
    case 4: // Surpreso (personalizado)
      eyes.setMood(DEFAULT);
      eyes.setCuriosity(true);
      surprisedLEDs();
      tone(BUZZER_PIN, 440, 100); // Lá
      break;
      
    case 5: // Amoroso
      eyes.setMood(HAPPY);
      lovingLEDs();
      tone(BUZZER_PIN, 330, 150); // Mi
      delay(100);
      tone(BUZZER_PIN, 392, 200); // Sol
      break;
      
    case 6: // Confuso
      eyes.anim_confused();
      confusedLEDs();
      break;
      
    case 7: // Risonho
      eyes.anim_laugh();
      laughLEDs();
      break;
  }
}

void moveEyes() {
  // Movimentos oculares variados
  switch (random(6)) {
    case 0:
      eyes.setPosition(DEFAULT); // Centro
      break;
    case 1:
      eyes.setPosition(N); // Cima
      digitalWrite(LED_BRANCO_PIN, HIGH);
      delay(200);
      digitalWrite(LED_BRANCO_PIN, LOW);
      break;
    case 2:
      eyes.setPosition(E); // Direita
      digitalWrite(LED_VERDE_PIN, HIGH);
      delay(200);
      digitalWrite(LED_VERDE_PIN, LOW);
      break;
    case 3:
      eyes.setPosition(W); // Esquerda
      digitalWrite(LED_VERMELHO_PIN, HIGH);
      delay(200);
      digitalWrite(LED_VERMELHO_PIN, LOW);
      break;
    case 4:
      eyes.setPosition(S); // Baixo
      digitalWrite(LED_AZUL_PIN, HIGH);
      delay(200);
      digitalWrite(LED_AZUL_PIN, LOW);
      break;
    case 5:
      // Movimento aleatório
      eyes.setPosition(random(1, 9));
      break;
  }
}

void triggerSpecialEffect() {
  switch (random(4)) {
    case 0:
      eyes.setHFlicker(true, random(2, 6)); // Tremor horizontal
      delay(800);
      eyes.setHFlicker(false, 0);
      break;
    case 1:
      eyes.setVFlicker(true, random(3, 8)); // Tremor vertical
      delay(800);
      eyes.setVFlicker(false, 0);
      break;
    case 2:
      eyes.setSweat(true); // Suor
      delay(1200);
      eyes.setSweat(false);
      break;
    case 3:
      eyes.setIdleMode(true, 1, 1); // Modo idle
      delay(1000);
      eyes.setIdleMode(false);
      break;
  }
}

// Funções de efeitos de LED para cada humor
void happyLEDs() {
  for (int i = 0; i < 5; i++) {
    digitalWrite(LED_VERDE_PIN, HIGH);
    digitalWrite(LED_BRANCO_PIN, HIGH);
    delay(100);
    digitalWrite(LED_VERDE_PIN, LOW);
    digitalWrite(LED_BRANCO_PIN, LOW);
    digitalWrite(LED_VERMELHO_PIN, HIGH);
    digitalWrite(LED_AZUL_PIN, HIGH);
    delay(100);
    digitalWrite(LED_VERMELHO_PIN, LOW);
    digitalWrite(LED_AZUL_PIN, LOW);
  }
}

void angryLEDs() {
  for (int i = 0; i < 3; i++) {
    digitalWrite(LED_VERMELHO_PIN, HIGH);
    tone(BUZZER_PIN, 196, 100);
    delay(150);
    digitalWrite(LED_VERMELHO_PIN, LOW);
    delay(150);
  }
}

void tiredLEDs() {
  analogWrite(LED_AZUL_PIN, 50);
  delay(1000);
  analogWrite(LED_AZUL_PIN, 0);
}

void neutralLEDs() {
  // Todos os LEDs apagados para neutro
  digitalWrite(LED_VERMELHO_PIN, LOW);
  digitalWrite(LED_VERDE_PIN, LOW);
  digitalWrite(LED_AZUL_PIN, LOW);
  digitalWrite(LED_BRANCO_PIN, LOW);
}

void surprisedLEDs() {
  for (int i = 5; i <= 10; i++) {
    if (i != 8 && i != 9) digitalWrite(i, HIGH);
  }
  delay(300);
  for (int i = 5; i <= 10; i++) {
    if (i != 8 && i != 9) digitalWrite(i, LOW);
  }
}

void lovingLEDs() {
  for (int i = 0; i < 2; i++) {
    digitalWrite(LED_VERMELHO_PIN, HIGH);
    delay(200);
    digitalWrite(LED_VERMELHO_PIN, LOW);
    delay(100);
  }
}

void confusedLEDs() {
  for (int i = 0; i < 4; i++) {
    digitalWrite(LED_AZUL_PIN, HIGH);
    digitalWrite(LED_VERMELHO_PIN, HIGH);
    delay(150);
    digitalWrite(LED_AZUL_PIN, LOW);
    digitalWrite(LED_VERMELHO_PIN, LOW);
    delay(150);
  }
}

void laughLEDs() {
  for (int i = 0; i < 3; i++) {
    digitalWrite(LED_VERDE_PIN, HIGH);
    digitalWrite(LED_BRANCO_PIN, HIGH);
    tone(BUZZER_PIN, 392, 100);
    delay(120);
    digitalWrite(LED_VERDE_PIN, LOW);
    digitalWrite(LED_BRANCO_PIN, LOW);
    delay(120);
  }
}

// Novo controle aleatório dos LEDs
void controlLEDsRandom() {
  // Desliga todos os LEDs primeiro
  digitalWrite(LED_AZUL_PIN, LOW);
  digitalWrite(LED_VERDE_PIN, LOW);
  digitalWrite(LED_VERMELHO_PIN, LOW);
  digitalWrite(LED_BRANCO_PIN, LOW);
  
  // Acende um LED aleatório
  switch (random(4)) {
    case 0:
      digitalWrite(LED_AZUL_PIN, HIGH);
      break;
    case 1:
      digitalWrite(LED_VERDE_PIN, HIGH);
      break;
    case 2:
      digitalWrite(LED_VERMELHO_PIN, HIGH);
      break;
    case 3:
      digitalWrite(LED_BRANCO_PIN, HIGH);
      break;
  }
}

void displaySensorsData() {
  display.clearDisplay();
  
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  
  // Título
  display.setCursor(0, 0);
  display.print("SENSORES AMBIENTE");
  
  // Linha separadora
  display.drawLine(0, 10, 128, 10, SSD1306_WHITE);
  
  if (ens160Connected) {
    // Qualidade do Ar
    display.setCursor(0, 15);
    display.print("AQI: ");
    display.print(aqi);
    display.print(" (");
    display.print(getAQIString(aqi));
    display.print(")");
    
    // TVOC
    display.setCursor(0, 25);
    display.print("TVOC: ");
    display.print(tvoc, 0);
    display.print(" ppb");
    
    // eCO2
    display.setCursor(0, 35);
    display.print("eCO2: ");
    display.print(eco2, 0);
    display.print(" ppm");
  } else {
    display.setCursor(0, 20);
    display.print("ENS160 NAO CONECTADO");
  }
  
  if (aht21Connected) {
    // Temperatura e Umidade
    display.setCursor(0, 45);
    display.print("Temp: ");
    display.print(temperature, 1);
    display.print("C");
    
    display.setCursor(64, 45);
    display.print("Umid: ");
    display.print(humidity, 1);
    display.print("%");
  }
  
  // Valor do LDR
  display.setCursor(0, 55);
  display.print("Luz: ");
  display.print(map(ldrValue, 0, 4095, 0, 100));
  display.print("%");
  
  display.display();
}

void clearDisplay() {
  display.clearDisplay();
  display.display();
}

void playStartupTune() {
  tone(BUZZER_PIN, 523, 200); // Dó agudo
  delay(250);
  tone(BUZZER_PIN, 659, 300); // Mi
  delay(350);
  tone(BUZZER_PIN, 784, 400); // Sol
  delay(450);
}

void playModeChangeTune(bool toEyes) {
  if (toEyes) {
    tone(BUZZER_PIN, 392, 150); // Sol
    delay(200);
    tone(BUZZER_PIN, 523, 200); // Dó agudo
  } else {
    tone(BUZZER_PIN, 523, 150); // Dó agudo
    delay(200);
    tone(BUZZER_PIN, 392, 200); // Sol
  }
}

void readLDR() {
  ldrValue = analogRead(LDR_PIN);
}

void readENS160() {
  if (ens160Connected && ens160.checkDataStatus()) {
    aqi = ens160.getAQI();
    tvoc = ens160.getTVOC();
    eco2 = ens160.getECO2();
  }
}

void readAHT21() {
  if (aht21Connected) {
    aht21.getEvent(&humidity_event, &temp_event);
    temperature = temp_event.temperature;
    humidity = humidity_event.relative_humidity;
  }
}

String getAQIString(int aqiValue) {
  switch (aqiValue) {
    case 1: return "Excelente";
    case 2: return "Boa";
    case 3: return "Moderada";
    case 4: return "Pobre";
    case 5: return "Ruim";
    default: return "Desconhecido";
  }
}

void printSerialData() {
  unsigned long remainingTime = eyesActive ? 
    (EYES_DURATION - (millis() - modeStartTime)) / 1000 :
    (SENSORS_DURATION - (millis() - modeStartTime)) / 1000;
  
  Serial.print(eyesActive ? "OLHOS" : "SENSORES");
  Serial.print(",");
  Serial.print(remainingTime);
  Serial.print("s,");
  Serial.print(aqi);
  Serial.print(",");
  Serial.print(tvoc, 0);
  Serial.print(",");
  Serial.print(eco2, 0);
  Serial.print(",");
  Serial.print(temperature, 1);
  Serial.print(",");
  Serial.print(humidity, 1);
  Serial.print(",");
  Serial.println(ldrValue);
}