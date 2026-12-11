 #include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <ESP32QRCodeReader.h>

const char* ssid = "WiFi Username";
const char* password = "WiFi Password";

ESP32QRCodeReader reader(CAMERA_MODEL_AI_THINKER);
WebServer server(80);

String lastScannedQR = "Waiting for QR code...";
unsigned long scanCount = 0;

// Background task on Core 1 to continuously scan QR codes
void onQrCodeTask(void *pvParameters) {
  struct QRCodeData qrCodeData;

  while (true) {
    if (reader.receiveQrCode(&qrCodeData, 100)) {
      if (qrCodeData.valid) {
        lastScannedQR = String((const char *)qrCodeData.payload);
        scanCount++;
        Serial.print("Scanned: ");
        Serial.println(lastScannedQR);
      }
    }
    vTaskDelay(100 / portTICK_PERIOD_MS);
  }
}

// Main HTML page with JavaScript polling every 1 second
void handleRoot() {
  String html = R"rawliteral(
  <!DOCTYPE html>
  <html>
  <head>
    <meta name="viewport" content="width=device-width, initial-scale=1">
    <title>ESP32-CAM QR Scanner</title>
    <style>
      body { font-family: Arial, sans-serif; text-align: center; margin-top: 40px; background: #f4f4f9; }
      .card { background: white; max-width: 420px; margin: auto; padding: 25px; border-radius: 12px; box-shadow: 0 4px 10px rgba(0,0,0,0.1); }
      .result { font-size: 1.2em; font-weight: bold; color: #0066cc; word-break: break-all; margin: 20px 0; padding: 15px; background: #eef5ff; border-radius: 8px; }
      button { padding: 10px 18px; font-size: 1em; cursor: pointer; border: none; border-radius: 6px; background: #0066cc; color: white; }
    </style>
  </head>
  <body>
    <div class="card">
      <h2>ESP32-CAM QR Scanner</h2>
      <p>Total Scans: <span id="count">0</span></p>
      <div class="result" id="qrText">Waiting for QR code...</div>
      <button onclick="copyText()">Copy Result</button>
    </div>
    <script>
      setInterval(() => {
        fetch('/data')
          .then(res => res.json())
          .then(data => {
            document.getElementById('qrText').innerText = data.payload;
            document.getElementById('count').innerText = data.count;
          });
      }, 1000);

      function copyText() {
        navigator.clipboard.writeText(document.getElementById('qrText').innerText);
        alert("Copied to clipboard!");
      }
    </script>
  </body>
  </html>
  )rawliteral";
  server.send(200, "text/html", html);
}

// JSON endpoint returning the latest QR payload
void handleData() {
  String safePayload = lastScannedQR;
  safePayload.replace("\"", "\\\""); // Escape quotes for valid JSON
  String json = "{\"payload\":\"" + safePayload + "\",\"count\":" + String(scanCount) + "}";
  server.send(200, "application/json", json);
}

void setup() {
  Serial.begin(115200);

  // Initialize camera & QR reader
  reader.setup();
  reader.beginOnCore(1);
  xTaskCreate(onQrCodeTask, "onQrCodeTask", 4 * 1024, NULL, 4, NULL);

  // Connect to Wi-Fi
  WiFi.begin(ssid, password);
  Serial.print("Connecting to Wi-Fi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nConnected! Open this IP in your browser:");
  Serial.println(WiFi.localIP());

  // Start Web Server
  server.on("/", handleRoot);
  server.on("/data", handleData);
  server.begin();
}

void loop() {
  server.handleClient();
}
