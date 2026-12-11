// The look of the web pages, to match the screen: near-black with a faint dot
// grid and scanlines, chamfered panels with accent corner marks, uppercase
// labels, and Chakra Petch served from flash. The accent colour comes from the
// device (webPageHead), so the pages follow the theme setting.
#include "app.h"

namespace {

const char WEB_CSS[] PROGMEM = R"CSS(
@font-face{font-family:CP;src:url(/f/m.woff) format('woff');font-weight:400 500;font-display:swap}
@font-face{font-family:CP;src:url(/f/sb.woff) format('woff');font-weight:600 900;font-display:swap}
:root{color-scheme:dark;--accent:#5edcd0;--accent-rgb:94,220,208;--bg:#04070d;--panel:#0a1020;--panel2:#0e1628;--field:#050a14;--line:#1c2a42;--text:#e6edf6;--dim:#8796b0;--muted:#64748b;--danger:#ff3b5c;--cut:14px}
*{box-sizing:border-box}
html{background:var(--bg)}
body{margin:0;color:var(--text);font:500 15px/1.45 CP,system-ui,sans-serif;background:var(--bg) radial-gradient(rgba(var(--accent-rgb),.12) 1px,transparent 1.6px) 0 0/24px 24px fixed}
body::before{content:'';position:fixed;inset:0;pointer-events:none;z-index:9;background:repeating-linear-gradient(0deg,rgba(255,255,255,.02) 0 1px,transparent 1px 3px)}
.wrap{max-width:1000px;margin:0 auto;padding:24px 16px 48px}
.wrap.narrow{max-width:560px}
[hidden]{display:none!important}
.kind{margin-bottom:10px}
.hero,.panel{position:relative;border:1px solid var(--line);background:linear-gradient(160deg,var(--panel2),var(--panel));clip-path:polygon(0 0,calc(100% - var(--cut)) 0,100% var(--cut),100% 100%,var(--cut) 100%,0 calc(100% - var(--cut)))}
.hero::before,.hero::after,.panel::before,.panel::after{content:'';position:absolute;width:16px;height:16px;pointer-events:none}
.hero::before,.panel::before{top:-1px;left:-1px;border-top:2px solid var(--accent);border-left:2px solid var(--accent)}
.hero::after,.panel::after{bottom:-1px;right:-1px;border-bottom:2px solid var(--accent);border-right:2px solid var(--accent)}
.hero{margin-bottom:18px;padding:20px 22px}
.hero h1{margin:0 0 6px;font-size:30px;font-weight:700;letter-spacing:.18em;text-transform:uppercase;color:var(--accent);text-shadow:0 0 18px rgba(var(--accent-rgb),.5)}
.hero p{margin:0;color:var(--dim);font-size:14px}
.brand{display:flex;align-items:center;gap:16px;margin-bottom:10px}
.brand h1{margin:0;line-height:1}
.logo{flex:none;width:48px;height:48px;color:var(--accent);filter:drop-shadow(0 0 7px rgba(var(--accent-rgb),.5))}
.ip{display:inline-flex;align-items:center;gap:8px;margin-top:14px;padding:6px 12px;border:1px solid rgba(var(--accent-rgb),.35);background:rgba(var(--accent-rgb),.06);font-size:13px;letter-spacing:.04em}
.ip::before{content:'\25CF';color:var(--accent);text-shadow:0 0 8px var(--accent)}
.layout{display:grid;grid-template-columns:1.15fr .85fr;gap:16px;align-items:start}
.stack{display:grid;gap:16px}
.panel{padding:18px}
.panel h1{margin:0 0 10px;font-size:20px;font-weight:700;letter-spacing:.16em;text-transform:uppercase;color:var(--accent)}
.panel-toggle{width:100%;display:flex;align-items:center;justify-content:space-between;gap:12px;margin:0;padding:0;border:none;background:none;color:var(--text);cursor:pointer;text-align:left;clip-path:none;box-shadow:none;text-transform:none;letter-spacing:0}
.panel-toggle:hover{filter:none;color:#fff}
.panel h2{flex:1;margin:0;font-size:15px;font-weight:700;letter-spacing:.16em;text-transform:uppercase}
.panel h2::before{content:'// ';color:var(--accent)}
.panel-chevron{color:var(--dim);transition:transform .18s}
.panel.collapsed .panel-chevron{transform:rotate(-90deg)}
.panel-body{margin-top:14px}
.panel.collapsed .panel-body{display:none}
.panel p{margin:0 0 14px;color:var(--dim);font-size:13px}
.grid{display:grid;grid-template-columns:1fr 1fr;gap:14px}
.grid-3{display:grid;grid-template-columns:1fr 1fr 1fr;gap:14px}
.label{display:block;margin:0 0 6px;color:var(--dim);font-size:11px;font-weight:600;letter-spacing:.14em;text-transform:uppercase}
textarea,input,select{width:100%;padding:10px 12px;border:1px solid var(--line);border-radius:0;background:var(--field);color:var(--text);font:inherit;outline:none;transition:border-color .15s,box-shadow .15s}
textarea:focus,input:focus,select:focus{border-color:var(--accent);box-shadow:0 0 0 1px var(--accent),0 0 16px rgba(var(--accent-rgb),.25)}
textarea{min-height:170px;resize:vertical}
select{appearance:none;padding-right:30px;background:var(--field) linear-gradient(45deg,transparent 50%,var(--accent) 50%) no-repeat calc(100% - 16px) 52%/5px 5px}
select:disabled{opacity:.35}
input[type=checkbox]{width:16px;height:16px;padding:0;accent-color:var(--accent)}
.check{display:flex;align-items:center;gap:10px;color:var(--text)}
button{margin-top:18px;padding:12px 22px;border:none;background:var(--accent);color:#02070b;font:700 14px CP,system-ui,sans-serif;letter-spacing:.14em;text-transform:uppercase;cursor:pointer;clip-path:polygon(0 0,calc(100% - 10px) 0,100% 10px,100% 100%,10px 100%,0 calc(100% - 10px));transition:filter .15s}
button:hover{filter:brightness(1.15)}
.danger{background:var(--danger)}
.linkbtn{display:inline-block;margin-top:18px;padding:11px 18px;border:1px solid var(--accent);color:var(--accent);font-size:14px;font-weight:700;letter-spacing:.14em;text-transform:uppercase;text-decoration:none}
.linkbtn:hover{background:rgba(var(--accent-rgb),.1)}
a{color:var(--accent)}
progress{width:100%;margin-top:16px;accent-color:var(--accent)}
.muted{color:var(--dim);font-size:13px}
.footer-note{margin-top:10px;color:var(--muted);font-size:12px}
.settings-block{margin-top:18px;padding-top:16px;border-top:1px dashed var(--line)}
.settings-block:first-of-type{margin-top:0;padding-top:0;border-top:none}
.settings-title{display:block;margin:0 0 6px;color:var(--text);font-size:13px;font-weight:700;letter-spacing:.12em;text-transform:uppercase}
.settings-desc{margin:0 0 12px;color:var(--dim);font-size:12px}
.color-stack{display:grid;gap:14px}
.color-row{display:grid;grid-template-columns:120px 1fr;gap:12px;align-items:center}
.color-meta{display:flex;align-items:center;justify-content:space-between;gap:10px}
.color-meta .label{margin:0;color:var(--text)}
.color-value{color:var(--dim);font-size:12px;white-space:nowrap}
.swatch-row{display:flex;flex-wrap:wrap;gap:8px}
.swatch{width:24px;height:24px;border:1px solid rgba(255,255,255,.22);cursor:pointer;position:relative}
.swatch input{display:none}
.swatch.active{box-shadow:0 0 0 2px var(--bg),0 0 0 4px var(--accent),0 0 12px rgba(var(--accent-rgb),.5)}
.timer-slot-grid{display:grid;grid-template-columns:1fr 1fr 1fr;gap:10px;margin-top:14px}
.timer-slot{border:1px solid var(--line);background:var(--field);padding:10px}
.timer-slot-head{margin-bottom:8px;color:var(--dim);font-size:11px;letter-spacing:.14em;text-transform:uppercase}
.timer-slot-input{display:flex;align-items:center;gap:8px}
.timer-slot input{text-align:center;font-weight:700}
.timer-unit{color:var(--dim);font-size:12px}
.notice{margin:0 0 16px;padding:12px 16px;border-left:3px solid;font-size:14px}
.notice.ok{background:rgba(0,224,138,.07);border-color:#00e08a;color:#b7f5d3}
.notice.bad{background:rgba(255,59,92,.08);border-color:var(--danger);color:#fecdd3}
.net-panel{margin-top:16px}
.kv{display:grid;grid-template-columns:auto 1fr;gap:6px 14px;margin-bottom:6px;font-size:13px}
.kv span:nth-child(odd){align-self:center;color:var(--dim);font-size:11px;letter-spacing:.12em;text-transform:uppercase}
@media(max-width:480px){.brand{gap:12px}.brand h1{font-size:24px;letter-spacing:.12em}.logo{width:40px;height:40px}}
@media(max-width:820px){.layout{grid-template-columns:1fr}.grid,.grid-3,.timer-slot-grid{grid-template-columns:1fr}.color-row{grid-template-columns:1fr}}
)CSS";

// drawLogo() (display.cpp) as an SVG, in whatever text colour it's given.
const char LOGO_SHAPES[] PROGMEM =
    "<path d='M6 6H72L86 20V86H20L6 72Z' fill='#0a1020' stroke='currentColor' stroke-width='5'/>"
    "<path d='M26 31h11v18H26zM55 31h11v18H55z' fill='currentColor'/>"
    "<path d='M28 57v9h36v-9' fill='none' stroke='#ff2bd6' stroke-width='6'/>";

String logoShapes() {
  String shapes = FPSTR(LOGO_SHAPES);
  if (logoSmileIsCyan()) shapes.replace("#ff2bd6", "#00ffff");
  return shapes;
}

// Static files: the stylesheet's URL carries the firmware ID, so it can be
// cached for good; the fonts never change between builds.
void sendStatic(const char* type, const uint8_t* data, size_t len, const char* cache) {
  server.sendHeader("Cache-Control", cache);
  server.send_P(200, type, (PGM_P)data, len);
}

}  // namespace

String webLogo() {
  return String("<svg class='logo' viewBox='0 0 92 92' aria-hidden='true'>") + logoShapes() + "</svg>";
}

String webPageHead(const char* title) {
  uint8_t r = ((COL_ACCENT >> 11) & 0x1F) * 255 / 31;
  uint8_t g = ((COL_ACCENT >> 5) & 0x3F) * 255 / 63;
  uint8_t b = (COL_ACCENT & 0x1F) * 255 / 31;
  char color[8];
  snprintf(color, sizeof(color), "#%02x%02x%02x", r, g, b);
  // The browser tab's icon can't read the page's colours, so it gets its own.
  String icon = String("<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 92 92' color='") + color + "'>" +
                logoShapes() + "</svg>";
  icon.replace("#", "%23");  // the rest is allowed in a data: address
  char head[480];
  snprintf(head, sizeof(head),
           "<!doctype html><html><head><meta charset='utf-8'>"
           "<meta name='viewport' content='width=device-width,initial-scale=1'>"
           "<title>%s</title><link rel='stylesheet' href='/style.css?v=%s'>"
           "<style>:root{--accent:%s;--accent-rgb:%u,%u,%u}</style>",
           title, firmwareImageId().c_str(), color, r, g, b);
  return String(head) + "<link rel=\"icon\" href=\"data:image/svg+xml," + icon + "\"></head>";
}

void registerWebStyleRoutes() {
  server.on("/style.css", HTTP_GET, []() {
    sendStatic("text/css", (const uint8_t*)WEB_CSS, strlen_P(WEB_CSS), "public, max-age=31536000, immutable");
  });
  server.on("/f/m.woff", HTTP_GET, []() {
    sendStatic("font/woff", WEB_FONT_MEDIUM, WEB_FONT_MEDIUM_LEN, "public, max-age=2592000");
  });
  server.on("/f/sb.woff", HTTP_GET, []() {
    sendStatic("font/woff", WEB_FONT_SEMIBOLD, WEB_FONT_SEMIBOLD_LEN, "public, max-age=2592000");
  });
}
