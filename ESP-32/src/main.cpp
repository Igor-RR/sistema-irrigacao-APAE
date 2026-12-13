<<<<<<< HEAD
// Opções da biblioteca: precisam vir ANTES do #include <FirebaseClient.h>
#define ENABLE_USER_AUTH   // login com e-mail e senha
#define ENABLE_DATABASE    // Realtime Database
=======
#define ENABLE_USER_AUTH
#define ENABLE_DATABASE
>>>>>>> 3a6fdc59407200d55ed8ae7b503c3c75f7bedc33

#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <time.h>
#include <FirebaseClient.h>
<<<<<<< HEAD
#include <ArduinoJson.h>

// Vêm do secrets.ini (via build_flags no platformio.ini)
#ifndef WIFI_SSID
#error "WIFI_SSID não definido. Confira o secrets.ini e o build_flags"
#endif
#ifndef WIFI_PASSWORD
#error "WIFI_PASSWORD não definido. Confira o secrets.ini e o build_flags"
#endif
#ifndef FIREBASE_API_KEY
#error "FIREBASE_API_KEY não definido. Confira o secrets.ini e o build_flags"
#endif
#ifndef FIREBASE_DATABASE_URL
#error "FIREBASE_DATABASE_URL não definido. Confira o secrets.ini e o build_flags"
#endif
#ifndef FIREBASE_USER_EMAIL
#error "FIREBASE_USER_EMAIL não definido. Confira o secrets.ini e o build_flags"
#endif
#ifndef FIREBASE_USER_PASSWORD
#error "FIREBASE_USER_PASSWORD não definido. Confira o secrets.ini e o build_flags"
#endif

// ----- Configurações ----- //

// Horário de Brasília: UTC-3 (sem horário de verão)
const char* NTP_SERVER = "pool.ntp.org";
const long GMT_OFFSET_SEC = -3 * 3600;
const int DAYLIGHT_OFFSET_SEC = 0;

// A lista de agendamentos é baixada do Firebase a cada 30 s (economiza o plano
// gratuito). A comparação com o relógio é feita 1x por segundo na memória.
const unsigned long INTERVALO_LEITURA_MS = 30000;

// Tempo máximo do botão manual ligado. Passou disso, a bomba desliga sozinha.
// (Para testar, troque temporariamente por 1.)
const unsigned long LIMITE_MANUAL_MIN = 30;

// Saída que controla a bomba (por enquanto, um LED no GPIO2).
// LED com resistor para o GND: nível ALTO acende. Se depois usar um módulo de
// relé que liga com nível BAIXO, troque PINO_ATIVO_ALTO para false.
const int PINO_BOMBA = 2;
const bool PINO_ATIVO_ALTO = true;

// ----- Firebase ----- //

void processData(AsyncResult &aResult);

UserAuth user_auth(FIREBASE_API_KEY, FIREBASE_USER_EMAIL, FIREBASE_USER_PASSWORD);
FirebaseApp app;

// Duas conexões: uma para login e leitura dos agendamentos, e outra que fica
// aberta só para ouvir o botão manual (stream).
WiFiClientSecure ssl_client;
WiFiClientSecure ssl_stream;
using AsyncClient = AsyncClientClass;
AsyncClient aClient(ssl_client);
AsyncClient aStream(ssl_stream);

RealtimeDatabase Database;

bool streamIniciado = false;
bool primeiraLeitura = true;
unsigned long ultimaLeitura = 0;
unsigned long ultimaAvaliacao = 0;

// ----- Estado da bomba ----- //

// Botão manual
bool manualLigado = false;
bool manualExpirado = false;       // true = estourou o limite; ignora "ligado" até o botão ser desligado
unsigned long manualInicioMs = 0;

// Agendamento em execução
bool agendamentoAtivo = false;
char idAtivo[24] = "";
unsigned long fimAtivoMs = 0;

