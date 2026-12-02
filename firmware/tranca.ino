#include <Arduino.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <Keypad.h>
#include <ESP32Servo.h>
#include <WiFi.h>
#include <PubSubClient.h>
#include <Preferences.h>



const char* ssid = "SEU_WIFI";
const char* password = "SUA_SENHA";

const char* mqtt_server = "test.mosquitto.org";
const int mqtt_port = 1883;


const char* topicoStatus = "tranca/status";
const char* topicoEvento = "tranca/evento";
const char* topicoNovaSenha = "tranca/senha/nova";


WiFiClient espClient;
PubSubClient mqttClient(espClient);

unsigned long ultimaTentativaMQTT = 0;


bool estadoAberta = false;


Preferences prefs;
String senhaCorreta = "1234"; 

LiquidCrystal_I2C lcd(0x27, 16, 2);
Servo valvula;

const int pinoServo = 4;
const int ledVerde = 17;
const int ledVermelho = 13;
const int pinoBuzzer = 25;

const byte LINHAS = 4;
const byte COLUNAS = 4;

byte pinoLinhas[LINHAS] = {14, 27, 26, 33};
byte pinoColunas[COLUNAS] = {32, 12, 18, 19};

char teclas[LINHAS][COLUNAS] = {
  {'1', '2', '3', 'A'},
  {'4', '5', '6', 'B'},
  {'7', '8', '9', 'C'},
  {'*', '0', '#', 'D'}
};

Keypad teclado = Keypad(
  makeKeymap(teclas),
  pinoLinhas,
  pinoColunas,
  LINHAS,
  COLUNAS
);

String senhaDigitada = "";
int posicaoSenha = 0;

bool senhaValidada = false;
bool aguardandoFechamento = false;
bool mensagemErro = false;

unsigned long tempoAcao = 0;


void publicarStatus() {
  if (mqttClient.connected()) {

    if (estadoAberta) {
      mqttClient.publish(topicoStatus, "ABERTA", true);
    }
    else {
      mqttClient.publish(topicoStatus, "FECHADA", true);
    }
  }
}

void publicarEvento(const char* evento) {
  if (mqttClient.connected()) {
    mqttClient.publish(topicoEvento, evento);
  }
}

bool senhaValida(const String& s) {
  if (s.length() != 4) return false;
  for (int i = 0; i < 4; i++) {
    if (s[i] < '0' || s[i] > '9') return false;
  }
  return true;
}

void carregarSenha() {
  prefs.begin("tranca", true);            
  String salva = prefs.getString("senha", "1234");
  prefs.end();
  if (senhaValida(salva)) senhaCorreta = salva;
}

void salvarSenha(const String& nova) {
  prefs.begin("tranca", false);           
  prefs.putString("senha", nova);
  prefs.end();
}

void callbackMQTT(char* topic, byte* payload, unsigned int length) {
  if (strcmp(topic, topicoNovaSenha) != 0) return;

  String nova;
  for (unsigned int i = 0; i < length; i++) nova += (char)payload[i];
  nova.trim();

  if (senhaValida(nova)) {
    senhaCorreta = nova;
    salvarSenha(nova);
    Serial.println("Senha alterada via MQTT.");
    publicarEvento("SENHA_ALTERADA");
  }
  else {
    Serial.println("Nova senha invalida recebida via MQTT.");
    publicarEvento("SENHA_INVALIDA");
  }
}

void conectarWiFi() {
  Serial.println("Conectando ao Wi-Fi...");

  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);

  unsigned long inicio = millis();

  while (WiFi.status() != WL_CONNECTED &&
         millis() - inicio < 15000) {
    delay(500);
    Serial.print(".");
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\nWi-Fi conectado!");
    Serial.print("IP: ");
    Serial.println(WiFi.localIP());
  }
  else {
    Serial.println("\nFalha na conexao Wi-Fi.");
  }
}

