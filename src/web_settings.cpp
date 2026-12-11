// The settings web page (GET /) and saving it (POST /save).
#include "app.h"

// =========================================================
// WEB SERVER
// =========================================================
namespace {

// Sends a page to the browser in small chunks as it is written, so the whole
// page (about 26 KB) never has to sit in memory at once.
class ChunkedResponse : public Print {
 public:
  explicit ChunkedResponse(WebServer& web) : web_(web) {}

  void begin(int code, const char* contentType) {
    web_.setContentLength(CONTENT_LENGTH_UNKNOWN);
    web_.send(code, contentType, "");
  }

  size_t write(uint8_t c) override {
    buf_[len_++] = (char)c;
    if (len_ == sizeof(buf_)) sendBuffered();
    return 1;
  }

  size_t write(const uint8_t* data, size_t size) override {
    for (size_t i = 0; i < size; i++) write(data[i]);
    return size;
  }

  void end() {
    sendBuffered();
    web_.sendContent("");  // final empty chunk ends the response
  }

 private:
  void sendBuffered() {
    if (len_ == 0) return;
    web_.sendContent(buf_, len_);
    len_ = 0;
  }

  WebServer& web_;
  char buf_[1024];
  size_t len_ = 0;
};

const char* const COLOR_KEYS[] = {"standard", "ice", "white", "cyan", "mint", "green", "blue", "purple",
                                   "pink", "orange", "amber", "red", "neoncyan", "magenta", "acid"};
const char* const THEME_KEYS[] = {"neon", "slate", "deep", "nordic", "forest", "coffee",
                                   "soft", "midnight", "graphite", "garnet", "ochre"};

// One row of colour swatches (radio buttons styled as dots).
void printSwatches(Print& page, const char* field, const String& selected,
                   const char* const* keys, size_t count, bool themeColors) {
  for (size_t i = 0; i < count; i++) {
    bool on = selected == keys[i];
    String css = themeColors ? themePreviewCss(keys[i]) : accentPreviewCss(keys[i]);
    page.printf("<label class='swatch%s' style='background:%s;'><input type='radio' name='%s' value='%s'%s></label>",
                on ? " active" : "", css.c_str(), field, keys[i], on ? " checked" : "");
  }
}

}  // namespace

// Screens: a name and 3 rows per screen. A full-width widget in a row's left
// cell takes the whole row, so the page greys out the right-hand cell then.
void printScreensPanel(Print& page) {
  page.print("<div class='panel' data-panel='screens'>");
  page.print("<button type='button' class='panel-toggle' aria-expanded='true'><h2>Screens</h2><span class='panel-chevron'>&#9662;</span></button>");
  page.print("<div class='panel-body'>");
  page.print("<p>Up to four widget screens. On Ghostlight, tap <b>Home</b> or the title bar to go to the next one. Screens with no widgets are skipped.</p>");
  for (int s = 0; s < SCREEN_COUNT; s++) {
    const ScreenConfig& screen = screens[s];
    page.printf("<div class='settings-block'><span class='settings-title'>Screen %d</span>", s + 1);
    page.printf("<div class='grid'><div style='grid-column:1 / -1;'><label class='label'>Name</label>"
                "<input name='s%dname' maxlength='16' placeholder='%s' value='%s'></div>",
                s, s == 0 ? "Your nickname, or Ghostlight" : (String("Screen ") + (s + 1)).c_str(),
                htmlEscape(screen.name).c_str());
    const char* rowNames[3] = {"Top", "Middle", "Bottom"};
    for (int row = 0; row < CELLS_PER_SCREEN / 2; row++) {
      int left = row * 2;
      page.printf("<div><label class='label'>%s left</label><select name='s%dc%d' data-pair='s%dc%d'>", rowNames[row], s, left, s, left + 1);
      appendWidgetOptions(page, screen.cells[left], true);
      page.printf("</select></div><div><label class='label'>%s right</label><select name='s%dc%d'>", rowNames[row], s, left + 1);
      appendWidgetOptions(page, screen.cells[left + 1], false);
      page.print("</select></div>");
    }
    page.print("</div></div>");
  }
  page.print("</div></div>");
}

String integrationStatusText(bool configured, bool connected, const char* problem, const String& good) {
  if (!configured) return "Not set up";
  if (connected) return good;
  return problem[0] ? String(problem) : String("Connecting...");
}

void printSecretField(Print& page, const char* label, const char* name, bool isSet) {
  page.printf("<div><label class='label'>%s</label><input type='password' name='%s' autocomplete='off' placeholder='%s'></div>",
              label, name, isSet ? "Saved (leave empty to keep)" : "Not set");
}

