#include <Arduino.h>
#include <WiFi.h>
#include <ezTime.h>
#include <LiquidCrystal_I2C.h>
#include <ArduinoJson.h>
#include <PubSubClient.h>
#include "internet.h"

// =====================================
// CONFIGURAÇÕES
// =====================================
#define PIN_LED 26
#define PIN_BOTAO 34
#define buzzer 33

const char *mqtt_server = "broker.hivemq.com";
const int mqtt_port = 1883;
const char *mqtt_client_id = "senai134_esp_projeto";
const char *mqtt_topic_sub = "senai134/projeto/idosos";
const char *mqtt_topic_pub = "senai134/projeto/idosos";

LiquidCrystal_I2C lcd(0x27, 20, 4);
Timezone sp;
WiFiClient espClient;
PubSubClient client(espClient);

// Variáveis do alarme
int alarmeHora = 14;
int alarmeMin = 03;

unsigned long tempoLcd;
unsigned long tempoJson;
bool estLcd;
bool ativarLcd;

int canalPWM = 0;
int freqPWM = 2000;   // frequência inicial
int resolucaoPWM = 8; // resolução (0–255)

bool alarmeAtivo = true;
bool alarmeDisparado = false;

String despertador;

// Cache do LCD
String lcdCache[4] = {"", "", "", ""};

// =====================================
// PROTÓTIPOS
// =====================================
void conexaoWifi();
void reconexaoWifi();
void atualizarLCD();
void atualizarLinha(int l, String texto);
void piscarAlarme();
void configurarAlarme();

//PROTOTIPO DAS FUNÇÕES MQTT
void conectaMqtt();
void retornoMqtt(char *, byte *, unsigned int);

// =====================================
// SETUP
// =====================================
void setup()
{
  Serial.begin(115200);
  delay(500);
  Serial.setTimeout(10000);

  conectaWiFi();

  client.setServer(mqtt_server, mqtt_port);
  client.setCallback(retornoMqtt);


  pinMode(PIN_LED, OUTPUT);
  pinMode(PIN_BOTAO, INPUT_PULLUP);
 
  ledcSetup(canalPWM, freqPWM, resolucaoPWM);
  ledcAttachPin(buzzer, canalPWM);

  // LCD
  lcd.init();
  lcd.backlight();
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Iniciando...");

  waitForSync();
  sp.setLocation("America/Sao_Paulo");

  lcd.setCursor(0, 1);
  lcd.print("Relogio OK!");
  delay(800);

  configurarAlarme();
  lcd.clear();
}

// =====================================
// LOOP
// =====================================
void loop()
{
  checkWiFi();

  client.loop(); // Atualiza o cliente

  if (!client.connected()) // Verifica se não esta conectado
  {
    conectaMqtt(); // Executa a função de conectar
  }

  atualizarLCD();

  // -------------------------------------
  // VERIFICA SE CHEGOU A HORA DO ALARME
  // -------------------------------------
  if (alarmeAtivo && !alarmeDisparado)
  {
    if (sp.hour() == alarmeHora && sp.minute() == alarmeMin)
    {
      Serial.println("ALERTA! Alarme disparado.");
      alarmeDisparado = true;
    }
  }

  if(alarmeDisparado)
  {
    ativarLcd = 1;
    despertador = "Tocou o despertador";
  }
  else
  {
    ativarLcd = 0;
  }

  if(ativarLcd)
  {
    if(millis() - tempoLcd >= 500)
    {
      estLcd = !estLcd;
      tempoLcd = millis();
    }
  }

  if(estLcd)
  {
    ledcWriteTone(canalPWM, 440);
    digitalWrite(PIN_LED, HIGH);
  }
  else
  {
    ledcWriteTone(canalPWM, 0);
    digitalWrite(PIN_LED, LOW);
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
  if(millis() - tempoJson >= 2000)
  {
    JsonDocument doc;
    doc["Despertador de Remédio"] = despertador;

    String stringJson;
    serializeJson(doc, stringJson);

    // ---------------- PUBLICA NO MQTT ----------------
    client.publish(mqtt_topic_pub, stringJson.c_str());
    Serial.print("Enviado: ");
    Serial.println(stringJson);
    tempoJson = millis();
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
  String despertador = doc["Despertador de Remédio"];
  

}

// =====================================
// FUNÇÃO: Atualizar LCD
// =====================================
void atualizarLCD()
{
  // String linha0 = sp.dateTime("l, d 'de' F");
  String linha1 = "Ano: " + sp.dateTime("Y");
  String linha2 = "Hora: " + sp.dateTime("H:i:s");

  String linha3 = "Alarme: ";
  linha3 += (alarmeHora < 10 ? "0" : "") + String(alarmeHora) + ":";
  linha3 += (alarmeMin < 10 ? "0" : "") + String(alarmeMin);
  linha3 += alarmeAtivo ? " ON " : " OFF";

  // atualizarLinha(0, linha0);
  atualizarLinha(0, linha1);
  atualizarLinha(1, linha2);
  atualizarLinha(2, linha3);
}

// Atualiza somente linhas alteradas
void atualizarLinha(int l, String texto)
{
  if (lcdCache[l] != texto)
  {
    lcd.setCursor(0, l);
    lcd.print("                    ");
    lcd.setCursor(0, l);
    lcd.print(texto);
    lcdCache[l] = texto;
  }
}

// =====================================
// FUNÇÃO: Piscar LED + LCD no alarme
// =====================================
void piscarAlarme()
{
  static unsigned long t = 0;
  static bool estado = false;

  if (millis() - t >= 300)
  {
    t = millis();
    estado = !estado;

    digitalWrite(PIN_LED, estado);
    if (estado)
      lcd.backlight();
    else
      lcd.noBacklight();
  }
}

// =====================================
// FUNÇÃO: Configurar alarme via Serial
// =====================================
void configurarAlarme()
{
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Configurar alarme");
  lcd.setCursor(0, 1);
  lcd.print("Digite HH:MM:");

  Serial.println("\nDigite o horário no formato HH:MM :");

  while (true)
  {
    if (Serial.available())
    {
      String entrada = Serial.readStringUntil('\n');
      entrada.trim();

      if (entrada.length() == 5 && entrada.charAt(2) == ':')
      {
        alarmeHora = entrada.substring(0, 2).toInt();
        alarmeMin = entrada.substring(3).toInt();
        alarmeAtivo = true;
        break;
      }
      else
      {
        Serial.println("Formato inválido. Use HH:MM");
      }
    }
  }

  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Alarme definido!");
  delay(700);
}