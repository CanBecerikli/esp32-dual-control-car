#include <esp_now.h>
#include <WiFi.h>
#include <WebServer.h>

// Wi-Fi ağı: yüklemeden önce şifreyi değiştir (en az 8 karakter)
const char* AP_SSID = "ESP32-Car";
const char* AP_PASS = "change-me-123";

// L298N Güncel Pin Haritası
const int enaPin = 21; const int in1Pin = 22; const int in2Pin = 23; // Sol
const int enbPin = 5;  const int in3Pin = 18; const int in4Pin = 19; // Sağ

const int frekans = 1000;
const int cozunurluk = 8; 

// Web Sunucusu (Port 80)
WebServer server(80);

typedef struct struct_mesaj {
  int x;
  int y;
} struct_mesaj;

struct_mesaj alinanVeri;

// Yazılımsal Amortisör Değişkenleri
int hedefSol = 0;     
int hedefSag = 0;
float anlikSol = 0.0; 
float anlikSag = 0.0;
float ivme = 4.0;     

// --- TELEFON İÇİN HTML ARAYÜZÜ (ESP32'nin içine gömülü web sitesi) ---
const char* htmlArayuz = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
  <meta name="viewport" content="width=device-width, initial-scale=1, maximum-scale=1, user-scalable=no">
  <title>Araba Kontrol</title>
  <style>
    body { background-color: #111; color: #fff; text-align: center; font-family: sans-serif; user-select: none; -webkit-user-select: none; margin-top: 50px; }
    .grid { display: grid; grid-template-columns: 1fr 1fr 1fr; gap: 15px; max-width: 350px; margin: 0 auto; }
    .btn { background-color: #333; color: #0f0; border: 2px solid #0f0; border-radius: 15px; height: 90px; font-size: 20px; font-weight: bold; }
    .btn:active { background-color: #0f0; color: #000; }
    .empty { background: transparent; border: none; }
  </style>
  <script>
    function komut(yon) { fetch('/' + yon); }
  </script>
</head>
<body>
  <h2>Mobil Surus Modu</h2>
  <div class="grid">
    <div class="empty"></div>
    <button class="btn" onmousedown="komut('ileri')" ontouchstart="komut('ileri')" onmouseup="komut('dur')" ontouchend="komut('dur')">ILERI</button>
    <div class="empty"></div>
    
    <button class="btn" onmousedown="komut('sol')" ontouchstart="komut('sol')" onmouseup="komut('dur')" ontouchend="komut('dur')">SOL</button>
    <button class="btn" onmousedown="komut('dur')" ontouchstart="komut('dur')" style="color:red; border-color:red;">DUR</button>
    <button class="btn" onmousedown="komut('sag')" ontouchstart="komut('sag')" onmouseup="komut('dur')" ontouchend="komut('dur')">SAG</button>
    
    <div class="empty"></div>
    <button class="btn" onmousedown="komut('geri')" ontouchstart="komut('geri')" onmouseup="komut('dur')" ontouchend="komut('dur')">GERI</button>
    <div class="empty"></div>
  </div>
</body>
</html>
)rawliteral";

// ESP-NOW (Fiziksel Kumanda) Veri Alma Kesmesi
void veriAlindi(const esp_now_recv_info_t *esp_now_info, const uint8_t *gelenVeri, int uzunluk) {
  memcpy(&alinanVeri, gelenVeri, sizeof(alinanVeri));
  hedefSol = constrain(alinanVeri.y + alinanVeri.x, -255, 255);
  hedefSag = constrain(alinanVeri.y - alinanVeri.x, -255, 255);
}

void setup() {
  Serial.begin(115200);

  // Hem kendi Wi-Fi ağını yay (AP) hem de ESP-NOW için alıcı ol (STA)
  WiFi.mode(WIFI_AP_STA);
  WiFi.softAP(AP_SSID, AP_PASS);

  // Web Sunucusu Yönlendirmeleri
  server.on("/", [](){ server.send(200, "text/html", htmlArayuz); });
  server.on("/sol", [](){ hedefSol = 255; hedefSag = 255; server.send(200); });
  server.on("/sag", [](){ hedefSol = -255; hedefSag = -255; server.send(200); });
  server.on("/geri", [](){ hedefSol = 200; hedefSag = -200; server.send(200); }); 
  server.on("/ileri", [](){ hedefSol = -200; hedefSag = 200; server.send(200); }); 
  server.on("/dur", [](){ hedefSol = 0; hedefSag = 0; server.send(200); });
  
  server.begin();

  pinMode(in1Pin, OUTPUT); pinMode(in2Pin, OUTPUT);
  pinMode(in3Pin, OUTPUT); pinMode(in4Pin, OUTPUT);

  ledcAttach(enaPin, frekans, cozunurluk);
  ledcAttach(enbPin, frekans, cozunurluk);

  if (esp_now_init() == ESP_OK) {
    esp_now_register_recv_cb(veriAlindi);
  }
}

void motorSur(int solHiz, int sagHiz) {
  solHiz = constrain(solHiz, -255, 255);
  sagHiz = constrain(sagHiz, -255, 255);

  // DONANIMSAL ÖLÜ BÖLGE (Coil Whine Filtresi)
  if (abs(solHiz) < 30) solHiz = 0;
  if (abs(sagHiz) < 30) sagHiz = 0;

  // TERS MOTOR KABLO YAMASI (Fiziksel tersliği yazılımla çözen kısım)
  if (solHiz > 0) { digitalWrite(in1Pin, LOW); digitalWrite(in2Pin, HIGH); } 
  else if (solHiz < 0) { digitalWrite(in1Pin, HIGH); digitalWrite(in2Pin, LOW); } 
  else { digitalWrite(in1Pin, LOW); digitalWrite(in2Pin, LOW); }
  
  if (sagHiz > 0) { digitalWrite(in3Pin, LOW); digitalWrite(in4Pin, HIGH); } 
  else if (sagHiz < 0) { digitalWrite(in3Pin, HIGH); digitalWrite(in4Pin, LOW); } 
  else { digitalWrite(in3Pin, LOW); digitalWrite(in4Pin, LOW); }

  ledcWrite(enaPin, abs(solHiz));
  ledcWrite(enbPin, abs(sagHiz));
}

void loop() {
  server.handleClient(); // Telefondan gelen komutları dinle

  // YAZILIMSAL AMORTİSÖR (Soft-Start)
  if (anlikSol < hedefSol) anlikSol = min(anlikSol + ivme, (float)hedefSol);
  if (anlikSol > hedefSol) anlikSol = max(anlikSol - ivme, (float)hedefSol);

  if (anlikSag < hedefSag) anlikSag = min(anlikSag + ivme, (float)hedefSag);
  if (anlikSag > hedefSag) anlikSag = max(anlikSag - ivme, (float)hedefSag);

  motorSur((int)anlikSol, (int)anlikSag);
  
  delay(10); 
}