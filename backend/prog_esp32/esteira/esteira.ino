/*PROJETO: Automação de Esteira Seletora Industrial com ESP32*/

#include <WiFi.h>
#include <HTTPClient.h>
#include <ESP32Servo.h>

const char* ssid     = "NOME_WIFI";
const char* password = "SENHA_WIFI";

const char* serverUrl = "http://x.x.x.x:3000/peca/esp32";

#define PIN_FOTOELETRICO  23 // Sensor fotoelétrico E18
#define PIN_MOTOR_ESTEIRA 27 // L298N IN1
#define PIN_MOTOR_IN2     32 // L298N IN2

// Servos
#define PIN_SERVO_VERMELHO 16 // Servo 1
#define PIN_SERVO_VERDE    17 // Servo 2

// Sensor de cor
#define S0 15
#define S1 33
#define S2 5
#define S3 4
#define sensorOut 19
#define PIN_LED_COR 18 // LED do sensor de cor
#define TEMPO_MAX_PULSO 20000 // 20 ms

Servo servoVermelho;
Servo servoVerde;

// Ângulos dos servos
const int SERVO_POS_REPOUSO = 0;   // recolhido
const int SERVO_POS_EMPURRAR = 90; // empurrando

// ===== VARIÁVEIS =====
unsigned long tempoUltimaPeca = 0;
const unsigned long TIMEOUT_ESTEIRA = 10000; // 10 segundos
bool esteiraLigada = false;

bool pecaNoSensorFoto = false;

// ===== FUNÇÕES =====
void conectarWiFi();
void verificarFotoeletrico();
void verificarTimeoutEsteira();
String identificarCorPeça();
void acionarSeletoraEEnviar(String cor);
void enviarParaBackend(String cor);

// ===== SETUP =====
void setup() {
  Serial.begin(115200);
  Serial.println("\n--- Iniciando Sistema da Esteira Seletora Industrial ---");

  // Pinos
  pinMode(PIN_FOTOELETRICO, INPUT);
  pinMode(PIN_MOTOR_ESTEIRA, OUTPUT);
  digitalWrite(PIN_MOTOR_ESTEIRA, LOW);
  pinMode(PIN_MOTOR_IN2, OUTPUT);
  digitalWrite(PIN_MOTOR_IN2, LOW);

  // Sensor de cor
  pinMode(S0, OUTPUT);
  pinMode(S1, OUTPUT);
  pinMode(S2, OUTPUT);
  pinMode(S3, OUTPUT);
  pinMode(sensorOut, INPUT);
  pinMode(PIN_LED_COR, OUTPUT);
  digitalWrite(PIN_LED_COR, HIGH);

  // Sensor de cor em 20%
  digitalWrite(S0, HIGH);
  digitalWrite(S1, LOW);

  // Servos
  ESP32PWM::allocateTimer(0);
  ESP32PWM::allocateTimer(1);
  servoVermelho.setPeriodHertz(50);
  servoVerde.setPeriodHertz(50);
  
  servoVermelho.attach(PIN_SERVO_VERMELHO, 500, 2400);
  servoVerde.attach(PIN_SERVO_VERDE, 500, 2400);

  servoVermelho.write(SERVO_POS_REPOUSO);
  servoVerde.write(SERVO_POS_REPOUSO);

  // Wi-Fi
  conectarWiFi();
}

// ===== LOOP =====
void loop() {
  verificarFotoeletrico();

  verificarTimeoutEsteira();

  if (esteiraLigada) {
    String cor = identificarCorPeça();
    if (cor != "NENHUMA") {
      acionarSeletoraEEnviar(cor);
    }
  }

  delay(50);
}

// ===== FUNÇÕES =====

// Conecta no Wi-Fi
void conectarWiFi() {
  Serial.print("Conectando ao Wi-Fi ");
  Serial.print(ssid);
  WiFi.begin(ssid, password);

  int tentativas = 0;
  while (WiFi.status() != WL_CONNECTED && tentativas < 30) {
    delay(500);
    Serial.print(".");
    tentativas++;
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\n[Wi-Fi] Conectado com Sucesso!");
    Serial.print("[Wi-Fi] Endereço IP do ESP32: ");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println("\n[Wi-Fi] Falha ao conectar no Wi-Fi. Verifique SSID e Senha.");
  }
}