// Gravação de "concluido: true" no Firebase (tenta de novo se falhar)
bool precisaConcluir = false;
char idParaConcluir[24] = "";
unsigned long ultimaTentativaConcluir = 0;
const unsigned long INTERVALO_TENTATIVA_MS = 10000;

// O que o relé estaria fazendo (no passo do relé, isto vira digitalWrite)
bool bombaLigada = false;

// ----- Lista de agendamentos na memória ----- //

struct Agendamento {
  char id[24];
  time_t inicio;   // início do agendamento
  time_t fim;      // fim do intervalo: início + duração
  int duracao;     // minutos
  bool tratado;    // true = já foi executado por este ESP32
};

const int MAX_AGENDAMENTOS = 20;
Agendamento lista[MAX_AGENDAMENTOS];
int totalLista = 0;

// IDs já executados (evita ligar duas vezes o mesmo agendamento)
const int MAX_TRATADOS = 20;
char tratados[MAX_TRATADOS][24];
int proximoTratado = 0;

bool jaTratado(const char* id) {
  for (int i = 0; i < MAX_TRATADOS; i++) {
    if (strcmp(tratados[i], id) == 0) return true;
  }
  return false;
}

void marcarTratado(const char* id) {
  strlcpy(tratados[proximoTratado], id, sizeof(tratados[0]));
  proximoTratado = (proximoTratado + 1) % MAX_TRATADOS;
}

// ----- Wi-Fi e horário ----- //