// Printer and Proxmox connection details. Secrets are write-only: the page
// never shows them, and leaving the field empty keeps the saved value.
void printIntegrationsPanel(Print& page) {
  IntegrationConfig cfg = integrationsSnapshot();
  PrinterStatus printer = printerSnapshot();
  PveStatus pve = pveSnapshot();

  page.print("<div class='panel' data-panel='integrations'>");
  page.print("<button type='button' class='panel-toggle' aria-expanded='true'><h2>Integrations</h2><span class='panel-chevron'>&#9662;</span></button>");
  page.print("<div class='panel-body'>");
  page.print("<p>Show other devices on your network as widgets. Access codes and tokens stay on Ghostlight and are never shown here again. Clear the address to switch an integration off.</p>");

  String printerGood = String("Connected") + (printer.hasData ? String(", ") + printerStateLabel(printer.state) : String(""));
  page.print("<div class='settings-block'><span class='settings-title'>Bambu Lab printer</span>");
  page.print("<div class='settings-desc'>For the 3D printer widgets. Works with A1, P1 and X1 printers on the same network. The serial number and the LAN access code are in the printer's settings on its screen. If Ghostlight can't connect, turn on LAN Only mode and Developer mode on the printer.</div>");
  page.printf("<div class='muted' style='margin-bottom:10px;'>Status: %s</div>",
              htmlEscape(integrationStatusText(printer.configured, printer.connected, printer.problem, printerGood)).c_str());
  page.print("<div class='grid-3'>");
  page.printf("<div><label class='label'>IP address</label><input name='bblHost' placeholder='192.168.1.50' value='%s'></div>", htmlEscape(cfg.bblHost).c_str());
  page.printf("<div><label class='label'>Serial number</label><input name='bblSerial' value='%s'></div>", htmlEscape(cfg.bblSerial).c_str());
  printSecretField(page, "LAN access code", "bblCode", cfg.bblCode[0] != 0);
  page.print("</div></div>");

  String pveGood = String("Connected") + (pve.hasData ? String(", node ") + pve.node : String(""));
  page.print("<div class='settings-block'><span class='settings-title'>Proxmox VE</span>");
  page.print("<div class='settings-desc'>For the Proxmox widgets. In Proxmox, create an API token under Datacenter &gt; Permissions &gt; API Tokens, and give it read-only access: the <b>PVEAuditor</b> role on <b>/</b>. Leave Node empty to use the first one.</div>");
  page.printf("<div class='muted' style='margin-bottom:10px;'>Status: %s</div>",
              htmlEscape(integrationStatusText(pve.configured, pve.ok, pve.problem, pveGood)).c_str());
  page.print("<div class='grid'>");
  page.printf("<div><label class='label'>Address</label><input name='pveHost' placeholder='192.168.1.10:8006' value='%s'></div>", htmlEscape(cfg.pveHost).c_str());
  page.printf("<div><label class='label'>Node</label><input name='pveNode' placeholder='pve' value='%s'></div>", htmlEscape(cfg.pveNode).c_str());
  page.printf("<div><label class='label'>Token ID</label><input name='pveTokId' placeholder='root@pam!ghostlight' value='%s'></div>", htmlEscape(cfg.pveTokenId).c_str());
  printSecretField(page, "Token secret", "pveSecret", cfg.pveSecret[0] != 0);
  // Storage for the small widget: the ones Proxmox reported, plus the saved one
  // in case Proxmox can't be reached right now.
  page.print("<div style='grid-column:1 / -1;'><label class='label'>Storage widget shows</label><select name='pveStore'>");
  page.printf("<option value=''%s>The fullest storage</option>", cfg.pveStorage[0] ? "" : " selected");
  bool savedListed = cfg.pveStorage[0] == 0;
  for (int i = 0; i < pve.storageCount; i++) {
    const PveStorage& st = pve.storages[i];
    bool selected = strcmp(st.name, cfg.pveStorage) == 0;
    savedListed = savedListed || selected;
    page.printf("<option value='%s'%s>%s (%d%%)</option>", htmlEscape(st.name).c_str(), selected ? " selected" : "",
                htmlEscape(st.name).c_str(), (int)lround(st.used / st.total * 100.0));
  }
  if (!savedListed) {
    page.printf("<option value='%s' selected>%s</option>", htmlEscape(cfg.pveStorage).c_str(), htmlEscape(cfg.pveStorage).c_str());
  }
  page.print("</select><div class='muted' style='margin-top:8px;'>The full-width storage widget always shows the three fullest.</div></div>");
  page.print("</div></div>");

  PiholeStatus pihole = piholeSnapshot();
  String piholeGood = String("Connected, ") + (pihole.blocking ? "blocking on" : "blocking off");
  page.print("<div class='settings-block'><span class='settings-title'>Pi-hole</span>");
  page.print("<div class='settings-desc'>For the Pi-hole widget (Pi-hole v6). Leave the password empty if your Pi-hole has none; otherwise use an app password from Pi-hole's <b>Settings &gt; Web interface / API</b>.</div>");
  page.printf("<div class='muted' style='margin-bottom:10px;'>Status: %s</div>",
              htmlEscape(integrationStatusText(pihole.configured, pihole.ok, pihole.problem, piholeGood)).c_str());
  page.print("<div class='grid'>");
  page.printf("<div><label class='label'>Address</label><input name='phHost' placeholder='192.168.1.2' value='%s'></div>", htmlEscape(cfg.piholeHost).c_str());
  printSecretField(page, "Password (optional)", "phPass", cfg.piholePassword[0] != 0);
  page.print("</div>");
  if (cfg.piholePassword[0]) {
    page.print("<label class='check' style='margin-top:8px;'><input type='checkbox' name='phPassClear' value='1'>Remove the saved password</label>");
  }
  page.print("</div>");

  DiskStatus disk = diskSnapshot();
  String diskGood = String("Connected, ") + disk.count + " drives";
  page.print("<div class='settings-block'><span class='settings-title'>Scrutiny</span>");
  page.print("<div class='settings-desc'>For the disk health widget, and a pop-up when a drive starts failing. Enter the address of Scrutiny's web interface.</div>");
  page.printf("<div class='muted' style='margin-bottom:10px;'>Status: %s</div>",
              htmlEscape(integrationStatusText(disk.configured, disk.ok, disk.problem, diskGood)).c_str());
  page.printf("<div><label class='label'>Address</label><input name='scrHost' placeholder='192.168.1.20:8080' value='%s'></div>", htmlEscape(cfg.scrutinyHost).c_str());
  page.print("</div>");

  DownloadsStatus dl = downloadsSnapshot();
  page.print("<div class='settings-block'><span class='settings-title'>SABnzbd</span>");
  page.print("<div class='settings-desc'>For the downloads widget. The API key is in SABnzbd under <b>Config &gt; General &gt; Security</b>.</div>");
  page.printf("<div class='muted' style='margin-bottom:10px;'>Status: %s</div>",
              htmlEscape(integrationStatusText(dl.configured, dl.ok, dl.problem, "Connected")).c_str());
  page.print("<div class='grid'>");
  page.printf("<div><label class='label'>Address</label><input name='sabHost' placeholder='192.168.1.30:8080' value='%s'></div>", htmlEscape(cfg.sabHost).c_str());
  printSecretField(page, "API key", "sabKey", cfg.sabKey[0] != 0);
  page.print("</div></div>");

  AgileSummary agile = agileSummary();
  String agileGood = String("Connected, ") + agile.count + " prices";
  page.print("<div class='settings-block'><span class='settings-title'>Octopus Agile</span>");
  page.print("<div class='settings-desc'>Adds an <b>Energy</b> page with the price now, the cheapest two hours coming up, a chart of the prices Octopus has published, and the grid's carbon intensity for your region. Your region is the one on your bill (or look up your postcode on Octopus's site). No account details are needed.</div>");
  page.printf("<div class='muted' style='margin-bottom:10px;'>Status: %s</div>",
              htmlEscape(integrationStatusText(agile.configured, agile.ok, agile.problem, agileGood)).c_str());
  page.print("<div class='grid'>");
  page.print("<div><label class='label'>Region</label><select name='agRegion'>");
  page.printf("<option value=''%s>Off</option>", cfg.agileRegion[0] ? "" : " selected");
  for (const char* r = "ABCDEFGHJKLMNP"; *r; r++) {
    page.printf("<option value='%c'%s>%c: %s</option>", *r, cfg.agileRegion[0] == *r ? " selected" : "", *r, agileRegionName(*r));
  }
  page.print("</select></div>");
  page.printf("<div><label class='label'>Product code</label><input name='agProduct' maxlength='27' placeholder='%s' value='%s'></div>",
              AGILE_DEFAULT_PRODUCT, htmlEscape(cfg.agileProduct).c_str());
  page.print("</div><div class='muted' style='margin-top:8px;'>Leave the product code empty unless Octopus moves you to a newer Agile tariff.</div>");
  page.printf("<label class='check' style='margin-top:14px;'><input type='checkbox' name='agAlerts' value='1'%s>Pop up when new prices come out, and when the cheapest two hours start</label>",
              cfg.agileAlerts ? " checked" : "");
  page.print("<div class='grid-3' style='margin-top:12px;'>");
  page.print("<div><label class='label'>Alert price (p)</label><input type='number' name='agBelow' min='-99' max='99' step='1' placeholder='Off' value='");
  if (cfg.agileAlertBelow != AGILE_BELOW_OFF) page.print((int)cfg.agileAlertBelow);
  page.print("'></div>");
  auto hourSelect = [&page](const char* label, const char* name, int selected) {
    page.printf("<div><label class='label'>%s</label><select name='%s'>", label, name);
    for (int h = 0; h < 24; h++) {
      page.printf("<option value='%d'%s>%s</option>", h, h == selected ? " selected" : "", formatMinuteOfDay(h * 60).c_str());
    }
    page.print("</select></div>");
  };
  hourSelect("Quiet from", "agQuiet0", cfg.agileQuietFrom);
  hourSelect("Quiet until", "agQuiet1", cfg.agileQuietTo);
  page.print("</div><div class='muted' style='margin-top:8px;'>Also pops up when the price drops to the alert price or less: 0 means only when electricity is free or you're paid to use it, empty means off. Nothing about prices pops up in the quiet hours; choose the same time twice for none.</div></div>");

  page.print("</div></div>");
}

