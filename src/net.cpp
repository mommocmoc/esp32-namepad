#include "net.h"
#include "storage.h"
#include <WiFi.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <ESPAsyncWebServer.h>
#include <LittleFS.h>
#include <ArduinoJson.h>
#include <string>

#define AP_SSID_DEFAULT "roapad-setup"
#define MDNS_NAME "roapad"
#define CONFIG_PATH "/config.json"

static AsyncWebServer server(80);
static DNSServer dnsServer;
static DrawingCallback s_drawingCb = nullptr;
static SelectCallback s_selectCb = nullptr;
static const IPAddress apIP(192, 168, 4, 1);
static const IPAddress netMsk(255, 255, 255, 0);

static String s_ap_ssid = AP_SSID_DEFAULT;
static String s_ap_pass = "";
static bool s_is_configured = false;

bool net_is_setup_done(void) {
  return s_is_configured;
}

static void load_network_config(void) {
  if (LittleFS.exists(CONFIG_PATH)) {
    File f = LittleFS.open(CONFIG_PATH, "r");
    if (f) {
      JsonDocument doc;
      DeserializationError err = deserializeJson(doc, f);
      f.close();
      if (!err) {
        const char *pass = doc["pass"] | "";
        const char *ssid = doc["ssid"] | "roapad";
        if (strlen(pass) >= 8) {
          s_ap_pass = String(pass);
          s_ap_ssid = String(ssid);
          s_is_configured = true;
          Serial.printf("[WiFi] Config loaded: SSID=%s, Setup done: YES\n", s_ap_ssid.c_str());
          return;
        }
      }
    }
  }
  // Not configured yet (first boot/out-of-the-box): open Wi-Fi for setup
  s_is_configured = false;
  s_ap_ssid = "roapad-setup";
  s_ap_pass = "";
  Serial.println("[WiFi] First boot: roapad-setup (Open Wi-Fi for initial password configuration)");
}

void net_set_password(const String &new_pass) {
  s_ap_pass = new_pass;
  s_ap_ssid = "roapad";
  s_is_configured = true;

  JsonDocument doc;
  doc["ssid"] = s_ap_ssid;
  doc["pass"] = s_ap_pass;
  doc["configured"] = true;

  File f = LittleFS.open(CONFIG_PATH, "w");
  if (f) {
    serializeJson(doc, f);
    f.close();
    Serial.println("[WiFi] New password saved to LittleFS");
  }
}

void net_reset_setup(void) {
  if (LittleFS.exists(CONFIG_PATH)) {
    LittleFS.remove(CONFIG_PATH);
  }
  s_is_configured = false;
  s_ap_ssid = "roapad-setup";
  s_ap_pass = "";
  Serial.println("[WiFi] Reset to factory setup mode");
}

static void send_index_html(AsyncWebServerRequest *request) {
  if (LittleFS.exists("/index.html.gz")) {
    AsyncWebServerResponse *response = request->beginResponse(LittleFS, "/index.html.gz", "text/html");
    response->addHeader("Content-Encoding", "gzip");
    request->send(response);
  } else if (LittleFS.exists("/index.html")) {
    request->send(LittleFS, "/index.html", "text/html");
  } else {
    request->send(404, "text/plain", "index.html not found in LittleFS");
  }
}