void conectarWiFi() {
  Serial.print("Conectando ao Wi-Fi");
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
=======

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
>>>>>>> 3a6fdc59407200d55ed8ae7b503c3c75f7bedc33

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

<<<<<<< HEAD
// Pede a hora a um servidor NTP e espera até ela chegar (máx. ~10 s)
bool sincronizarHorario() {
  configTime(GMT_OFFSET_SEC, DAYLIGHT_OFFSET_SEC, NTP_SERVER);

  Serial.print("Sincronizando horário");
  struct tm agora;
=======

// --- Sincronização de horário --- //

// Pede a hora à um servidor NTP
bool sincronizarHorario() {
  // configTime, getLocalTime são funções padrão do ESP32
  configTime(GMT_OFFSET_SEC, DAYLIGTH_OFFSET_SEC, NTP_SERVER);

  Serial.print("Sincronizando horário");
  struct tm agora; // struct tm veêm da biblioteca time.h
>>>>>>> 3a6fdc59407200d55ed8ae7b503c3c75f7bedc33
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
<<<<<<< HEAD

// ----- Decisão: ligar ou desligar a bomba ----- //

// REGRA: a bomba fica ligada se o botão manual OU um agendamento pedir.
void atualizarBomba() {
  bool deve = manualLigado || agendamentoAtivo;
  if (deve == bombaLigada) return;

  bombaLigada = deve;
  digitalWrite(PINO_BOMBA, (bombaLigada == PINO_ATIVO_ALTO) ? HIGH : LOW);
  Serial.printf(">>> BOMBA %s (manual=%s, agendamento=%s)\n",
                bombaLigada ? "LIGADA" : "DESLIGADA",
                manualLigado ? "sim" : "nao",
                agendamentoAtivo ? "sim" : "nao");
}

// Chamado quando chega um valor novo do botão manual
void atualizarManual(bool valor) {
  if (!valor) {
    manualExpirado = false;  // o botão foi desligado: libera um novo ciclo
  } else if (manualExpirado) {
    return;                  // ainda é o "ligado" antigo que estourou o limite
  }

  if (valor && !manualLigado) manualInicioMs = millis();
  if (valor != manualLigado) {
    Serial.printf("Botao manual: %s\n", valor ? "LIGADO" : "DESLIGADO");
  }

  manualLigado = valor;
  atualizarBomba();
}

// Se o botão manual ficar ligado por tempo demais, desliga a bomba
void verificarLimiteManual() {
  if (!manualLigado) return;

  if (millis() - manualInicioMs >= LIMITE_MANUAL_MIN * 60000UL) {
    Serial.printf("Limite do modo manual (%lu min) atingido: desligando a bomba.\n",
                  LIMITE_MANUAL_MIN);
    manualLigado = false;
    manualExpirado = true;
    atualizarBomba();
  }
}

// REGRA DOS AGENDAMENTOS:
// - Só liga se o horário atual estiver dentro do intervalo [início, início + duração).
// - Se estiver, liga pelo tempo COMPLETO da duração, contado a partir de agora
//   (sem descontar o atraso).
// - Fora do intervalo, não liga.
void avaliarAgendamentos() {
  time_t agora = time(nullptr);
  if (agora < 1700000000) return;  // horário ainda não sincronizado

  // 1) Encerra o agendamento em execução quando o tempo acabar
  if (agendamentoAtivo && (long)(millis() - fimAtivoMs) >= 0) {
    Serial.printf("Agendamento %s TERMINOU.\n", idAtivo);
    agendamentoAtivo = false;
    atualizarBomba();

    // Agora falta avisar o Firebase (o dashboard usa isso para o sininho)
    strlcpy(idParaConcluir, idAtivo, sizeof(idParaConcluir));
    precisaConcluir = true;
    ultimaTentativaConcluir = 0;  // tenta já
  }

  // 2) Se nenhum estiver rodando, procura um que possa começar agora
  if (agendamentoAtivo) return;

  for (int i = 0; i < totalLista; i++) {
    Agendamento &a = lista[i];
    if (a.tratado) continue;

    if (agora >= a.inicio && agora < a.fim) {
      long atraso = (long)(agora - a.inicio);
      Serial.printf("Agendamento %s INICIANDO (atraso %ld min %ld s): %d min completos.\n",
                    a.id, atraso / 60, atraso % 60, a.duracao);

      a.tratado = true;
      marcarTratado(a.id);

      agendamentoAtivo = true;
      strlcpy(idAtivo, a.id, sizeof(idAtivo));
      fimAtivoMs = millis() + (unsigned long)a.duracao * 60000UL;
      atualizarBomba();
      break;
    }
  }
}

// Grava concluido=true no agendamento que terminou. Se falhar (internet fora,
// por exemplo), tenta de novo a cada 10 s até receber a confirmação.
void tentarEnviarConclusao() {
  if (!precisaConcluir || !app.ready()) return;
  if (ultimaTentativaConcluir != 0 &&
      millis() - ultimaTentativaConcluir < INTERVALO_TENTATIVA_MS) return;

  ultimaTentativaConcluir = millis();

  String caminho = String("/programacoes/") + idParaConcluir + "/concluido";
  Serial.printf("Gravando concluido=true em %s\n", caminho.c_str());
  Database.set<bool>(aClient, caminho, true, processData, "concluirAgendamento");
}

// Se o agendamento em execução foi apagado do banco (cancelado no dashboard),
// a bomba para. Sem isso ela continuaria até o fim do tempo.
void verificarCancelamentoAtivo() {
  if (!agendamentoAtivo) return;

  for (int i = 0; i < totalLista; i++) {
    if (strcmp(lista[i].id, idAtivo) == 0) return;  // ainda existe
  }

  Serial.printf("Agendamento %s foi CANCELADO no banco: parando a bomba.\n", idAtivo);
  agendamentoAtivo = false;
  atualizarBomba();
}

// ----- Leitura dos agendamentos ----- //

// Recebe o JSON de /programacoes e atualiza a lista na memória
void tratarProgramacoes(const char* payload) {
  time_t agora = time(nullptr);
  if (agora < 1700000000) {
    Serial.println("Horario ainda nao sincronizado. Ignorando agendamentos.");
    return;
  }

  JsonDocument doc;
  DeserializationError erro = deserializeJson(doc, payload);
  if (erro) {
    Serial.print("Erro ao ler o JSON: ");
    Serial.println(erro.c_str());
    return;
  }

  totalLista = 0;

  // Sem nenhum agendamento, o Firebase responde "null"
  if (doc.isNull()) {
    Serial.println("[Agendamentos] nenhum no banco.");
    verificarCancelamentoAtivo();
    return;
  }

  Serial.println("[Agendamentos] lista atualizada:");

  JsonObject programacoes = doc.as<JsonObject>();
  for (JsonPair item : programacoes) {
    const char* id = item.key().c_str();
    JsonObject ev = item.value().as<JsonObject>();

    if (ev["concluido"] | false) continue;  // já concluído

    // Registros antigos, sem mês e ano, são ignorados
    if (ev["mes"].isNull() || ev["ano"].isNull()) continue;

    int dia = ev["dia"] | 0;
    int mes = ev["mes"] | 0;
    int ano = ev["ano"] | 0;
    int duracao = ev["duracao"] | 0;
    const char* horario = ev["horario"] | "";

    int hora = 0, minuto = 0;
    if (sscanf(horario, "%d:%d", &hora, &minuto) != 2 || duracao <= 0) continue;

    if (totalLista >= MAX_AGENDAMENTOS) {
      Serial.println("  (lista cheia: agendamentos extras ignorados)");
      break;
    }

    struct tm t = {};
    t.tm_year = ano - 1900;
    t.tm_mon = mes - 1;
    t.tm_mday = dia;
    t.tm_hour = hora;
    t.tm_min = minuto;
    t.tm_sec = 0;
    t.tm_isdst = 0;

    Agendamento &a = lista[totalLista];
    strlcpy(a.id, id, sizeof(a.id));
    a.inicio = mktime(&t);
    a.fim = a.inicio + (time_t)duracao * 60;
    a.duracao = duracao;
    a.tratado = jaTratado(id);
    totalLista++;

    // Resumo de cada um
    Serial.printf("  - %02d/%02d/%04d %s (%d min): ", dia, mes, ano, horario, duracao);
    if (a.tratado) {
      Serial.println("ja executado");
    } else if (agora < a.inicio) {
      long falta = (long)(a.inicio - agora);
      Serial.printf("aguardando (em %ld min %ld s)\n", falta / 60, falta % 60);
    } else if (agora < a.fim) {
      Serial.println("dentro do intervalo, vai ligar");
    } else {
      Serial.println("PERDIDO (intervalo encerrado, nao liga)");
    }
  }

  verificarCancelamentoAtivo();
}

// ----- Programa principal ----- //

void setup() {
  // Primeiro de tudo: o pino da bomba começa DESLIGADO
  pinMode(PINO_BOMBA, OUTPUT);
  digitalWrite(PINO_BOMBA, PINO_ATIVO_ALTO ? LOW : HIGH);

  Serial.begin(115200);
  delay(1000);

  conectarWiFi();
  if (WiFi.status() != WL_CONNECTED) return;

  sincronizarHorario();

  // Aceita o certificado do servidor sem conferir (simples para aprender)
  ssl_client.setInsecure();
  ssl_stream.setInsecure();

  Serial.println("Entrando no Firebase...");
  initializeApp(aClient, app, getAuth(user_auth), processData, "authTask");
=======

void setup() {
  Serial.begin(115200);
  delay(1000);
  conectarWiFi();

  if (WiFi.status() != WL_CONNECTED) return;

  sincronizarHorario();
  ssl_client.setInsecure();

  Serial.println("Entrando no Firebase...");
  initializeApp(aClient, app, getAuth(user_auth),processData, "authTask");
>>>>>>> 3a6fdc59407200d55ed8ae7b503c3c75f7bedc33
  app.getApp<RealtimeDatabase>(Database);
  Database.url(FIREBASE_DATABASE_URL);
}

void loop() {
<<<<<<< HEAD
  // Mantêm o login e as tarefas do Firebase funcionando. Precisam rodar sempre.
  app.loop();
  Database.loop();

  if (app.ready()) {
    // Uma vez: abre a conexão que escuta o botão manual.
    // Só chegam dados quando o valor muda (e o valor atual, ao conectar).
    if (!streamIniciado) {
      streamIniciado = true;
      Database.setSSEFilters("get,put,patch,keep-alive,cancel,auth_revoked");
      Database.get(aStream, "/estadoBomba/estado", processData, true /* SSE */, "streamManual");
      Serial.println("Escutando o botao manual (/estadoBomba/estado)...");
    }

    // De 30 em 30 s: baixa a lista de agendamentos
    if (primeiraLeitura || millis() - ultimaLeitura >= INTERVALO_LEITURA_MS) {
      primeiraLeitura = false;
      ultimaLeitura = millis();
      Database.get(aClient, "/programacoes", processData, false, "lerProgramacoes");
    }
  }

  // Uma vez por segundo: confere o limite do manual e os horários dos agendamentos
  if (millis() - ultimaAvaliacao >= 1000) {
    ultimaAvaliacao = millis();
    verificarLimiteManual();
    avaliarAgendamentos();
    tentarEnviarConclusao();
  }
}

// Recebe o resultado de cada tarefa do Firebase
=======

  app.loop();

  // app.ready() retorna true se o login der certo
  if (app.ready() && millis() - ultimaLeitura >= INTERVALO_LEITURA){
      ultimaLeitura = millis();
      Serial.println("Lendo /estadoBomba/estado ...");
      Database.get(aClient, "/estadoBomba/estado", processData, false, "lerEstadoBomba");  
    }}

// Mostra no Serial Monitor o que aconteceu em cada tarefa
>>>>>>> 3a6fdc59407200d55ed8ae7b503c3c75f7bedc33
void processData(AsyncResult &aResult) {
  if (!aResult.isResult()) return;

  if (aResult.isEvent()) {
<<<<<<< HEAD
    Firebase.printf("Evento [%s]: %s (codigo %d)\n",
=======
    Firebase.printf("Evento [%s]: %s (código %d)\n",
>>>>>>> 3a6fdc59407200d55ed8ae7b503c3c75f7bedc33
                    aResult.uid().c_str(),
                    aResult.eventLog().message().c_str(),
                    aResult.eventLog().code());
  }

  if (aResult.isError()) {
<<<<<<< HEAD
    Firebase.printf("ERRO [%s]: %s (codigo %d)\n",
=======
    Firebase.printf("ERRO [%s]: %s (código %d)\n",
>>>>>>> 3a6fdc59407200d55ed8ae7b503c3c75f7bedc33
                    aResult.uid().c_str(),
                    aResult.error().message().c_str(),
                    aResult.error().code());
  }

  if (aResult.available()) {
<<<<<<< HEAD
    // Lista de agendamentos
    if (strcmp(aResult.uid().c_str(), "lerProgramacoes") == 0) {
      tratarProgramacoes(aResult.c_str());
      return;
    }

    // Confirmação de que o concluido=true foi gravado
    if (strcmp(aResult.uid().c_str(), "concluirAgendamento") == 0) {
      precisaConcluir = false;
      Serial.println("Agendamento marcado como concluido no Firebase.");
      return;
    }

    RealtimeDatabaseResult &RTDB = aResult.to<RealtimeDatabaseResult>();

    if (RTDB.isStream()) {
      // type 4 = valor booleano (true/false). Outros eventos (keep-alive...) são ignorados.
      if (RTDB.type() == 4) {
        atualizarManual(RTDB.to<bool>());
      }
    } else {
      Firebase.printf("Resposta [%s]: %s\n", aResult.uid().c_str(), aResult.c_str());
    }
=======
    Firebase.printf("Resposta [%s]: %s\n", aResult.uid().c_str(), aResult.c_str());
>>>>>>> 3a6fdc59407200d55ed8ae7b503c3c75f7bedc33
  }
}