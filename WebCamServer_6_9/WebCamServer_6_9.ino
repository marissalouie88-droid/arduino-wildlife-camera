#include "esp_camera.h"
#include <WiFi.h>
#include "esp_http_server.h"
#include "arduino_secrets.h"

#define PWDN_GPIO_NUM   20
#define RESET_GPIO_NUM  -1
#define XCLK_GPIO_NUM   47
#define SIOD_GPIO_NUM   45
#define SIOC_GPIO_NUM   42
#define Y9_GPIO_NUM     38
#define Y8_GPIO_NUM     48
#define Y7_GPIO_NUM     46
#define Y6_GPIO_NUM     18
#define Y5_GPIO_NUM     14
#define Y4_GPIO_NUM     12
#define Y3_GPIO_NUM     13
#define Y2_GPIO_NUM     17
#define VSYNC_GPIO_NUM  40
#define HREF_GPIO_NUM   39
#define PCLK_GPIO_NUM   21

#define PART_BOUNDARY "123456789000000000000987654321"
static const char* STREAM_CONTENT_TYPE = "multipart/x-mixed-replace;boundary=" PART_BOUNDARY;
static const char* STREAM_BOUNDARY     = "\r\n--" PART_BOUNDARY "\r\n";
static const char* STREAM_PART         = "Content-Type: image/jpeg\r\nContent-Length: %u\r\n\r\n";

httpd_handle_t camera_httpd = NULL;
httpd_handle_t stream_httpd = NULL;