void handleRoot() {
  String accent = prefs.getString("accent", "cyan");
  String bg     = prefs.getString("bg", "slate");
  String txt    = prefs.getString("text", "standard");
  String units  = prefs.getString("units", "metric");
  String region = prefs.getString("region", "europe");
  String tz     = sanitizeTimezoneKey(prefs.getString("tz", "europe_central"));
  String nickname = prefs.getString("nickname", "");
  bool flashMode = prefs.getBool("flashMode", false);

  ChunkedResponse page(server);
  page.begin(200, "text/html; charset=utf-8");

  page.print(webPageHead("Ghostlight"));  // the stylesheet is web_style.cpp
  page.print("<body><div class='wrap'>");
  page.print("<div class='hero'>");
  page.print("<div class='brand'>" + webLogo() + "<h1>Ghostlight</h1></div>");
  page.print("<p>Shape Ghostlight into your own desk companion with widgets, notes, colors, and smart daily tools.</p>");
  page.print("<div class='ip'>");
  page.print(WiFi.localIP().toString());
  page.print(" &middot; ");
  page.print(DEVICE_HOSTNAME);
  page.print(".local &middot; up ");
  page.print(uptimeText());
  page.print(" &middot; fw ");
  page.print(firmwareImageId().substring(0, 8));
  page.print("</div></div>");

  String devMsg = server.arg("dev");
  if (devMsg.length()) {
    String text;
    bool good = (devMsg == "saved" || devMsg == "off");
    if (devMsg == "saved")         text = "Device password saved. Firmware updates are on.";
    else if (devMsg == "off")      text = "Device password removed. Firmware updates are off.";
    else if (devMsg == "wrong")    text = "The current device password is wrong.";
    else if (devMsg == "short")    text = "The new password must be at least 8 characters.";
    else if (devMsg == "mismatch") text = "The new passwords do not match.";
    if (text.length()) {
      page.print("<div class='notice ");
      page.print(good ? "ok" : "bad");
      page.print("'>" + text + "</div>");
    }
  }

  page.print("<form method='POST' action='/save'>");
  page.print("<div class='layout'><div class='stack'>");

  page.print("<div class='panel' data-panel='notes'>");
  page.print("<button type='button' class='panel-toggle' aria-expanded='true'><h2>Notes</h2><span class='panel-chevron'>&#9662;</span></button>");
  page.print("<div class='panel-body'>");
  page.print("<p>Short notes synced to the device.</p>");
  page.print("<label class='label'>Notes</label>");
  page.print("<textarea name='notes' maxlength='700'>");
  page.print(htmlEscape(notesText));
  page.print("</textarea>");
  page.print("<div class='muted'>Saved notes show up right away.</div>");
  page.print("</div></div>");

  page.print("<div class='panel' data-panel='theme'>");
  page.print("<button type='button' class='panel-toggle' aria-expanded='true'><h2>Theme and color</h2><span class='panel-chevron'>&#9662;</span></button>");
  page.print("<div class='panel-body'>");
  page.print("<p>Colors and visual style for the display.</p>");
  page.print("<div class='grid'>");

  page.print("<div style='grid-column:1 / -1;' class='color-stack'>");

  page.print("<div class='color-row'><div class='color-meta'><label class='label'>Accent</label><span class='color-value' id='accent-value'>");
  page.print(accent);
  page.print("</span></div><div class='swatch-row'>");
  printSwatches(page, "accent", accent, COLOR_KEYS, sizeof(COLOR_KEYS) / sizeof(COLOR_KEYS[0]), false);
  page.print("</div></div>");

  page.print("<div class='color-row'><div class='color-meta'><label class='label'>Text</label><span class='color-value' id='text-value'>");
  page.print(txt);
  page.print("</span></div><div class='swatch-row'>");
  printSwatches(page, "text", txt, COLOR_KEYS, sizeof(COLOR_KEYS) / sizeof(COLOR_KEYS[0]), false);
  page.print("</div></div>");

  page.print("<div class='color-row'><div class='color-meta'><label class='label'>Theme</label><span class='color-value' id='bg-value'>");
  page.print(bg);
  page.print("</span></div><div class='swatch-row'>");
  printSwatches(page, "bg", bg, THEME_KEYS, sizeof(THEME_KEYS) / sizeof(THEME_KEYS[0]), true);
  page.print("</div></div>");

  page.print("<div class='color-row'><div class='color-meta'><label class='label'>Background</label></div><div><select name='bgPat'>");
  const char* patterns[3] = {"Plain", "Grid of dots", "Scanlines"};
  for (int i = 0; i < 3; i++) {
    page.printf("<option value='%d'%s>%s</option>", i, bgPattern == i ? " selected" : "", patterns[i]);
  }
  page.print("</select><div class='muted' style='margin-top:8px;'>A faint pattern behind the cards. The Neon theme with a neon accent looks best with it.</div></div></div>");

  page.print("</div>");

  page.print("</div></div></div>");

  page.print("<div class='panel' data-panel='settings'>");
  page.print("<button type='button' class='panel-toggle' aria-expanded='true'><h2>Settings</h2><span class='panel-chevron'>&#9662;</span></button>");
  page.print("<div class='panel-body'>");
  page.print("<p>Core behavior and timer setup.</p>");
  page.print("<div class='settings-block'>");
  page.print("<span class='settings-title'>General</span>");
  page.print("<div class='grid'>");
  page.print("<div><label class='label'>Buddy nickname</label><input name='nickname' maxlength='24' value='" + htmlEscape(nickname) + "'></div>");
  page.print("<div><label class='label'>Auto sleep interval</label><select name='sleepMin'>");
  page.print("<option value='0'"  + String(sleepIntervalMin==0?" selected":"")  + ">Never</option>");
  page.print("<option value='1'"  + String(sleepIntervalMin==1?" selected":"")  + ">1 minute</option>");
  page.print("<option value='5'"  + String(sleepIntervalMin==5?" selected":"")  + ">5 minutes</option>");
  page.print("<option value='10'" + String(sleepIntervalMin==10?" selected":"") + ">10 minutes</option>");
  page.print("<option value='30'" + String(sleepIntervalMin==30?" selected":"") + ">30 minutes</option>");
  page.print("<option value='60'" + String(sleepIntervalMin==60?" selected":"") + ">1 hour</option>");
  page.print("</select><div class='muted' style='margin-top:8px;'>Sleep dims the screen first, then turns it fully off after 60 seconds.</div></div>");
  page.print("<div><label class='label'>Measurement system</label><select name='units'>");
  page.print("<option value='metric'"   + String(units=="metric"?" selected":"")   + ">Celsius / mm</option>");
  page.print("<option value='imperial'" + String(units=="imperial"?" selected":"") + ">Fahrenheit / inches</option>");
  page.print("</select></div>");
  page.print("<div><label class='label'>Date format</label><select name='region'>");
  page.print("<option value='europe'" + String(region=="europe"?" selected":"") + ">European: dd.mm.yyyy</option>");
  page.print("<option value='us'" + String(region=="us"?" selected":"") + ">US: mm/dd/yyyy</option>");
  page.print("</select></div>");
  page.print("<div><label class='label'>Clock format</label><select name='clock'>");
  page.print("<option value='24'" + String(clockFormatKey=="24"?" selected":"") + ">24-hour: 14:30</option>");
  page.print("<option value='12'" + String(clockFormatKey=="12"?" selected":"") + ">12-hour: 2:30 PM</option>");
  page.print("</select></div>");
  page.print("<div><label class='label'>Time zone</label><select name='tz'>");
  appendTimezoneOptions(page, tz);
  page.print("</select></div>");
  page.print("<div><label class='label'>Switch screens automatically</label><select name='rotSec'>");
  const int rotateChoices[] = {0, 10, 20, 30, 60};
  for (int sec : rotateChoices) {
    page.printf("<option value='%d'%s>%s</option>", sec, screenRotateSec == sec ? " selected" : "",
                sec == 0 ? "Off" : (String("Every ") + sec + " seconds").c_str());
  }
  page.print("</select><div class='muted' style='margin-top:8px;'>Pauses for 30 seconds after you touch the screen.</div></div>");
  page.print("</div>");
  page.print("</div>");
  page.print("<div class='settings-block'><span class='settings-title'>Timer</span><div class='settings-desc'>Choose the six quick timers shown in the popup menu.</div><div class='timer-slot-grid'>");
  for (int i = 0; i < 6; i++) {
    page.print("<div class='timer-slot'><div class='timer-slot-head'>Slot " + String(i + 1) + "</div><div class='timer-slot-input'><input type='number' min='1' max='180' name='timer" + String(i) + "' value='" + String(timerPresetMin[i]) + "'><span class='timer-unit'>min</span></div></div>");
  }
  page.print("</div>");
  page.print("<div style='margin-top:14px;'><span class='settings-title'>Screensaver</span><select name='ssMin'>");
  const int ssChoices[] = {0, 2, 5, 10, 30};
  for (int m : ssChoices) {
    page.printf("<option value='%d'%s>%s</option>", m, screensaverMin == m ? " selected" : "",
                m == 0 ? "Off" : (String("Digital rain after ") + m + " min").c_str());
  }
  page.print("</select><div class='muted' style='margin-top:8px;'>Starts after that long without a touch; tap to go back. Auto sleep still dims and turns the screen off.</div></div>");
  page.print("<div style='margin-top:14px;'><span class='settings-title'>Burn-in protection</span><label class='check'><input type='checkbox' name='pxShift' value='1'" + String(pixelShiftEnabled ? " checked" : "") + ">Move the picture by up to 2 pixels every few minutes</label></div>");
  page.print("<div style='margin-top:14px;'><span class='settings-title'>Alert behavior</span><label class='check'><input type='checkbox' name='flashMode' value='1'" + String(flashMode ? " checked" : "") + ">Flash screen when timer ends</label></div></div>");
  page.print("<div class='settings-block'><span class='settings-title'>Location</span><div class='settings-desc'>Used for weather data and sun times.</div><div class='grid-3'>");
  page.print("<div><label class='label'>Location name</label><input name='locname' value='" + htmlEscape(locationName) + "'></div>");
  page.print("<div><label class='label'>Latitude</label><input name='lat' value='" + String(LAT, 6) + "'></div>");
  page.print("<div><label class='label'>Longitude</label><input name='lng' value='" + String(LNG, 6) + "'></div>");
  page.print("</div><div class='footer-note'>Example Berlin: latitude 52.5200, longitude 13.4050.</div></div>");
  page.print("</div></div>");

  printScreensPanel(page);
  printIntegrationsPanel(page);

  page.print("</div><div class='stack'>");

  page.print("<button type='submit'>Save to Ghostlight</button>");
  page.print("</div></div></form>");

  // Network and updates: separate forms, kept outside the main settings form.
  bool hasDevicePassword = devicePassword.length() > 0;
  String currentPassField = hasDevicePassword
    ? "<div><label class='label'>Current device password</label><input type='password' name='current' autocomplete='current-password' required></div>"
    : "";

  page.print("<div class='panel net-panel' id='network' data-panel='network'>");
  page.print("<button type='button' class='panel-toggle' aria-expanded='true'><h2>Network and updates</h2><span class='panel-chevron'>&#9662;</span></button>");
  page.print("<div class='panel-body'>");
  page.print("<div class='kv'>");
  page.print("<span>WiFi network</span><span>" + htmlEscape(WiFi.SSID()) + "</span>");
  page.print("<span>Address</span><span>http://" + String(DEVICE_HOSTNAME) + ".local</span>");
  page.print("<span>Firmware updates</span><span>" + String(hasDevicePassword ? "On (password set)" : "Off (no device password)") + "</span>");
  page.print("</div>");

  page.print("<div class='settings-block'><span class='settings-title'>Device password</span>");
  page.print("<div class='settings-desc'>Protects firmware updates and Forget WiFi. Use it in the browser (username <b>");
  page.print(OTA_USER);
  page.print("</b>) and in Arduino IDE network uploads. Updates stay off until a password is set.</div>");
  page.print("<form method='POST' action='/device'><div class='grid-3'>");
  page.print(currentPassField);
  page.print("<div><label class='label'>New password</label><input type='password' name='newpass' minlength='8' autocomplete='new-password'></div>");
  page.print("<div><label class='label'>Repeat new password</label><input type='password' name='confirm' minlength='8' autocomplete='new-password'></div>");
  page.print("</div>");
  if (hasDevicePassword) {
    page.print("<label class='check' style='margin-top:12px;'><input type='checkbox' name='disable' value='1'>Remove the password and turn updates off</label>");
  }
  page.print("<button type='submit'>Save password</button>");
  if (hasDevicePassword) page.print(" <a class='linkbtn' href='/update'>Upload firmware (.bin)</a>");
  page.print("</form></div>");

  page.print("<div class='settings-block'><span class='settings-title'>Forget WiFi</span>");
  page.print("<div class='settings-desc'>Use this when moving Ghostlight to another network. It restarts into setup mode and opens the WiFi network <b>");
  page.print(SETUP_AP_NAME);
  page.print("</b>, where you pick the new network.</div>");
  page.print("<form method='POST' action='/wifireset' onsubmit=\"return confirm('Forget this WiFi network and restart into setup mode?');\">");
  if (hasDevicePassword) page.print("<div class='grid-3'>" + currentPassField + "</div>");
  page.print("<button type='submit' class='danger'>Forget WiFi and restart</button>");
  page.print("</form></div>");
  page.print("</div></div>");
  page.print("<script>");
  page.print("var colorNames={accent:{standard:'Standard',ice:'Ice',white:'White',cyan:'Cyan',mint:'Mint',green:'Green',blue:'Blue',purple:'Purple',pink:'Pink',orange:'Orange',amber:'Amber',red:'Red',neoncyan:'Neon cyan',magenta:'Magenta',acid:'Acid'},text:{standard:'Standard',ice:'Ice',white:'White',cyan:'Cyan',mint:'Mint',green:'Green',blue:'Blue',purple:'Purple',pink:'Pink',orange:'Orange',amber:'Amber',red:'Red',neoncyan:'Neon cyan',magenta:'Magenta',acid:'Acid'},bg:{neon:'Neon',slate:'Slate',deep:'Deep black',nordic:'Nordic blue',forest:'Forest',coffee:'Coffee',soft:'Soft dark',midnight:'Midnight',graphite:'Graphite',garnet:'Garnet',ochre:'Ochre'}};");
  page.print("var panelStorageKey='ghostlight-panel-state-v1';");
  page.print("document.querySelectorAll('.swatch input').forEach(function(input){");
  page.print("input.addEventListener('change',function(){");
  page.print("document.querySelectorAll('.swatch input[name=\"'+input.name+'\"]').forEach(function(peer){");
  page.print("peer.closest('.swatch').classList.toggle('active', peer.checked);");
  page.print("});");
  page.print("var valueEl=document.getElementById(input.name+'-value');");
  page.print("if(valueEl&&colorNames[input.name]&&colorNames[input.name][input.value]){valueEl.textContent=colorNames[input.name][input.value];}");
  page.print("});");
  page.print("});");
  page.print("function readPanelState(){try{return JSON.parse(localStorage.getItem(panelStorageKey)||'{}');}catch(e){return {};}}");
  page.print("function writePanelState(state){localStorage.setItem(panelStorageKey,JSON.stringify(state));}");
  page.print("function applyPanelState(panel,collapsed){panel.classList.toggle('collapsed',collapsed);var btn=panel.querySelector('.panel-toggle');if(btn){btn.setAttribute('aria-expanded',collapsed?'false':'true');}}");
  page.print("var savedPanelState=readPanelState();");
  page.print("document.querySelectorAll('.panel[data-panel]').forEach(function(panel){");
  page.print("var panelId=panel.getAttribute('data-panel');");
  page.print("if(Object.prototype.hasOwnProperty.call(savedPanelState,panelId)){applyPanelState(panel,!!savedPanelState[panelId]);}");
  page.print("});");
  page.print("document.querySelectorAll('.panel-toggle').forEach(function(btn){");
  page.print("btn.addEventListener('click',function(){");
  page.print("var panel=btn.closest('.panel');");
  page.print("var collapsed=!panel.classList.contains('collapsed');");
  page.print("applyPanelState(panel,collapsed);");
  page.print("var state=readPanelState();");
  page.print("var panelId=panel.getAttribute('data-panel');");
  page.print("if(panelId){state[panelId]=collapsed;writePanelState(state);}");
  page.print("});");
  page.print("});");
  page.print("function syncRow(left){var right=document.querySelector('select[name=\"'+left.dataset.pair+'\"]');if(!right)return;var opt=left.options[left.selectedIndex];right.disabled=!!(opt&&opt.dataset.wide);}");
  page.print("document.querySelectorAll('select[data-pair]').forEach(function(left){syncRow(left);left.addEventListener('change',function(){syncRow(left);});});");
  page.print("</script>");
  page.print("</div></body></html>");

  page.end();
}

