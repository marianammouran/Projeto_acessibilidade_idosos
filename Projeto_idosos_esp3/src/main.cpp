#include <Arduino.h>
#include "internet.h"
#include <WiFi.h>
#include <ArduinoJson.h>
#include <PubSubClient.h>
#include <LiquidCrystal_I2C.h>

#define pinLed 5

const char *mqtt_server = "broker.hivemq.com";
const int mqtt_port = 1883;
const char *mqtt_client_id = "senai134_esp_projeto";
const char *mqtt_topic_sub = "senai134/projeto/idosos";
const char *mqtt_topic_pub = "senai134/projeto/idosos";

WiFiClient espClient;
PubSubClient client(espClient);
LiquidCrystal_I2C lcd(0x27, 20, 4);

unsigned long tempoLcd;
unsigned long tempoLed;
unsigned long tempoJson;

bool estLed;
bool pisca;

// PROTOTIPO DAS FUNÇÕES
void conectaMqtt();
void retornoMqtt(char *, byte *, unsigned int);

void setup()
{
  Serial.begin(115200);
  Serial.setTimeout(10000);

  lcd.init();
  lcd.backlight();

  pinMode(pinLed, OUTPUT);

  conectaWiFi();

  client.setServer(mqtt_server, mqtt_port);
  client.setCallback(retornoMqtt);
}

void loop()
{
  checkWiFi();

  client.loop(); // Atualiza o cliente

  if (!client.connected()) // Verifica se não esta conectado
  {
    conectaMqtt(); // Executa a função de conectar
  }

  if (estLed)
  {
    digitalWrite(pinLed, HIGH);
  }
  if (estLed == 0)
  {
    digitalWrite(pinLed, LOW);
  }

  if (pisca)
  {
    if (millis() - tempoLed >= 500)
    {
      estLed = !estLed;
      tempoLed = millis();
    }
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
    // ---------------- ESTRUTURA O JSON ----------------
    JsonDocument doc;
    // doc["disp"] = "Celular";
    // doc["msg"] = textoDigitado;
    // doc["time"] = millis();

    String stringJson;
    serializeJson(doc, stringJson);

    // ---------------- PUBLICA NO MQTT ----------------
    client.publish(mqtt_topic_pub, stringJson.c_str());
    Serial.print("Enviado: ");
    Serial.println(stringJson);
  }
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
  String mensagem = doc["Emergencia"];
  String Queda = doc["Alerta"];
  String gas = doc["Cozinha"];
  String despertador = doc["Despertador"];

  if(despertador.equals("Tocou o despertador"))
  {
    lcd.setCursor(0, 3);
    lcd.print("Tocou o despertador");
  }

  if(Queda.equals("Houve queda"))
  {
    lcd.setCursor(0, 1);
    lcd.print("Houve queda");
  }

  if(gas.equals("Fogo detectado"))
  {
    lcd.setCursor(0, 2);
    lcd.print("Fogo detectado");
  }

  if(mensagem.equals("Emergencia!!!"))
  {
    lcd.setCursor(0, 0);
    lcd.print("Emergencia!!!");
  }

  if (despertador.equals("Tocou o despertador") || Queda.equals("Houve queda") || gas.equals("Fogo detectado") || mensagem.equals("Emergencia!!!"))
  {
    pisca = 1;
  }
  else
  {
    pisca = 0;
  }
}
