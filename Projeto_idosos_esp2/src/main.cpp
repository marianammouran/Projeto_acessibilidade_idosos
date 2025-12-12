#include <Arduino.h>
#include <WiFi.h>
#include <ArduinoJson.h>
#include <PubSubClient.h>
#include <LiquidCrystal_I2C.h>
#include <Wire.h>               
#include <Adafruit_MPU6050.h>
#include <Adafruit_Sensor.h>
#include "internet.h"

#define pinGas 33
#define buzzer 18
#define pinLed 4

const char *mqtt_server = "broker.hivemq.com";
const int mqtt_port = 1883;

const char *mqtt_client_id = "senai134_esp_brunotp";
const char *mqtt_topic_sub = "senai134/projeto/idosos";
const char *mqtt_topic_pub = "senai134/projeto/idosos";

WiFiClient espClient;
PubSubClient client(espClient);
LiquidCrystal_I2C lcd(0x27,20,4);
Adafruit_MPU6050 mpu;
sensors_event_t a, g, t;

unsigned long tempoA;
unsigned long tempoI;

unsigned long tempoJsonA;
unsigned long tempoJsonI;

unsigned long tempoSensor;
unsigned long tempoReset;
unsigned long tempoDistancia;

float valor;
float valorAnt;
int valorGas;
String Queda;
String gas;
String mensagem;

bool estSensor;
bool alertaSensor;

int canalPWM = 0;
int freqPWM = 2000;   // frequência inicial
int resolucaoPWM = 8; // resolução (0–255)

//PROTOTIPO DAS FUNÇÕES
void conectaMqtt();
void retornoMqtt(char *, byte *, unsigned int);


void setup()
{
  Serial.begin(115200);
  //Serial.setTimeout(10000);

  float valorAnt = mpu.getEvent(&a, &g, &t);
  float valor = valorAnt; 

  ledcSetup(canalPWM, freqPWM, resolucaoPWM);
  ledcAttachPin(buzzer, canalPWM);

  pinMode(pinGas, INPUT);
  pinMode(pinLed, OUTPUT);

  Wire.begin();

  if (!mpu.begin()) {
    Serial.println("Erro ao inicializar MPU6050!");
  }
  Serial.println("MPU6050 iniciado com sucesso!");

  conectaWiFi();

  client.setServer(mqtt_server, mqtt_port);
  client.setCallback(retornoMqtt);
}

void loop()
{
  valorAnt = mpu.getEvent(&a, &g, &t);
  tempoA = millis();
  tempoJsonA = millis();
  valorGas = analogRead(pinGas);
  
  //float Queda = mpu.getEvent(&a, &g, &t);
  //Serial.println(valorGas);

  if(valorGas > 2400)
  {
    alertaSensor = !alertaSensor;
    gas = "Fogo detectado";
  }
  else {alertaSensor = 0;}

  if(estSensor)
  {
    digitalWrite(pinLed, HIGH);
    ledcWriteTone(canalPWM, 440);
  }
  else
  {
    digitalWrite(pinLed, LOW);
    ledcWriteTone(canalPWM, 0);
  }

  if(alertaSensor)
  {
    if(millis() - tempoSensor >= 500)
    {
      estSensor = !estSensor;
      tempoSensor = millis();
    }
  }

  // if(valor != valorAnt && tempoA - tempoI >= 2000)
  // {
  //   Serial.print(" AX: "); Serial.println(a.acceleration.x);
  //   Serial.print(" AY: "); Serial.println(a.acceleration.y);
  //   Serial.print(" AZ: "); Serial.println(a.acceleration.z);
  //   Serial.println("");
  //   valorAnt = valor;
  //   tempoI = tempoA;
  // }

  if(a.acceleration.x > 5 || a.acceleration.y > 5 || a.acceleration.z > 13)
  {
    Queda = "Houve queda";
  }

  if(a.acceleration.x > 5 || a.acceleration.y > 5 || a.acceleration.z > 13 || valorGas > 2400)
  {
    mensagem = "Emergencia!!!";
  }

  

   // Serial.print(" | GX: "); Serial.print(g.gyro.x);
  // Serial.print(" GY: "); Serial.print(g.gyro.y);
  // Serial.print(" GZ: "); Serial.println(g.gyro.z);
  

  checkWiFi();

  client.loop(); // Atualiza o cliente

  if (!client.connected()) // Verifica se não esta conectado
  {
    conectaMqtt(); // Executa a função de conectar
  }

  // ---------------- LEITURA DA SERIAL ----------------
  if (Serial.available() > 0)
  {
    String textoDigitado = Serial.readStringUntil('\n');
    textoDigitado.trim();

    // ---------------- NAO ENVIA TEXTO VAZIO ----------------
    if (textoDigitado.length() == 0)
    {
      Serial.println("Mensagem vazia");
      return;
    }
  }

  // ---------------- ESTRUTURA O JSON ----------------
    JsonDocument doc;
    doc["Emergencia"] = mensagem;
    doc["Alerta"] = Queda;
    doc["Cozinha"] = gas;
   

    String stringJson;
    serializeJson(doc, stringJson);

    // ---------------- PUBLICA NO MQTT ----------------
    client.publish(mqtt_topic_pub, stringJson.c_str());
    Serial.print("Enviado: ");
    Serial.println(stringJson);

    //tempoJsonI = tempoJsonA;
}

void conectaMqtt()
{
  while (!client.connected())
  {
    Serial.println("Conectando ao Mqtt...");
    if (client.connect(mqtt_client_id))
    {
      Serial.println("Conectado");
      client.subscribe(mqtt_topic_sub);
    }
    else
    {
      Serial.print("Falha :");
      Serial.print(client.state());
      Serial.print("Tentando novamente em 5s.");
      delay(5000);
    }
  }
}

void retornoMqtt(char *topic, byte *payload, unsigned int length)
{

  Serial.print("Mensagem recebida em: ");
  Serial.print(topic);
  Serial.print(": ");

  // ---------------- MONTA A STRING COM A MENSAGEM RECEBIDA ----------------
  String mensagemRecebida = "";
  for (int i = 0; i < length; i++)
  {
    mensagemRecebida += (char)payload[i];
  }

  Serial.print("JSON recebido: ");
  Serial.println(mensagemRecebida);

  // ---------------- INTERPRETA JSON RECEBIDO ----------------
  JsonDocument doc;
  DeserializationError erro = deserializeJson(doc, mensagemRecebida);

  if (erro)
  {
    Serial.print("Erro ao decodificar JSON: ");
    Serial.print(erro.c_str());
    return;
  }

  // ---------------- ACESSA OS CAMPOS JSON ----------------
  const char *disp = doc["disp"];
  const char *msg = doc["msg"];
  unsigned long time = doc["time"];
  float posicao = doc["posicao"];
  bool vibracao = doc["vibracao"];
  String Queda = doc["Alerta"];
  String gas = doc["Cozinha"];

  Serial.println("Dados recebidos");
  Serial.print("Dispositivo: ");
  Serial.println(disp);
  Serial.print("Mensagem: ");
  Serial.println(msg);
  Serial.print("tempo: ");
  Serial.println(time);
  Serial.println("-------------------------");
}