void handleSave() {
  // Saving can point the integrations at other servers (which would receive
  // the stored tokens), so it needs the device password once one is set.
  if (devicePassword.length() > 0 && !server.authenticate(OTA_USER, devicePassword.c_str())) {
    server.requestAuthentication(BASIC_AUTH, "Ghostlight", "Device password required");
    return;
  }

  String newNotes  = server.hasArg("notes") ? server.arg("notes") : notesText;
  String newAccent = server.hasArg("accent") ? server.arg("accent") : "cyan";
  String newBg     = server.hasArg("bg") ? server.arg("bg") : "slate";
  String newText   = server.hasArg("text") ? server.arg("text") : "standard";
  String newUnits  = server.hasArg("units") ? server.arg("units") : "metric";
  String newRegion = server.hasArg("region") ? server.arg("region") : "europe";
  String newClock  = server.hasArg("clock") ? server.arg("clock") : clockFormatKey;
  String newTz    = server.hasArg("tz") ? server.arg("tz") : timezoneKey;
  String newLoc    = server.hasArg("locname") ? server.arg("locname") : locationName;
  String newNickname = server.hasArg("nickname") ? server.arg("nickname") : buddyNickname;

  float newLat = server.hasArg("lat") ? server.arg("lat").toFloat() : LAT;
  float newLng = server.hasArg("lng") ? server.arg("lng").toFloat() : LNG;

  newNotes.trim();
  newLoc.trim();
  newNickname.trim();

  if (newNotes.length() == 0) newNotes = "No notes yet.";
  if (newNotes.length() > 700) newNotes = newNotes.substring(0, 700);
  if (newLoc.length() == 0) newLoc = "Unknown";
  if (newNickname.length() > 24) newNickname = newNickname.substring(0, 24);
  if (newUnits != "metric" && newUnits != "imperial") newUnits = "metric";
  if (newRegion != "europe" && newRegion != "us") newRegion = "europe";
  if (newClock != "24" && newClock != "12") newClock = "24";
  newTz = sanitizeTimezoneKey(newTz);

  int newSleepMin = server.hasArg("sleepMin") ? server.arg("sleepMin").toInt() : sleepIntervalMin;
  sleepIntervalMin = constrain(newSleepMin, 0, 120);
  bool newFlashMode = server.hasArg("flashMode");
  bgPattern = constrain((int)server.arg("bgPat").toInt(), (int)BG_PLAIN, (int)BG_SCANLINES);
  pixelShiftEnabled = server.hasArg("pxShift");
  screensaverMin = constrain((int)server.arg("ssMin").toInt(), 0, 120);

  bool locationChanged =
    (fabsf(newLat - LAT) > 0.0001f) ||
    (fabsf(newLng - LNG) > 0.0001f) ||
    (newLoc != locationName);

  notesText = newNotes;
  buddyNickname = newNickname;
  locationName = newLoc;
  LAT = newLat;
  LNG = newLng;
  unitKey = newUnits;
  regionFormatKey = newRegion;
  clockFormatKey = newClock;
  timezoneKey = newTz;
  flashModeEnabled = newFlashMode;
  screenRotateSec = constrain((int)server.arg("rotSec").toInt(), 0, 600);
  for (int i = 0; i < SCREEN_COUNT; i++) {
    ScreenConfig& screen = screens[i];
    char field[12];
    snprintf(field, sizeof(field), "s%dname", i);
    if (server.hasArg(field)) {
      String name = server.arg(field);
      name.trim();
      strlcpy(screen.name, name.c_str(), sizeof(screen.name));
    }
    for (int c = 0; c < CELLS_PER_SCREEN; c++) {
      snprintf(field, sizeof(field), "s%dc%d", i, c);
      // A greyed-out (full-width row) cell isn't sent at all: it is empty.
      screen.cells[c] = homeWidgetFromKey(server.arg(field));
    }
    normalizeScreen(screen);
  }
  if (!screenHasWidgets(currentScreen)) currentScreen = 0;

  IntegrationConfig cfg = integrationsSnapshot();
  auto takeField = [](const char* name, char* out, size_t size, bool keepIfEmpty) {
    if (!server.hasArg(name)) return;
    String value = server.arg(name);
    value.trim();
    if (keepIfEmpty && value.length() == 0) return;
    strlcpy(out, value.c_str(), size);
  };
  takeField("bblHost", cfg.bblHost, sizeof(cfg.bblHost), false);
  takeField("bblSerial", cfg.bblSerial, sizeof(cfg.bblSerial), false);
  takeField("bblCode", cfg.bblCode, sizeof(cfg.bblCode), true);
  takeField("pveHost", cfg.pveHost, sizeof(cfg.pveHost), false);
  takeField("pveNode", cfg.pveNode, sizeof(cfg.pveNode), false);
  takeField("pveTokId", cfg.pveTokenId, sizeof(cfg.pveTokenId), false);
  takeField("pveStore", cfg.pveStorage, sizeof(cfg.pveStorage), false);
  takeField("phHost", cfg.piholeHost, sizeof(cfg.piholeHost), false);
  takeField("phPass", cfg.piholePassword, sizeof(cfg.piholePassword), true);
  if (server.arg("phPassClear") == "1") cfg.piholePassword[0] = 0;
  takeField("scrHost", cfg.scrutinyHost, sizeof(cfg.scrutinyHost), false);
  takeField("sabHost", cfg.sabHost, sizeof(cfg.sabHost), false);
  takeField("sabKey", cfg.sabKey, sizeof(cfg.sabKey), true);
  takeField("agRegion", cfg.agileRegion, sizeof(cfg.agileRegion), false);
  if (!strchr("ABCDEFGHJKLMNP", cfg.agileRegion[0]) ) cfg.agileRegion[0] = 0;
  takeField("agProduct", cfg.agileProduct, sizeof(cfg.agileProduct), false);
  // Product codes look like AGILE-24-10-01: keep letters, digits and dashes.
  {
    size_t out = 0;
    for (size_t i = 0; cfg.agileProduct[i]; i++) {
      char c = toupper((unsigned char)cfg.agileProduct[i]);
      if (isalnum((unsigned char)c) || c == '-') cfg.agileProduct[out++] = c;
    }
    cfg.agileProduct[out] = 0;
  }
  if (server.hasArg("agRegion")) {  // an unticked checkbox isn't sent
    cfg.agileAlerts = server.hasArg("agAlerts");
    String below = server.arg("agBelow");
    below.trim();
    cfg.agileAlertBelow = below.length() ? constrain((int)below.toInt(), -99, 99) : AGILE_BELOW_OFF;
    cfg.agileQuietFrom = constrain((int)server.arg("agQuiet0").toInt(), 0, 23);
    cfg.agileQuietTo = constrain((int)server.arg("agQuiet1").toInt(), 0, 23);
  }
  takeField("pveSecret", cfg.pveSecret, sizeof(cfg.pveSecret), true);
  lockData();
  integrations = cfg;
  integrationsVersion++;
  unlockData();

  for (int i = 0; i < 6; i++) {
    String key = String("timer") + String(i);
    int currentValue = timerPresetMin[i];
    int nextValue = server.hasArg(key) ? server.arg(key).toInt() : currentValue;
    timerPresetMin[i] = sanitizeTimerMinutes(nextValue);
  }

  prefs.putString("notes", notesText);
  prefs.putString("accent", newAccent);
  prefs.putString("bg", newBg);
  prefs.putString("text", newText);
  prefs.putString("units", unitKey);
  prefs.putString("region", regionFormatKey);
  prefs.putString("clock", clockFormatKey);
  prefs.putString("tz", timezoneKey);
  prefs.putString("nickname", buddyNickname);
  prefs.putString("locname", locationName);
  prefs.putFloat("lat", LAT);
  prefs.putFloat("lng", LNG);
  prefs.putInt("sleepMin", sleepIntervalMin);
  prefs.putBool("flashMode", flashModeEnabled);
  prefs.putInt("rotSec", screenRotateSec);
  prefs.putUChar("bgPat", bgPattern);
  prefs.putBool("pxShift", pixelShiftEnabled);
  prefs.putInt("ssMin", screensaverMin);
  for (int i = 0; i < SCREEN_COUNT; i++) saveScreen(i);
  saveIntegrations(cfg);
  for (int i = 0; i < 6; i++) {
    String key = String("timer") + String(i);
    prefs.putInt(key.c_str(), timerPresetMin[i]);
  }

  applyThemeByKey(newAccent, newBg);
  applyTextColorByKey(newText);
  applyDeviceTimezoneByKey(timezoneKey);
  if (!sleepDimmed && !sleepOff) setBacklight(BL_FULL);

  notesDirty = true;
  pageDirty = true;
  dataDirty = true;

  cacheFocusTimer = 0;
  cacheTimerMenu = 0;
  cacheAlert = 0;
  clearWidgetCaches();
  lastUptimeText = 0;
  requestFetchAll();

  if (locationChanged) resetDataCaches();

  server.sendHeader("Location", "/");
  server.send(303);
}
