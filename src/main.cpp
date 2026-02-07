/**
 * TCC FINAL - BITDOGLAB IOT (VERSÃO OURO 🏆)
 * ------------------------------------------------------------------
 * 1. WI-FI: Conecta na rede "Durd" e cria servidor Web.
 * 2. DASHBOARD: Página HTML mostra sensores + Clima de Extrema/MG.
 * 3. HARDWARE:
 * - AHT10 (Temp/Umid): I2C0 (Pinos 0/1) -> LEITURA REAL
 * - DISPLAY OLED: I2C1 (Pinos 14/15) -> SEMPRE LIGADO
 * - SENSOR LUZ (BH1750): Pinos 2/3 -> I2C VIRTUAL (Software)
 * 4. SIMULAÇÃO:
 * - Joystick Y (Pino 27): Cima/Baixo -> SIMULA SECA (Regando...)
 * ------------------------------------------------------------------
 */

#include <Arduino.h>
#include <FreeRTOS.h>
#include <task.h>
#include <Wire.h>
#include <Adafruit_AHTX0.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <WiFi.h>
#include <WebServer.h>

// --- CONFIGURAÇÃO WI-FI ---
const char* ssid = "Durd";
const char* password = "gui123456*/";

// --- PINOS ---
#define PIN_BTN_A     5
#define PIN_BTN_B     6
#define PIN_JOY_Y     27
#define PIN_RGB_RED   13
#define PIN_RGB_GREEN 11
#define PIN_RGB_BLUE  12
#define SOFT_SDA      2
#define SOFT_SCL      3

// Objetos
Adafruit_SSD1306 display(128, 64, &Wire1, -1);
Adafruit_AHTX0 aht;
WebServer server(80);

// Variáveis Globais
volatile float temp_global = 0.0;
volatile float hum_global = 0.0;
volatile float lux_global = 0.0;
volatile int brilho_sol = 0; 
volatile bool modo_regando = false; 
String ip_address = "...";