// ─── Web Interface ────────────────────────────────────────────────────────────
static const char INDEX_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Wildlife Camera</title>
<style>
*{box-sizing:border-box;margin:0;padding:0}
body{background:#0d1117;color:#e6edf3;font-family:Arial,sans-serif}
h1{text-align:center;padding:16px 0;color:#58a6ff;letter-spacing:2px;font-size:20px}
#wrap{display:flex;justify-content:center;padding:0 16px 14px}
#stream{max-width:100%;max-height:62vh;border-radius:8px;border:2px solid #21262d;background:#000}
.ctrl{max-width:700px;margin:0 auto;padding:0 16px 48px}
.presets{display:flex;gap:8px;margin-bottom:16px;flex-wrap:wrap}
.pb{flex:1;min-width:120px;padding:11px 4px;border:none;border-radius:6px;cursor:pointer;font-weight:bold;font-size:13px;transition:.15s}
.pb:hover{filter:brightness(1.2)}
.uw{background:#0077b6;color:#fff}
.ld{background:#2d6a4f;color:#fff}
.nt{background:#4c1d95;color:#fff}
.sec{background:#161b22;border:1px solid #21262d;border-radius:8px;padding:14px;margin-bottom:12px}
.sec h3{color:#58a6ff;font-size:11px;text-transform:uppercase;letter-spacing:1.5px;margin-bottom:12px}
.row{display:flex;align-items:center;gap:10px;margin-bottom:9px}
.row:last-child{margin-bottom:0}
.row label{width:125px;font-size:12px;color:#8b949e;flex-shrink:0}
.row input[type=range]{flex:1;accent-color:#58a6ff}
.row select{flex:1;background:#21262d;color:#e6edf3;border:1px solid #30363d;border-radius:4px;padding:5px 8px;font-size:12px}
.val{width:38px;text-align:right;font-size:12px;color:#58a6ff;flex-shrink:0}
/* toggle switch */
.sw{position:relative;width:36px;height:20px;flex-shrink:0}
.sw input{opacity:0;width:0;height:0}
.sl{position:absolute;inset:0;background:#30363d;border-radius:10px;cursor:pointer;transition:.2s}
.sl:before{content:'';position:absolute;width:14px;height:14px;background:#fff;border-radius:50%;top:3px;left:3px;transition:.2s}
input:checked+.sl{background:#58a6ff}
input:checked+.sl:before{left:19px}
.snapbtn{display:block;width:100%;padding:13px;background:#238636;color:#fff;border:none;border-radius:6px;font-size:15px;font-weight:bold;cursor:pointer;margin-top:16px;transition:.15s}
.snapbtn:hover{background:#2ea043}
.badge{display:inline-block;padding:2px 8px;border-radius:4px;font-size:11px;font-weight:bold;margin-left:8px;vertical-align:middle}
.badge-uw{background:#023e8a;color:#90e0ef}
.badge-ld{background:#1b4332;color:#95d5b2}
.badge-nt{background:#240046;color:#d0a8ff}
#active-preset{margin-bottom:4px;font-size:12px;color:#8b949e;text-align:center}
</style>
</head>
<body>
<h1>🎥 Wildlife Camera</h1>
<div id="wrap"><img id="stream" alt="Loading stream..."></div>
<div class="ctrl">

<div class="sec">
<h3>Presets</h3>
<p id="active-preset">Active: <span id="preset-name">—</span></p>
<div class="presets">
  <button class="pb uw" onclick="preset('underwater')">🌊 Underwater</button>
  <button class="pb ld" onclick="preset('land')">🌿 Land / Daylight</button>
  <button class="pb nt" onclick="preset('night')">🌙 Night</button>
</div>
</div>

<div class="sec">
<h3>Image</h3>
<div class="row"><label>Resolution</label>
<select id="framesize" onchange="cmd('framesize',this.value)">
  <option value="5">QVGA  320×240</option>
  <option value="6">CIF   400×296</option>
  <option value="7" selected>VGA  640×480</option>
  <option value="8">SVGA  800×600</option>
  <option value="9">XGA  1024×768</option>
  <option value="10">SXGA 1280×1024</option>
</select></div>
<div class="row"><label>JPEG Quality</label>
  <input type="range" id="quality" min="4" max="63" value="12"
    oninput="upd(this);cmd('quality',this.value)">
  <span class="val" id="quality-v">12</span></div>
<div class="row"><label>Brightness</label>
  <input type="range" id="brightness" min="-2" max="2" value="0"
    oninput="upd(this);cmd('brightness',this.value)">
  <span class="val" id="brightness-v">0</span></div>
<div class="row"><label>Contrast</label>
  <input type="range" id="contrast" min="-2" max="2" value="0"
    oninput="upd(this);cmd('contrast',this.value)">
  <span class="val" id="contrast-v">0</span></div>
<div class="row"><label>Saturation</label>
  <input type="range" id="saturation" min="-2" max="2" value="0"
    oninput="upd(this);cmd('saturation',this.value)">
  <span class="val" id="saturation-v">0</span></div>
</div>

<div class="sec">
<h3>White Balance</h3>
<div class="row"><label>Auto WB</label>
  <label class="sw"><input type="checkbox" id="awb" checked
    onchange="cmd('awb',+this.checked)"><span class="sl"></span></label></div>
<div class="row"><label>WB Mode</label>
  <select id="wb_mode" onchange="cmd('wb_mode',this.value)">
    <option value="0">Auto</option>
    <option value="1">Sunny</option>
    <option value="2">Cloudy</option>
    <option value="3">Office</option>
    <option value="4">Home</option>
  </select></div>
</div>

<div class="sec">
<h3>Exposure &amp; Gain</h3>
<div class="row"><label>Auto Exposure</label>
  <label class="sw"><input type="checkbox" id="aec" checked
    onchange="cmd('aec',+this.checked)"><span class="sl"></span></label></div>
<div class="row"><label>Night Mode</label>
  <label class="sw"><input type="checkbox" id="aec2"
    onchange="cmd('aec2',+this.checked)"><span class="sl"></span></label></div>
<div class="row"><label>Exposure</label>
  <input type="range" id="aec_value" min="0" max="1200" value="300"
    oninput="upd(this);cmd('aec_value',this.value)">
  <span class="val" id="aec_value-v">300</span></div>
<div class="row"><label>Auto Gain</label>
  <label class="sw"><input type="checkbox" id="agc" checked
    onchange="cmd('agc',+this.checked)"><span class="sl"></span></label></div>
<div class="row"><label>Gain</label>
  <input type="range" id="agc_gain" min="0" max="30" value="0"
    oninput="upd(this);cmd('agc_gain',this.value)">
  <span class="val" id="agc_gain-v">0</span></div>
</div>

<div class="sec">
<h3>Orientation</h3>
<div class="row"><label>H-Mirror</label>
  <label class="sw"><input type="checkbox" id="hmirror"
    onchange="cmd('hmirror',+this.checked)"><span class="sl"></span></label></div>
<div class="row"><label>V-Flip</label>
  <label class="sw"><input type="checkbox" id="vflip"
    onchange="cmd('vflip',+this.checked)"><span class="sl"></span></label></div>
</div>

<button class="snapbtn" onclick="snap()">📸 Save Snapshot</button>
</div>

<script>
// Point stream at port 81
document.getElementById('stream').src = 'http://' + location.hostname + ':81/stream';

function cmd(p, v) { fetch('/cmd?var=' + p + '&val=' + v); }
function upd(e)     { document.getElementById(e.id + '-v').textContent = e.value; }
function sldr(id,v) { const e=document.getElementById(id); if(e){e.value=v;upd(e);} }
function sel(id,v)  { const e=document.getElementById(id); if(e) e.value=v; }
function chk(id,v)  { const e=document.getElementById(id); if(e) e.checked=!!v; }

// Preset definitions
// Underwater: boost saturation & contrast (water absorbs red/yellow),
//             Cloudy WB adds warmth to fight blue cast, slight brightness lift.
// Land:       balanced defaults, Sunny WB for natural daylight colour.
// Night:      Night Mode (AEC2) + high gain/exposure for low light.
const PRESETS = {
  underwater: { label:'🌊 Underwater',
    brightness:1, contrast:2, saturation:2,
    awb:1, wb_mode:2,
    aec:1, aec2:0, aec_value:400, agc:1, agc_gain:5,
    hmirror:0, vflip:0 },
  land: { label:'🌿 Land / Daylight',
    brightness:0, contrast:0, saturation:0,
    awb:1, wb_mode:1,
    aec:1, aec2:0, aec_value:300, agc:1, agc_gain:0,
    hmirror:0, vflip:0 },
  night: { label:'🌙 Night',
    brightness:1, contrast:1, saturation:-1,
    awb:1, wb_mode:0,
    aec:1, aec2:1, aec_value:1000, agc:1, agc_gain:25,
    hmirror:0, vflip:0 }
};

const TOGGLES = ['awb','aec','aec2','agc','hmirror','vflip'];
const SELECTS  = ['wb_mode','framesize'];

function preset(name) {
  const p = PRESETS[name];
  for (const [k, v] of Object.entries(p)) {
    if (k === 'label') continue;
    if (TOGGLES.includes(k)) chk(k, v);
    else if (SELECTS.includes(k)) sel(k, v);
    else sldr(k, v);
    cmd(k, v);
  }
  document.getElementById('preset-name').textContent = p.label;
}

function snap() { window.location.href = '/snapshot'; }
</script>
</body>
</html>
)rawliteral";

// ─── HTTP Handlers ────────────────────────────────────────────────────────────
static esp_err_t index_handler(httpd_req_t *req) {
  httpd_resp_set_type(req, "text/html");
  return httpd_resp_send(req, INDEX_HTML, strlen(INDEX_HTML));
}

static esp_err_t cmd_handler(httpd_req_t *req) {
  char buf[128], var[32], val[32];
  int qlen = httpd_req_get_url_query_len(req) + 1;
  if (qlen > 1 && qlen <= (int)sizeof(buf)) {
    if (httpd_req_get_url_query_str(req, buf, qlen) == ESP_OK &&
        httpd_query_key_value(buf, "var", var, sizeof(var)) == ESP_OK &&
        httpd_query_key_value(buf, "val", val, sizeof(val)) == ESP_OK) {
      sensor_t *s = esp_camera_sensor_get();
      int v = atoi(val);
      if      (!strcmp(var, "framesize"))  s->set_framesize(s, (framesize_t)v);
      else if (!strcmp(var, "quality"))    s->set_quality(s, v);
      else if (!strcmp(var, "brightness")) s->set_brightness(s, v);
      else if (!strcmp(var, "contrast"))   s->set_contrast(s, v);
      else if (!strcmp(var, "saturation")) s->set_saturation(s, v);
      else if (!strcmp(var, "awb"))        s->set_whitebal(s, v);
      else if (!strcmp(var, "wb_mode"))    s->set_wb_mode(s, v);
      else if (!strcmp(var, "aec"))        s->set_exposure_ctrl(s, v);
      else if (!strcmp(var, "aec2"))       s->set_aec2(s, v);
      else if (!strcmp(var, "aec_value"))  s->set_aec_value(s, v);
      else if (!strcmp(var, "agc"))        s->set_gain_ctrl(s, v);
      else if (!strcmp(var, "agc_gain"))   s->set_agc_gain(s, v);
      else if (!strcmp(var, "hmirror"))    s->set_hmirror(s, v);
      else if (!strcmp(var, "vflip"))      s->set_vflip(s, v);
    }
  }
  httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");
  return httpd_resp_send(req, NULL, 0);
}

static esp_err_t snapshot_handler(httpd_req_t *req) {
  camera_fb_t *fb = esp_camera_fb_get();
  if (!fb) return httpd_resp_send_500(req);
  httpd_resp_set_type(req, "image/jpeg");
  httpd_resp_set_hdr(req, "Content-Disposition", "attachment; filename=snapshot.jpg");
  esp_err_t res = httpd_resp_send(req, (const char *)fb->buf, fb->len);
  esp_camera_fb_return(fb);
  return res;
}

static esp_err_t stream_handler(httpd_req_t *req) {
  camera_fb_t *fb = NULL;
  esp_err_t res = ESP_OK;
  char part_buf[64];

  res = httpd_resp_set_type(req, STREAM_CONTENT_TYPE);
  if (res != ESP_OK) return res;

  while (true) {
    fb = esp_camera_fb_get();
    if (!fb) { res = ESP_FAIL; break; }

    if (httpd_resp_send_chunk(req, STREAM_BOUNDARY, strlen(STREAM_BOUNDARY)) == ESP_OK) {
      size_t hlen = snprintf(part_buf, sizeof(part_buf), STREAM_PART, fb->len);
      res = httpd_resp_send_chunk(req, part_buf, hlen);
    }
    if (res == ESP_OK)
      res = httpd_resp_send_chunk(req, (const char *)fb->buf, fb->len);

    esp_camera_fb_return(fb);
    if (res != ESP_OK) break;
  }
  return res;
}

// ─── Server Startup ───────────────────────────────────────────────────────────
void startServers() {
  // Port 80 — UI, commands, snapshots
  httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
  cfg.server_port = 80;

  httpd_uri_t index_uri = { "/",         HTTP_GET, index_handler,    NULL };
  httpd_uri_t cmd_uri   = { "/cmd",      HTTP_GET, cmd_handler,      NULL };
  httpd_uri_t snap_uri  = { "/snapshot", HTTP_GET, snapshot_handler, NULL };

  if (httpd_start(&camera_httpd, &cfg) == ESP_OK) {
    httpd_register_uri_handler(camera_httpd, &index_uri);
    httpd_register_uri_handler(camera_httpd, &cmd_uri);
    httpd_register_uri_handler(camera_httpd, &snap_uri);
  }

  // Port 81 — MJPEG stream (separate so controls never block)
  cfg.server_port = 81;
  cfg.ctrl_port   = 32769;
  httpd_uri_t stream_uri = { "/stream", HTTP_GET, stream_handler, NULL };
  if (httpd_start(&stream_httpd, &cfg) == ESP_OK) {
    httpd_register_uri_handler(stream_httpd, &stream_uri);
  }
}

// ─── Setup ────────────────────────────────────────────────────────────────────
void setup() {
  Serial.begin(115200);
  delay(1000);

  camera_config_t config;
  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer   = LEDC_TIMER_0;
  config.pin_d0       = Y2_GPIO_NUM;
  config.pin_d1       = Y3_GPIO_NUM;
  config.pin_d2       = Y4_GPIO_NUM;
  config.pin_d3       = Y5_GPIO_NUM;
  config.pin_d4       = Y6_GPIO_NUM;
  config.pin_d5       = Y7_GPIO_NUM;
  config.pin_d6       = Y8_GPIO_NUM;
  config.pin_d7       = Y9_GPIO_NUM;
  config.pin_xclk     = XCLK_GPIO_NUM;
  config.pin_pclk     = PCLK_GPIO_NUM;
  config.pin_vsync    = VSYNC_GPIO_NUM;
  config.pin_href     = HREF_GPIO_NUM;
  config.pin_sscb_sda = SIOD_GPIO_NUM;
  config.pin_sscb_scl = SIOC_GPIO_NUM;
  config.pin_pwdn     = PWDN_GPIO_NUM;
  config.pin_reset    = RESET_GPIO_NUM;
  config.xclk_freq_hz = 20000000;
  config.pixel_format = PIXFORMAT_JPEG;
  config.frame_size   = FRAMESIZE_VGA;
  config.jpeg_quality = 12;
  config.fb_count     = 1;
  config.grab_mode    = CAMERA_GRAB_WHEN_EMPTY;
  config.fb_location  = CAMERA_FB_IN_DRAM;

  esp_err_t err = esp_camera_init(&config);
  if (err != ESP_OK) {
    Serial.printf("Camera init failed: 0x%x\n", err);
    return;
  }
  Serial.println("Camera OK");

  WiFi.begin(SECRET_SSID, SECRET_PASS);
  Serial.print("Connecting");
  while (WiFi.status() != WL_CONNECTED) { delay(500); Serial.print("."); }
  Serial.printf("\nOpen: http://%s\n", WiFi.localIP().toString().c_str());

  startServers();
}

void loop() { delay(1); }
