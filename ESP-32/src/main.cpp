#define ENABLE_USER_AUTH
#define ENABLE_DATABASE

#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <time.h>
#include <FirebaseClient.h>

// Rede wifi e senha

#ifndef WIFI_SSID
#error "WIFI_SSID não foi definido. Cheque secrets.ini ou platformio.ini"
#endif

#ifndef WIFI_PASSWORD
#error "WIFI_PASSWORD não foi definido. Cheque secrets.ini ou platformio.ini"
#endif

// Firebase

#ifndef FIREBASE_API_KEY
#error "FIREBASE_API_KEY não definido. Cheque secrets.ini ou platformio.ini"
#endif

#ifndef FIREBASE_DATABASE_URL
#error "FIREBASE_DATABASE_URL não definido. Cheque secrets.ini ou platformio.ini"
#endif

#ifndef FIREBASE_USER_EMAIL
#error "FIREBASE_USER_EMAIL não definido. Cheque secrets.ini ou platformio.ini"
#endif

#ifndef FIREBASE_USER_PASSWORD
#error "FIREBASE_USER_PASSWORD não definido. Cheque secrets.ini ou platformio.ini"
#endif

// Horário de Brasília (UTC-3, sem horário de verão)
const char* NTP_SERVER = "pool.ntp.org";
const long GMT_OFFSET_SEC = -3 * 3600;
const int DAYLIGTH_OFFSET_SEC = 0;

// --- Firebase --- //

void processData(AsyncResult &aResult);

UserAuth user_auth(FIREBASE_API_KEY,FIREBASE_USER_EMAIL,FIREBASE_USER_PASSWORD);
FirebaseApp app;
WiFiClientSecure ssl_client;
using AsyncClient = AsyncClientClass;
AsyncClient aClient(ssl_client);
RealtimeDatabase Database;

// Lê o banco a cada 5 segundos
unsigned long ultimaLeitura = 0;
const unsigned long INTERVALO_LEITURA = 5000;

// --- Conectar ao wifi --- //

void conectarWiFi() {
  Serial.print("Conectando ao Wi-Fi");
  WiFi.mode(WIFI_STA); // ESP 32 se torna um cliente conectado a rede wifi
  WiFi.begin(WIFI_SSID,WIFI_PASSWORD);

  int tentativas = 0;
  while (WiFi.status() != WL_CONNECTED && tentativas < 40) {  // 40 x 500 ms = 20 s
    delay(500);
    Serial.print(".");
    tentativas++;
  }
  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {
    Serial.print("Conectado! IP: ");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println("Falhou. Confira o nome e a senha da rede.");
  }
}


// --- Sincronização de horário --- //

// Pede a hora à um servidor NTP
bool sincronizarHorario() {
  // configTime, getLocalTime são funções padrão do ESP32
  configTime(GMT_OFFSET_SEC, DAYLIGTH_OFFSET_SEC, NTP_SERVER);

  Serial.print("Sincronizando horário");
  struct tm agora; // struct tm veêm da biblioteca time.h
  for (int i = 0; i < 20; i++) {
    if (getLocalTime(&agora, 500)) {
      Serial.println(" OK");
      return true;
    }
    Serial.print(".");
  }
  Serial.println(" falhou");
  return false;
}

void setup() {
  Serial.begin(115200);
  delay(1000);
  conectarWiFi();

  if (WiFi.status() != WL_CONNECTED) return;

  sincronizarHorario();
  ssl_client.setInsecure();

  Serial.println("Entrando no Firebase...");
  initializeApp(aClient, app, getAuth(user_auth),processData, "authTask");
  app.getApp<RealtimeDatabase>(Database);
  Database.url(FIREBASE_DATABASE_URL);
}

void loop() {

  app.loop();

  // app.ready() retorna true se o login der certo
  if (app.ready() && millis() - ultimaLeitura >= INTERVALO_LEITURA){
      ultimaLeitura = millis();
      Serial.println("Lendo /estadoBomba/estado ...");
      Database.get(aClient, "/estadoBomba/estado", processData, false, "lerEstadoBomba");  
    }}

// Mostra no Serial Monitor o que aconteceu em cada tarefa
void processData(AsyncResult &aResult) {
  if (!aResult.isResult()) return;

  if (aResult.isEvent()) {
    Firebase.printf("Evento [%s]: %s (código %d)\n",
                    aResult.uid().c_str(),
                    aResult.eventLog().message().c_str(),
                    aResult.eventLog().code());
  }

  if (aResult.isError()) {
    Firebase.printf("ERRO [%s]: %s (código %d)\n",
                    aResult.uid().c_str(),
                    aResult.error().message().c_str(),
                    aResult.error().code());
  }

  if (aResult.available()) {
    Firebase.printf("Resposta [%s]: %s\n", aResult.uid().c_str(), aResult.c_str());
  }
}