// --- HTML DA PÁGINA WEB (COM CLIMA DE EXTREMA/MG) ---
const char index_html[] PROGMEM = R"rawliteral(
<!DOCTYPE HTML>
<html>
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>BitDogLab Dashboard</title>
  <style>
    body { font-family: 'Segoe UI', Tahoma, Geneva, Verdana, sans-serif; background: #ecf0f1; text-align: center; margin: 0; padding: 20px; }
    h1 { color: #2c3e50; margin-bottom: 5px; }
    h2 { color: #7f8c8d; font-size: 1rem; margin-top: 0; }
    .container { display: flex; flex-wrap: wrap; justify-content: center; max-width: 900px; margin: 0 auto; }
    
    /* Cartões */
    .card { background: white; border-radius: 15px; box-shadow: 0 4px 15px rgba(0,0,0,0.1); margin: 10px; padding: 20px; width: 220px; transition: transform 0.2s; }
    .card:hover { transform: scale(1.03); }
    .card h3 { margin: 0 0 10px; color: #95a5a6; font-size: 0.9rem; text-transform: uppercase; letter-spacing: 1px; }
    .value { font-size: 2.2rem; font-weight: bold; color: #2c3e50; }
    .unit { font-size: 1rem; color: #bdc3c7; }
    
    /* Cartão de Clima Externo (Destaque) */
    .card-weather { background: linear-gradient(135deg, #6dd5ed, #2193b0); color: white; }
    .card-weather h3, .card-weather .unit { color: #e0f7fa; }
    .card-weather .value { color: white; }

    /* Status */
    .status-box { margin: 20px auto; max-width: 400px; padding: 10px; border-radius: 8px; font-weight: bold; }
    .ok { background-color: #d4edda; color: #155724; border: 1px solid #c3e6cb; }
    .alert { background-color: #f8d7da; color: #721c24; border: 1px solid #f5c6cb; animation: blink 1s infinite; }
    @keyframes blink { 50% { opacity: 0.6; } }

  </style>
  <script>
    // 1. Atualiza sensores locais a cada 1 segundo
    setInterval(function() {
      fetch("/data").then(response => response.json()).then(data => {
        document.getElementById("t").innerHTML = data.temp.toFixed(1);
        document.getElementById("h").innerHTML = data.hum.toFixed(1);
        document.getElementById("l").innerHTML = data.lux.toFixed(0);
        document.getElementById("s").innerHTML = data.sol;
        
        let st = document.getElementById("st");
        if(data.regando) {
            st.innerHTML = "⚠️ ALERTA DE SECA: IRRIGANDO!";
            st.className = "status-box alert";
        } else {
            st.innerHTML = "✅ Sistema Operando Normalmente";
            st.className = "status-box ok";
        }
      });
    }, 1000);

    // 2. Busca Clima Externo (FIXO: EXTREMA - MG)
    function getWeather() {
        document.getElementById("ext_t").innerHTML = "...";
        
        // Coordenadas de Extrema, MG
        const lat = -22.85; 
        const lon = -46.32;

        const url = `https://api.open-meteo.com/v1/forecast?latitude=${lat}&longitude=${lon}&current_weather=true`;
        
        fetch(url).then(response => response.json()).then(data => {
            document.getElementById("ext_t").innerHTML = data.current_weather.temperature;
            document.getElementById("ext_w").innerHTML = data.current_weather.windspeed;
            document.getElementById("loc_txt").innerHTML = "Local: Extrema, MG";
        }).catch(err => {
            document.getElementById("ext_t").innerHTML = "Erro API";
        });
    }
    // Chama o clima ao carregar a página
    window.onload = getWeather;
  </script>
</head>
<body>
  <h1>BitDogLab IoT</h1>
  <h2>Monitoramento Ambiental & Controle</h2>
  
  <div id="st" class="status-box ok">Carregando...</div>
  
  <div class="container">
    <div class="card">
      <h3>🌡️ Temp. Sala</h3>
      <div><span id="t">--</span><span class="unit"> °C</span></div>
    </div>
    <div class="card">
      <h3>💧 Umid. Sala</h3>
      <div><span id="h">--</span><span class="unit"> %</span></div>
    </div>
    <div class="card">
      <h3>💡 Luz Local</h3>
      <div><span id="l">--</span><span class="unit"> lx</span></div>
    </div>
    <div class="card">
      <h3>☀️ Nível Sol</h3>
      <div><span id="s">--</span><span class="unit"> %</span></div>
    </div>

    <div class="card card-weather">
      <h3>🌎 Temp. Externa</h3>
      <div><span id="ext_t">--</span><span class="unit"> °C</span></div>
      <div style="font-size: 0.8rem; margin-top:5px;">Vento: <span id="ext_w">--</span> km/h</div>
      <div id="loc_txt" style="font-size: 0.6rem; margin-top:5px; color: #ddd;">Carregando...</div>
    </div>
  </div>
</body>
</html>
)rawliteral";

// --- I2C VIRTUAL (Software I2C para Luz) ---
void soft_delay() { delayMicroseconds(5); }
void soft_start() {
    pinMode(SOFT_SDA, OUTPUT); digitalWrite(SOFT_SDA, HIGH); digitalWrite(SOFT_SCL, HIGH);
    soft_delay(); digitalWrite(SOFT_SDA, LOW); soft_delay(); digitalWrite(SOFT_SCL, LOW);
}
void soft_stop() {
    pinMode(SOFT_SDA, OUTPUT); digitalWrite(SOFT_SDA, LOW); digitalWrite(SOFT_SCL, HIGH);
    soft_delay(); digitalWrite(SOFT_SDA, HIGH); soft_delay();
}
bool soft_write(uint8_t data) {
    pinMode(SOFT_SDA, OUTPUT);
    for (int i = 0; i < 8; i++) {
        digitalWrite(SOFT_SDA, (data & 0x80) ? HIGH : LOW);
        data <<= 1; digitalWrite(SOFT_SCL, HIGH); soft_delay(); digitalWrite(SOFT_SCL, LOW); soft_delay();
    }
    pinMode(SOFT_SDA, INPUT); digitalWrite(SOFT_SCL, HIGH); soft_delay();
    bool ack = !digitalRead(SOFT_SDA); digitalWrite(SOFT_SCL, LOW); return ack;
}
uint8_t soft_read(bool send_ack) {
    uint8_t data = 0; pinMode(SOFT_SDA, INPUT);
    for (int i = 0; i < 8; i++) {
        data <<= 1; digitalWrite(SOFT_SCL, HIGH); soft_delay();
        if (digitalRead(SOFT_SDA)) data |= 1;
        digitalWrite(SOFT_SCL, LOW); soft_delay();
    }
    pinMode(SOFT_SDA, OUTPUT); digitalWrite(SOFT_SDA, send_ack ? LOW : HIGH);
    digitalWrite(SOFT_SCL, HIGH); soft_delay(); digitalWrite(SOFT_SCL, LOW); return data;
}
void init_bh1750_soft() {
    pinMode(SOFT_SDA, OUTPUT); pinMode(SOFT_SCL, OUTPUT);
    digitalWrite(SOFT_SDA, HIGH); digitalWrite(SOFT_SCL, HIGH);
    soft_start(); soft_write(0x23 << 1); soft_write(0x10); soft_stop();
}
float read_bh1750_soft() {
    soft_start();
    if (!soft_write((0x23 << 1) | 1)) { soft_stop(); return -1; }
    uint8_t high = soft_read(true); uint8_t low  = soft_read(false);
    soft_stop();
    return ((high << 8) | low) / 1.2;
}

// --- TAREFAS ---
void TaskWeb(void *pvParameters);
void TaskLeitura(void *pvParameters);
void TaskControle(void *pvParameters);
void TaskDisplay(void *pvParameters);

void setup() {
    Serial.begin(115200);

    // Hardware
    pinMode(PIN_BTN_A, INPUT_PULLUP); pinMode(PIN_BTN_B, INPUT_PULLUP);
    pinMode(PIN_JOY_Y, INPUT); analogReadResolution(12);
    pinMode(PIN_RGB_RED, OUTPUT); pinMode(PIN_RGB_GREEN, OUTPUT); pinMode(PIN_RGB_BLUE, OUTPUT);
    digitalWrite(PIN_RGB_RED, LOW);

    // I2C Hardware
    Wire.setSDA(0); Wire.setSCL(1); Wire.begin(); aht.begin(&Wire);
    Wire1.setSDA(14); Wire1.setSCL(15); Wire1.begin(); 
    display.begin(SSD1306_SWITCHCAPVCC, 0x3C);
    
    // Luz Virtual
    init_bh1750_soft();

    // Wi-Fi
    display.clearDisplay(); display.setTextColor(SSD1306_WHITE); display.setTextSize(1);
    display.setCursor(0,0); display.println("Conectando WiFi..."); display.display();
    
    WiFi.begin(ssid, password);
    int t = 0;
    while(WiFi.status() != WL_CONNECTED && t < 20) {
        delay(500); Serial.print("."); t++;
    }

    if(WiFi.status() == WL_CONNECTED) {
        ip_address = WiFi.localIP().toString();
        Serial.println("\nIP: " + ip_address);
        
        server.on("/", [](){ server.send(200, "text/html", index_html); });
        server.on("/data", [](){
            String json = "{";
            json += "\"temp\":" + String(temp_global) + ",";
            json += "\"hum\":" + String(hum_global) + ",";
            json += "\"lux\":" + String(lux_global) + ",";
            json += "\"sol\":" + String(map(brilho_sol, 0, 255, 0, 100)) + ",";
            json += "\"regando\":" + String(modo_regando ? "true" : "false");
            json += "}";
            server.send(200, "application/json", json);
        });
        server.begin();
    } else {
        ip_address = "Erro WiFi";
        Serial.println("\nFalha WiFi");
    }

    xTaskCreate(TaskLeitura, "Sensores", 4096, NULL, 2, NULL);
    xTaskCreate(TaskControle,"Atuadores",1024, NULL, 1, NULL);
    xTaskCreate(TaskDisplay, "OLED",     4096, NULL, 1, NULL);
    xTaskCreate(TaskWeb,     "Web",      4096, NULL, 1, NULL);
}

void loop() {}

void TaskWeb(void *pvParameters) {
    (void) pvParameters;
    for(;;) {
        server.handleClient();
        vTaskDelay(10 / portTICK_PERIOD_MS);
    }
}

void TaskLeitura(void *pvParameters) {
    (void) pvParameters;
    for (;;) {
        sensors_event_t h, t;
        if(aht.getEvent(&h, &t)) {
            temp_global = t.temperature;
            if(!modo_regando) hum_global = h.relative_humidity;
        }
        float lux = read_bh1750_soft();
        if (lux >= 0) lux_global = lux;
        
        int joyY = analogRead(PIN_JOY_Y);
        if (joyY < 500 || joyY > 3500) {
            modo_regando = true; hum_global = 15.0;
        } else {
            modo_regando = false;
        }
        vTaskDelay(200 / portTICK_PERIOD_MS);
    }
}

void TaskControle(void *pvParameters) {
    (void) pvParameters;
    for (;;) {
        if (modo_regando) {
            analogWrite(PIN_RGB_GREEN, 0); 
            digitalWrite(PIN_RGB_BLUE, HIGH); vTaskDelay(150/portTICK_PERIOD_MS);
            digitalWrite(PIN_RGB_BLUE, LOW);  vTaskDelay(150/portTICK_PERIOD_MS);
        } else {
            if (!digitalRead(PIN_BTN_A) && brilho_sol < 255) brilho_sol += 10;
            if (!digitalRead(PIN_BTN_B) && brilho_sol > 0)   brilho_sol -= 10;
            digitalWrite(PIN_RGB_RED, LOW);
            analogWrite(PIN_RGB_GREEN, brilho_sol); analogWrite(PIN_RGB_BLUE, brilho_sol);
            vTaskDelay(50 / portTICK_PERIOD_MS);
        }
    }
}

void TaskDisplay(void *pvParameters) {
    (void) pvParameters;
    for (;;) {
        display.clearDisplay();
        if (modo_regando) {
            display.invertDisplay(true);
            display.setTextSize(2); display.setCursor(20,0); display.println("ALERTA!");
            display.setTextSize(1); display.setCursor(0,30); display.print("Umid Solo: 15%");
            display.setTextSize(2); display.setCursor(0,50); display.print("REGANDO...");
        } else {
            display.invertDisplay(false);
            display.setTextSize(1); display.setCursor(0,0); display.print("IP:"); display.println(ip_address);
            display.drawLine(0,10,128,10,SSD1306_WHITE);
            display.setCursor(0,15); display.printf("T:%.1f C", temp_global);
            display.setCursor(64,15); display.printf("H:%.1f %%", hum_global);
            display.setCursor(0,28); display.printf("L:%.0f lx", lux_global);
            int pct = map(brilho_sol, 0, 255, 0, 100);
            display.setCursor(0,41); display.printf("SOL: %d%%", pct);
            display.drawRect(60,41,50,8,SSD1306_WHITE); display.fillRect(62,43,map(pct,0,100,0,46),4,SSD1306_WHITE);
        }
        display.display();
        vTaskDelay(250 / portTICK_PERIOD_MS);
    }
}