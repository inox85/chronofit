#include "setup_mode.h"
#include <WiFi.h>
#include <DNSServer.h>
#include <ESPAsyncWebServer.h>
#include "role.h"
#include "leds.h"
#include "board.h"
#include "esp_wifi.h"

static AsyncWebServer s_server(80);
static DNSServer      s_dns;
static volatile bool  s_restart = false;
static uint32_t       s_restartAtMs = 0;

static const char SETUP_PAGE[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="it">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Chronofit Lite — Setup</title>
<style>
  :root { --bg:#f4f6f8; --card:#fff; --fg:#1b2733; --muted:#5b6b7b; --accent:#0b6bcb; --accent2:#2e7d32; --line:#d8dee4; }
  @media (prefers-color-scheme: dark) {
    :root { --bg:#12181f; --card:#1c252e; --fg:#e8eef4; --muted:#9bacbd; --accent:#4c9aff; --accent2:#66bb6a; --line:#2c3844; }
  }
  * { box-sizing: border-box; }
  body { margin:0; font-family: system-ui, -apple-system, Segoe UI, Roboto, sans-serif; background:var(--bg); color:var(--fg); }
  main { max-width: 480px; margin: 0 auto; padding: 24px 16px 40px; }
  h1 { font-size: 1.4rem; margin: 0 0 4px; }
  p.sub { color: var(--muted); margin: 0 0 20px; }
  .card { background: var(--card); border: 1px solid var(--line); border-radius: 12px; padding: 16px; margin-bottom: 14px; }
  .card h2 { font-size: 1.1rem; margin: 0 0 6px; }
  .card p { margin: 0 0 12px; color: var(--muted); font-size: .95rem; line-height: 1.4; }
  button { width: 100%; padding: 14px; font-size: 1rem; font-weight: 600; border: 0; border-radius: 10px; color: #fff; cursor: pointer; }
  button.main { background: var(--accent); }
  button.cell { background: var(--accent2); }
  button:disabled { opacity: .5; }
  .sn { color: var(--muted); font-size: .85rem; text-align: center; margin-top: 18px; }
  #msg { text-align:center; margin-top: 12px; min-height: 1.4em; }
</style>
</head>
<body>
<main>
  <h1>Chronofit Lite</h1>
  <p class="sub">Scheda appena programmata: scegli a cosa serve. Potrai cambiarlo in seguito. / Newly flashed board: choose its role. You can change it later.</p>

  <div class="card">
    <h2>Main &mdash; centrale</h2>
    <p>Gestisce la console web, le sessioni e le gare, e raccoglie i passaggi delle fotocellule. Ne serve una per impianto.<br><i>Console, sessions and races; collects the passes of the photocells. One per system.</i></p>
    <button class="main" onclick="setRole('main')">Usa come Main</button>
  </div>

  <div class="card">
    <h2>Cell &mdash; fotocellula satellite</h2>
    <p>Rileva il passaggio e lo invia via WiFi alla Main. Si configura dalla sua pagina (192.168.11.1) e si abbina dalla console della Main.<br><i>Detects the pass and sends it to the Main over WiFi. Configure it from its own page (192.168.11.1), then pair it from the Main console.</i></p>
    <button class="cell" onclick="setRole('cell')">Usa come Cell</button>
  </div>

  <div id="msg"></div>
  <div class="sn">Seriale / Serial: %SERIAL%</div>
</main>
<script>
async function setRole(role) {
  const label = role === 'main' ? 'Main' : 'Cell';
  if (!confirm('Impostare questa scheda come ' + label + '? / Set this board as ' + label + '?')) return;
  document.querySelectorAll('button').forEach(b => b.disabled = true);
  const msg = document.getElementById('msg');
  try {
    const r = await fetch('/setRole?role=' + role);
    if (!r.ok) throw new Error(r.status);
    msg.textContent = 'Ruolo salvato, riavvio in corso… / Role saved, rebooting…';
  } catch (e) {
    msg.textContent = 'Errore, riprova / Error, try again';
    document.querySelectorAll('button').forEach(b => b.disabled = false);
  }
}
</script>
</body>
</html>
)HTML";

void setupModeBegin() {
  // Pulsanti e LED: nessuna funzione in setup, solo l'indicazione "in attesa"
  ledsBegin();

  WiFi.persistent(false);
  WiFi.mode(WIFI_AP);
  String ssid = "ChronofitLite_Setup_" + boardSerial().substring(6);
  WiFi.softAP(ssid.c_str());   // AP aperta: serve solo per questa scelta una tantum
  esp_wifi_set_ps(WIFI_PS_NONE);
  IPAddress ip = WiFi.softAPIP();
  Serial.printf("Setup: AP %s, pagina su http://%s/\n", ssid.c_str(), ip.toString().c_str());

  // Portale captive: ogni nome risolve alla scheda, così il telefono apre la pagina da solo
  s_dns.start(53, "*", ip);

  s_server.on("/", HTTP_GET, [](AsyncWebServerRequest *request) {
    String page = FPSTR(SETUP_PAGE);
    page.replace("%SERIAL%", boardSerial());
    request->send(200, "text/html", page);
  });

  s_server.on("/setRole", HTTP_GET, [](AsyncWebServerRequest *request) {
    String r = request->hasParam("role") ? request->getParam("role")->value() : "";
    if (r == "main") roleSet(ROLE_MAIN);
    else if (r == "cell") roleSet(ROLE_CELL);
    else {
      request->send(400, "text/plain", "Bad role");
      return;
    }
    request->send(200, "text/plain", "OK");
    s_restartAtMs = millis() + 800;
    s_restart = true;
  });

  // Tutto il resto torna alla pagina (portale captive)
  s_server.onNotFound([ip](AsyncWebServerRequest *request) {
    request->redirect("http://" + ip.toString() + "/");
  });

  s_server.begin();
}

void setupModeLoop() {
  s_dns.processNextRequest();

  // LED: i 4 viola a lampeggio lento = scheda senza ruolo, in attesa di scelta
  const bool on = (millis() % 1500) < 750;
  for (int i = 0; i < NUM_LEDS; i++) ledSetRgb(i, on ? 90 : 0, 0, on ? 130 : 0);
  ledsShow();

  if (s_restart && (int32_t)(millis() - s_restartAtMs) >= 0) {
    ESP.restart();
  }
  delay(5);
}