void net_init(DrawingCallback onDrawingReceived, SelectCallback onDrawingSelected) {
  s_drawingCb = onDrawingReceived;
  s_selectCb = onDrawingSelected;

  load_network_config();

  Serial.println("\n[WiFi] Initializing SoftAP...");
  WiFi.mode(WIFI_AP);
  WiFi.softAPConfig(apIP, apIP, netMsk);

  if (s_ap_pass.length() >= 8) {
    WiFi.softAP(s_ap_ssid.c_str(), s_ap_pass.c_str());
    Serial.printf("[WiFi] SoftAP Started: %s (Password: %s)\n", s_ap_ssid.c_str(), s_ap_pass.c_str());
  } else {
    WiFi.softAP(s_ap_ssid.c_str()); // Open Wi-Fi for setup
    Serial.printf("[WiFi] SoftAP Started (OPEN SETUP): %s (No password)\n", s_ap_ssid.c_str());
  }
  Serial.printf("[WiFi] IP Address: %s\n", WiFi.softAPIP().toString().c_str());

  // 1) DNS Server for Captive Portal (redirect all DNS queries to 192.168.4.1)
  dnsServer.setErrorReplyCode(DNSReplyCode::NoError);
  dnsServer.start(53, "*", apIP);
  Serial.println("[DNS] Captive Portal DNS Server started on port 53");

  // 2) mDNS Responder (http://roapad.local)
  if (MDNS.begin(MDNS_NAME)) {
    Serial.printf("[mDNS] Responding as http://%s.local\n", MDNS_NAME);
    MDNS.addService("http", "tcp", 80);
  } else {
    Serial.println("[mDNS] Failed to start responder");
  }

  // 3) Configure CORS
  DefaultHeaders::Instance().addHeader("Access-Control-Allow-Origin", "*");
  DefaultHeaders::Instance().addHeader("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
  DefaultHeaders::Instance().addHeader("Access-Control-Allow-Headers", "Content-Type");

  // Route: GET /
  server.on("/", HTTP_GET, [](AsyncWebServerRequest *request) {
    send_index_html(request);
  });

  // Routes: Captive Portal Auto-detection URLs
  server.on("/hotspot-detect.html", HTTP_GET, [](AsyncWebServerRequest *request) {
    send_index_html(request);
  });
  server.on("/generate_204", HTTP_GET, [](AsyncWebServerRequest *request) {
    request->redirect("http://192.168.4.1/");
  });
  server.on("/gen_204", HTTP_GET, [](AsyncWebServerRequest *request) {
    request->redirect("http://192.168.4.1/");
  });
  server.on("/ncsi.txt", HTTP_GET, [](AsyncWebServerRequest *request) {
    request->redirect("http://192.168.4.1/");
  });
  server.on("/canonical.html", HTTP_GET, [](AsyncWebServerRequest *request) {
    send_index_html(request);
  });

  // Route: GET /setup/status
  server.on("/setup/status", HTTP_GET, [](AsyncWebServerRequest *request) {
    JsonDocument doc;
    doc["configured"] = s_is_configured;
    doc["ssid"] = s_ap_ssid;
    String res;
    serializeJson(doc, res);
    request->send(200, "application/json", res);
  });

  // Route: POST /setup/password
  server.on("/setup/password", HTTP_POST, [](AsyncWebServerRequest *request) {},
    nullptr,
    [](AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total) {
      if (index == 0) {
        if (request->_tempObject) delete static_cast<std::string *>(request->_tempObject);
        request->_tempObject = new std::string();
      }
      if (request->_tempObject) {
        static_cast<std::string *>(request->_tempObject)->append(reinterpret_cast<const char *>(data), len);
      }
      if (index + len >= total && request->_tempObject) {
        std::string body = *static_cast<std::string *>(request->_tempObject);
        delete static_cast<std::string *>(request->_tempObject);
        request->_tempObject = nullptr;

        JsonDocument doc;
        DeserializationError err = deserializeJson(doc, body.c_str());
        if (err || !doc["password"].is<const char *>()) {
          request->send(400, "application/json", "{\"ok\":false,\"err\":\"invalid_json\"}");
          return;
        }

        const char *new_pass = doc["password"].as<const char *>();
        if (strlen(new_pass) < 8) {
          request->send(400, "application/json", "{\"ok\":false,\"err\":\"pass_too_short\"}");
          return;
        }

        net_set_password(new_pass);
        request->send(200, "application/json", "{\"ok\":true,\"msg\":\"rebooting\"}");

        // Delay 1.5s then restart ESP32 to start SoftAP with new WPA2 password
        xTaskCreate([](void *) {
          vTaskDelay(pdMS_TO_TICKS(1500));
          ESP.restart();
        }, "reboot", 2048, nullptr, 1, nullptr);
      }
    }
  );

  // Route: POST /setup/reset
  server.on("/setup/reset", HTTP_POST, [](AsyncWebServerRequest *request) {
    net_reset_setup();
    request->send(200, "application/json", "{\"ok\":true,\"msg\":\"resetting\"}");
    xTaskCreate([](void *) {
      vTaskDelay(pdMS_TO_TICKS(1500));
      ESP.restart();
    }, "reboot", 2048, nullptr, 1, nullptr);
  });

  // Route: GET /health
  server.on("/health", HTTP_GET, [](AsyncWebServerRequest *request) {
    request->send(200, "application/json", "{\"ok\":true,\"v\":1}");
  });

  // Route: GET /gallery (list or single item)
  server.on("/gallery", HTTP_GET, [](AsyncWebServerRequest *request) {
    if (request->hasParam("id")) {
      int id = request->getParam("id")->value().toInt();
      std::string json;
      if (storage_get_raw_json_by_id(id, json)) {
        request->send(200, "application/json", json.c_str());
        return;
      }
      request->send(404, "application/json", "{\"ok\":false,\"err\":\"not_found\"}");
      return;
    }

    auto items = storage_get_gallery_items();
    JsonDocument doc;
    JsonArray arr = doc.to<JsonArray>();
    for (const auto &it : items) {
      JsonObject obj = arr.add<JsonObject>();
      obj["id"] = it.id;
      obj["strokes"] = it.strokeCount;
      char bgHex[8];
      uint8_t r = ((it.bg >> 11) & 0x1F) * 255 / 31;
      uint8_t g = ((it.bg >> 5) & 0x3F) * 255 / 63;
      uint8_t b = (it.bg & 0x1F) * 255 / 31;
      snprintf(bgHex, sizeof(bgHex), "#%02X%02X%02X", r, g, b);
      obj["bg"] = bgHex;
    }
    String out;
    serializeJson(doc, out);
    request->send(200, "application/json", out);
  });

  // Route: POST /gallery/show?id=X
  server.on("/gallery/show", HTTP_POST, [](AsyncWebServerRequest *request) {
    if (!request->hasParam("id")) {
      request->send(400, "application/json", "{\"ok\":false,\"err\":\"missing_id\"}");
      return;
    }
    int id = request->getParam("id")->value().toInt();
    Drawing d;
    if (storage_load_drawing_by_id(id, d)) {
      if (s_selectCb) s_selectCb(d);
      request->send(200, "application/json", "{\"ok\":true}");
    } else {
      request->send(404, "application/json", "{\"ok\":false,\"err\":\"not_found\"}");
    }
  });

  // Route: POST /gallery/delete?id=X
  server.on("/gallery/delete", HTTP_POST, [](AsyncWebServerRequest *request) {
    if (!request->hasParam("id")) {
      request->send(400, "application/json", "{\"ok\":false,\"err\":\"missing_id\"}");
      return;
    }
    int id = request->getParam("id")->value().toInt();
    if (storage_delete_drawing_by_id(id)) {
      request->send(200, "application/json", "{\"ok\":true}");
    } else {
      request->send(404, "application/json", "{\"ok\":false,\"err\":\"not_found\"}");
    }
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

  // Catch-all route: redirects any unknown domain/path to http://192.168.4.1/ (Captive Portal)
  server.onNotFound([](AsyncWebServerRequest *request) {
    if (request->method() == HTTP_OPTIONS) {
      request->send(200);
    } else if (request->method() == HTTP_GET) {
      request->redirect("http://192.168.4.1/");
    } else {
      request->send(404, "text/plain", "Not Found");
    }
  });

  server.begin();
  Serial.println("[Web] HTTP Server started on port 80");
}

void net_poll(void) {
  dnsServer.processNextRequest();
}