// Liga a esteira quando chega uma peça
void verificarFotoeletrico() {
  bool leitura = (digitalRead(PIN_FOTOELETRICO) == LOW);

  if (leitura && !pecaNoSensorFoto) {
    pecaNoSensorFoto = true;
    tempoUltimaPeca = millis();

    if (!esteiraLigada) {
      esteiraLigada = true;
      digitalWrite(PIN_MOTOR_ESTEIRA, HIGH);
      Serial.println("\n[ESTEIRA] Peça detectada no fotoelétrico! Esteira LIGADA.");
    } else {
      Serial.println("[ESTEIRA] Nova peça detectada! Temporizador de 10s REINICIADO.");
    }
  } else if (!leitura && pecaNoSensorFoto) {
    pecaNoSensorFoto = false;
  }
}

// Desliga depois de 10 segundos sem peça
void verificarTimeoutEsteira() {
  if (esteiraLigada && (millis() - tempoUltimaPeca >= TIMEOUT_ESTEIRA)) {
    esteiraLigada = false;
    digitalWrite(PIN_MOTOR_ESTEIRA, LOW);
    Serial.println("\n[ESTEIRA] Nenhuma peça passou nos últimos 10 segundos. Esteira DESLIGADA.");
  }
}

// Lê a cor da peça
String identificarCorPeça() {
  // Vermelho
  digitalWrite(S2, LOW);
  digitalWrite(S3, LOW);
  int red = pulseIn(sensorOut, LOW, TEMPO_MAX_PULSO);
  delay(10);

  // Verde
  digitalWrite(S2, HIGH);
  digitalWrite(S3, HIGH);
  int green = pulseIn(sensorOut, LOW, TEMPO_MAX_PULSO);
  delay(10);

  // Azul
  digitalWrite(S2, LOW);
  digitalWrite(S3, HIGH);
  int blue = pulseIn(sensorOut, LOW, TEMPO_MAX_PULSO);
  delay(10);

  // Valores para calibrar
  if (red > 0 && red < 80 && green > 100 && blue > 80) {
    return "Vermelho";
  } else if (green > 0 && green < 90 && red > 90 && blue > 90) {
    return "Verde";
  } else if (blue > 0 && blue < 80 && red > 80 && green > 80) {
    return "Azul";
  }

  return "NENHUMA";
}

// Separa a peça e envia para o backend
void acionarSeletoraEEnviar(String cor) {
  Serial.print("[SELETORA] Processando peça de cor: ");
  Serial.println(cor);

  if (cor == "Vermelho") {
    servoVermelho.write(SERVO_POS_EMPURRAR);
    delay(800);
    servoVermelho.write(SERVO_POS_REPOUSO);
  } else if (cor == "Verde") {
    servoVerde.write(SERVO_POS_EMPURRAR);
    delay(800);
    servoVerde.write(SERVO_POS_REPOUSO);
  } else if (cor == "Azul") {
    Serial.println("[SELETORA] Peça azul identificada. Passando direto!");
    delay(500);
  }

  enviarParaBackend(cor);

  delay(1500);
}

// Envia para o backend
void enviarParaBackend(String cor) {
  if (WiFi.status() == WL_CONNECTED) {
    HTTPClient http;
    
    http.setConnectTimeout(3000);
    http.setTimeout(3000);
    http.begin(serverUrl);
    http.addHeader("Content-Type", "application/json");

    String jsonBody = "{\"cor\":\"" + cor + "\",\"nome\":\"Bloco " + cor + "\",\"tipo\":\"Caixa\",\"quantidade\":1}";

    Serial.print("[HTTP] Enviando requisição para: ");
    Serial.println(serverUrl);
    Serial.print("[HTTP] Payload: ");
    Serial.println(jsonBody);

    int httpCode = http.POST(jsonBody);

    if (httpCode == 200 || httpCode == 201) {
      String payload = http.getString();
      Serial.printf("[HTTP] Sucesso! Código HTTP: %d\n", httpCode);
      Serial.println("[HTTP] Resposta do Servidor: " + payload);
    } else if (httpCode > 0) {
      Serial.printf("[HTTP] O servidor respondeu com erro. Código HTTP: %d\n", httpCode);
    } else {
      Serial.printf("[HTTP] Erro no envio POST. Código: %s\n", http.errorToString(httpCode).c_str());
    }

    http.end();
  } else {
    Serial.println("[HTTP] Erro: Conexão Wi-Fi perdida!");
    conectarWiFi();
  }
}
