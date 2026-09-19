#include "net.h"
#include "storage.h"
#include <WiFi.h>
#include <ESPmDNS.h>
#include <ESPAsyncWebServer.h>
#include <LittleFS.h>
#include <string>

#if __has_include("../secrets.h")
#include "../secrets.h"
#elif __has_include("secrets.h")
#include "secrets.h"
#else
#define WIFI_SSID "Cowcowwow"
#define WIFI_PASS "11111111"
#define MDNS_NAME "nanobanana"
#endif

static AsyncWebServer server(80);
static DrawingCallback s_drawingCb = nullptr;
static char s_ip_str[24] = "0.0.0.0";
static bool s_connected = false;

bool net_is_connected(void) {
  return s_connected;
}

const char *net_get_ip(void) {
  return s_ip_str;
}

void net_init(DrawingCallback onDrawingReceived) {
  s_drawingCb = onDrawingReceived;

  Serial.println("\n[WiFi] Connecting to " WIFI_SSID "...");
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);

  // Non-blocking / bounded wait in setup
  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < 10000) {
    delay(250);
    Serial.print(".");
  }

  if (WiFi.status() == WL_CONNECTED) {
    s_connected = true;
    snprintf(s_ip_str, sizeof(s_ip_str), "%s", WiFi.localIP().toString().c_str());
    Serial.printf("\n[WiFi] Connected! IP: %s\n", s_ip_str);

    if (MDNS.begin(MDNS_NAME)) {
      Serial.printf("[mDNS] Responding as http://%s.local\n", MDNS_NAME);
      MDNS.addService("http", "tcp", 80);
    } else {
      Serial.println("[mDNS] Failed to start responder");
    }
  } else {
    Serial.println("\n[WiFi] Connection timed out (STA mode active, will retry in background)");
  }

  // Configure CORS
  DefaultHeaders::Instance().addHeader("Access-Control-Allow-Origin", "*");
  DefaultHeaders::Instance().addHeader("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
  DefaultHeaders::Instance().addHeader("Access-Control-Allow-Headers", "Content-Type");

  // Route: OPTIONS preflight
  server.onNotFound([](AsyncWebServerRequest *request) {
    if (request->method() == HTTP_OPTIONS) {
      request->send(200);
    } else {
      request->send(404, "text/plain", "Not Found");
    }
  });

  // Route: GET /
  server.on("/", HTTP_GET, [](AsyncWebServerRequest *request) {
    if (LittleFS.exists("/index.html.gz")) {
      AsyncWebServerResponse *response = request->beginResponse(LittleFS, "/index.html.gz", "text/html");
      response->addHeader("Content-Encoding", "gzip");
      request->send(response);
    } else if (LittleFS.exists("/index.html")) {
      request->send(LittleFS, "/index.html", "text/html");
    } else {
      request->send(404, "text/plain", "index.html not found in LittleFS");
    }
  });

  // Route: GET /health
  server.on("/health", HTTP_GET, [](AsyncWebServerRequest *request) {
    request->send(200, "application/json", "{\"ok\":true,\"v\":1}");
  });

  // Route: POST /draw
  server.on("/draw", HTTP_POST,
    [](AsyncWebServerRequest *request) {
      if (request->_tempObject == nullptr) {
        request->send(400, "application/json", "{\"ok\":false,\"err\":\"no_body\"}");
        return;
      }
      auto *buf = static_cast<std::string *>(request->_tempObject);
      if (buf->size() > 128 * 1024) {
        delete buf;
        request->_tempObject = nullptr;
        request->send(413, "application/json", "{\"ok\":false,\"err\":\"payload_too_large\"}");
        return;
      }

      Drawing drawing;
      ParseResult res = parseDrawingJson(buf->c_str(), buf->size(), drawing);
      if (res == ParseResult::OK) {
        if (s_drawingCb) {
          s_drawingCb(drawing, buf->c_str(), buf->size());
        }
        request->send(200, "application/json", "{\"ok\":true}");
      } else {
        request->send((int)res, "application/json", "{\"ok\":false}");
      }
      delete buf;
      request->_tempObject = nullptr;
    },
    nullptr,
    [](AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total) {
      if (total > 128 * 1024) {
        return;
      }
      if (index == 0) {
        if (request->_tempObject != nullptr) {
          delete static_cast<std::string *>(request->_tempObject);
        }
        request->_tempObject = new std::string();
        static_cast<std::string *>(request->_tempObject)->reserve(total > 0 ? total : 4096);
      }
      if (request->_tempObject) {
        auto *buf = static_cast<std::string *>(request->_tempObject);
        buf->append(reinterpret_cast<const char *>(data), len);
      }
    }
  );

  server.begin();
  Serial.println("[Web] HTTP Server started on port 80");
}

void net_poll(void) {
  static unsigned long lastCheck = 0;
  if (millis() - lastCheck > 5000) {
    lastCheck = millis();
    bool conn = (WiFi.status() == WL_CONNECTED);
    if (conn != s_connected) {
      s_connected = conn;
      if (s_connected) {
        snprintf(s_ip_str, sizeof(s_ip_str), "%s", WiFi.localIP().toString().c_str());
        Serial.printf("[WiFi] Reconnected! IP: %s\n", s_ip_str);
      } else {
        Serial.println("[WiFi] Disconnected from AP");
      }
    }
  }
}