void reconectarMQTT() {

  if (WiFi.status() != WL_CONNECTED) {
    return;
  }

  if (mqttClient.connected()) {
    return;
  }

  if (millis() - ultimaTentativaMQTT < 5000) {
    return;
  }

  ultimaTentativaMQTT = millis();

  Serial.println("Tentando conectar ao MQTT...");

  String clientId = "ESP32-Tranca-";
  clientId += String((uint32_t)ESP.getEfuseMac(), HEX);

  if (mqttClient.connect(clientId.c_str())) {

    Serial.println("Conectado ao broker MQTT!");

    mqttClient.subscribe(topicoNovaSenha);
    publicarStatus();

  }
  else {
    Serial.print("Falha MQTT. Codigo: ");
    Serial.println(mqttClient.state());
  }
}


void mostrarTelaInicial() {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Insira Senha:");
  lcd.setCursor(0, 1);
  lcd.print("                ");
}

void limparSenha() {
  senhaDigitada = "";
  posicaoSenha = 0;

  lcd.setCursor(0, 1);
  lcd.print("                ");
}

void tocarAcerto() {
  tone(pinoBuzzer, 1046, 180);
}

void tocarErro() {
  tone(pinoBuzzer, 330, 250);
}

void validarSenha() {

  lcd.clear();
  lcd.setCursor(0, 0);

  if (senhaDigitada == senhaCorreta) {

    lcd.print("Correto!");
    Serial.println("Senha Correta!");

    digitalWrite(ledVerde, HIGH);
    tocarAcerto();

    valvula.write(90);

    estadoAberta = true;

    publicarStatus();
    publicarEvento("ACESSO_LIBERADO");

    senhaValidada = true;
    aguardandoFechamento = true;

    tempoAcao = millis();

  }
  else {

    lcd.print("Incorreto!");
    Serial.println("Senha Incorreta!");

    digitalWrite(ledVermelho, HIGH);
    tocarErro();

    valvula.write(0);

    publicarEvento("ACESSO_NEGADO");

    mensagemErro = true;
    tempoAcao = millis();
  }

  limparSenha();
}


void setup() {

  Serial.begin(115200);

  Wire.begin(21, 22);

  lcd.init();
  lcd.backlight();

  mostrarTelaInicial();

  pinMode(ledVerde, OUTPUT);
  pinMode(ledVermelho, OUTPUT);

  digitalWrite(ledVerde, LOW);
  digitalWrite(ledVermelho, LOW);

  pinMode(pinoBuzzer, OUTPUT);

  valvula.setPeriodHertz(50);
  valvula.attach(pinoServo, 500, 2400);
  valvula.write(0);

  estadoAberta = false;

  carregarSenha();

  mqttClient.setServer(mqtt_server, mqtt_port);
  mqttClient.setCallback(callbackMQTT);

  conectarWiFi();

  Serial.println("ES32Lab pronto!");
  Serial.println("Digite a senha:");
}


void loop() {

  if (WiFi.status() == WL_CONNECTED) {
    if (!mqttClient.connected()) {
      reconectarMQTT();
    }

    mqttClient.loop();
  }


  if (aguardandoFechamento) {

    if (millis() - tempoAcao >= 5500) {

      valvula.write(0);

      digitalWrite(ledVerde, LOW);

      estadoAberta = false;

      publicarStatus();

      aguardandoFechamento = false;
      senhaValidada = false;

      mostrarTelaInicial();

      Serial.println("Valvula fechada.");
      Serial.println("Digite a senha:");
    }

    return;
  }

  if (mensagemErro) {

    if (millis() - tempoAcao >= 1500) {

      digitalWrite(ledVermelho, LOW);

      mensagemErro = false;

      mostrarTelaInicial();

      Serial.println("Digite a senha:");
    }

    return;
  }

  char teclaAtual = teclado.getKey();

  if (teclaAtual == NO_KEY) {
    return;
  }

  if (teclaAtual >= '0' && teclaAtual <= '9') {

    if (posicaoSenha < 4) {

      senhaDigitada += teclaAtual;

      posicaoSenha++;

      lcd.setCursor(0, 1);
      lcd.print("                ");

      lcd.setCursor(0, 1);
      lcd.print(senhaDigitada);
    }
  }

  else if (teclaAtual == '#') {
    validarSenha();
  }

  else if (teclaAtual == '*') {

    limparSenha();

    Serial.println("Senha apagada.");
  }
}
