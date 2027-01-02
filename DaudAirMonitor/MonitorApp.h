#pragma once
#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include "HomeLink.h"
#include <Preferences.h>
#include <esp_random.h>
#include <time.h>
#include "Hardware.h"
#include "AirJson.h"
#include "Website.h"
#include "Splash.h"
#include "LocationWeb.h"

namespace airapp {
using room::Time;
static room::Model model;
static room::Json body;
static board::Touch touch;
static board::Display display;
static board::Sensor sensor;
static panelui::Screen screen(nullptr);
static panelui::Link net;
static WebServer web(80);
static bool running=false, redraw=true, homePrepared=false;
static deviceprefs::Options appliedOptions;
static Time aliasAt=0,checkAt=0,rejoinAt=0,paintAt=0,logAt=0;
static Time clockAt=0,alertAt=0,sntpAt=0;
static panelprefs::Runtime displayRules;
static panelprefs::ManualTime manualTime;
static panelprefs::Alerts alerts;
static panelprefs::Mode paintedMode=panelprefs::Mode::Normal;
static bool painted=false;
static uint32_t outsideRevision=0;
static Time catalogDeadline=0,diagAt=0;
static char webNonce[13]{};
inline void defaultCustom(){
    auto &p=screen.custom.location;
    p.automatic=outsideSettings::USE_IP_LOCATION;p.lat=outsideSettings::LATITUDE;p.lon=outsideSettings::LONGITUDE;
    p.refresh=uint8_t(outsideSettings::REFRESH_MINUTES>=1&&outsideSettings::REFRESH_MINUTES<=60?outsideSettings::REFRESH_MINUTES:15);
    snprintf(p.city,sizeof p.city,"%s",outsideSettings::PLACE);
}
inline void loadCustom(Preferences &p){
    uint8_t bytes[deviceprefs::Config::bytes]={};size_t n=p.getBytesLength("customv1");
    if(n&&(n!=sizeof bytes||p.getBytes("customv1",bytes,sizeof bytes)!=sizeof bytes||!screen.custom.decode(bytes)))screen.customSaveError=true;
}
inline void saveCustom(){
    uint8_t bytes[deviceprefs::Config::bytes];screen.custom.encode(bytes);Preferences p;
    bool ok=false;if(p.begin("daud",false)){ok=p.putBytes("customv1",bytes,sizeof bytes)==sizeof bytes;p.end();}
    screen.customSaveError=!ok;if(!ok)Serial.println("Device preferences could not be saved.");
}
inline void loadApi(Preferences &p){
    using K=deviceprefs::ApiKeys;
    uint8_t b[K::bytes]{};size_t n=p.getBytesLength("api_v1");
    if(n&&(n!=sizeof b||p.getBytes("api_v1",b,sizeof b)!=sizeof b||!screen.custom.location.api.decode(b)))screen.apiSaveError=true;
    memset(b,0,sizeof b);screen.custom.location.normalize();
}
inline void saveApi(){
    using K=deviceprefs::ApiKeys;
    uint8_t b[K::bytes]{};screen.custom.location.api.encode(b);Preferences p;
    bool ok=false;if(p.begin("daud",false)){ok=p.putBytes("api_v1",b,sizeof b)==sizeof b;p.end();}
    memset(b,0,sizeof b);screen.apiSaveError=!ok;if(!ok)Serial.println("API settings could not be saved.");
}
inline void loadPin(Preferences &p){
    char saved[5]{};
    if(p.getBytesLength("settingspin")==sizeof saved&&p.getBytes("settingspin",saved,sizeof saved)==sizeof saved&&saved[4]==0&&panelui::Screen::validPin(saved))
        memcpy(screen.settingsPin,saved,sizeof saved);
    memset(saved,0,sizeof saved);
}
inline void savePin(){
    if(!screen.pinDirty)return;
    screen.pinDirty=false;
    Preferences p;bool ok=false;
    if(panelui::Screen::validPin(screen.pinNew)&&p.begin("daud",false)){
        ok=p.putBytes("settingspin",screen.pinNew,sizeof screen.pinNew)==sizeof screen.pinNew;p.end();
    }
    if(ok)memcpy(screen.settingsPin,screen.pinNew,sizeof screen.settingsPin);
    memset(screen.pinNew,0,sizeof screen.pinNew);
    screen.pinStage=0;screen.pinSaveError=!ok;
    screen.pinMessage=ok?"PIN saved.":"Save failed. Previous PIN retained.";
    redraw=true;
}
inline void loadOptions(Preferences &p){
    using O=deviceprefs::Options;uint8_t b[O::bytes]{};
    size_t n=p.getBytesLength("optionsv1");
    if(n&&(n!=sizeof b||p.getBytes("optionsv1",b,sizeof b)!=sizeof b||!screen.options.decode(b)))screen.optionsError=true;
    appliedOptions=screen.options;
}
inline bool saveOptions(){
    uint8_t b[deviceprefs::Options::bytes];screen.options.encode(b);Preferences p;
    bool ok=false;if(p.begin("daud",false)){ok=p.putBytes("optionsv1",b,sizeof b)==sizeof b;p.end();}
    screen.optionsError=!ok;return ok;
}
inline void enforceScale(){
    bool effective=screen.custom.location.api.indoorUS(screen.preferredUSA);
    if(screen.usa!=effective){screen.usa=effective;alerts.aqi.reset();screen.alertMask=alerts.mask();alertAt=0;redraw=true;}
}
inline void outsideConfigure(bool changed){
    if(changed){
        net.out=outdoors::Snapshot{};net.out.enabled=screen.outdoorEnabled()&&!net.direct;
        net.out.automatic=screen.custom.location.automatic;screen.hold=panelui::Hold{};
    }
    auto effective=screen.custom.location;
    if(!screen.options.wifi)effective.api=deviceprefs::ApiKeys{};
    outdoors::configure(effective,++outsideRevision);
}
inline void customTick(Time now){
    if(screen.apiDirty){screen.apiDirty=false;saveApi();enforceScale();redraw=true;
        if(!screen.outdoorEnabled()&&(screen.page==5||(screen.page==6&&screen.rangeBack==5)))screen.openSettings(panelui::Screen::SettingsPane::ApiKeys);
    }
    if(screen.customDirty){
        screen.customDirty=false;
        if(screen.custom.valid()){saveCustom();model.temperatureOffset=screen.custom.offset();}
        else {screen.customSaveError=true;}
        redraw=true;
    }
    if(screen.locationDirty||screen.refreshOutdoor){
        const bool changed=screen.locationDirty;screen.locationDirty=screen.refreshOutdoor=false;
        if(changed){screen.catalog=outdoors::Catalog{};screen.showCatalog=false;screen.queryPending=false;catalogDeadline=0;}
        outsideConfigure(changed);redraw=true;
    }
    if(screen.queryPending){
        screen.queryPending=false;
        if(!screen.options.wifi||net.direct||!net.up||!outdoors::ask(screen.query)){
            screen.catalog.busy=false;snprintf(screen.catalog.message,sizeof screen.catalog.message,"Connect to home Wi-Fi and wait for outdoor service.");
        }else catalogDeadline=now+90000;
        redraw=true;
    }
    outdoors::Catalog result;
    if(outdoors::pollCatalog(result)&&screen.catalog.serial==result.serial&&screen.catalog.kind==result.kind){
        screen.catalog=result;catalogDeadline=0;redraw=true;
    }
    if(screen.catalog.busy&&catalogDeadline&&now>=catalogDeadline){
        screen.catalog.busy=false;screen.catalog.serial=0;catalogDeadline=0;
        snprintf(screen.catalog.message,sizeof screen.catalog.message,"Lookup timed out. Retry.");
        redraw=true;
    }
    if(now>=diagAt){
        diagAt=now+2000;
        screen.freeHeap=ESP.getFreeHeap();screen.freePsram=ESP.getFreePsram();screen.totalHeap=ESP.getHeapSize();screen.totalPsram=ESP.getPsramSize();
        screen.sensorSeen=model.valid;
        screen.sensorCurrent=model.valid&&now>=model.last&&now-model.last<=5000;
        screen.sensorAge=model.valid&&now>=model.last?static_cast<unsigned long>((now-model.last)/1000):0;
        screen.sensorFlags=model.flags;
    }
    if(screen.restartRequest){screen.restartRequest=false;Serial.println("Restart requested on touchscreen.");delay(30);ESP.restart();}
}
inline panelprefs::Mode displayMode(Time now){
    return displayRules.mode(screen.prefs,screen.clock.minute,now,screen.touchAvailable);
}
inline void loadPanelPrefs(Preferences &p){
    uint8_t data[panelprefs::Config::bytes]={};
    const size_t n=p.getBytesLength("panelv1");
    if(!n)return; // New installation: leave safe defaults.
    if(n!=sizeof data||p.getBytes("panelv1",data,sizeof data)!=sizeof data||!screen.prefs.decode(data)){
        screen.prefsError=true;
        Serial.println("Panel settings invalid; using defaults.");
    } else screen.prefsStored=true;
}
inline void savePanelPrefs(){
    uint8_t data[panelprefs::Config::bytes];
    screen.prefs.encode(data);
    Preferences p;
    bool saved=false;
    if(p.begin("daud",false)){
        saved=p.putBytes("panelv1",data,sizeof data)==sizeof data;
        p.end();
    }
    screen.prefsError=!saved;
    if(saved)screen.prefsStored=true;
    if(!saved)Serial.println("Panel settings could not be saved.");
}
// Separate versioned preference, so existing panelv1 settings stay intact.
inline void loadTimePrefs(Preferences &p){
    uint8_t b[panelprefs::TimePrefs::bytes]={};
    const size_t n=p.getBytesLength("clockv1");
    if(!n)return;
    if(n!=sizeof b||p.getBytes("clockv1",b,sizeof b)!=sizeof b||!screen.timePrefs.decode(b)){
        screen.timePrefsError=true;
        Serial.println("Clock settings invalid; using automatic time.");
    }
}
inline void saveTimePrefs(){
    uint8_t b[panelprefs::TimePrefs::bytes]={};
    screen.timePrefs.encode(b);
    Preferences p;
    bool saved=false;
    if(p.begin("daud",false)){
        saved=p.putBytes("clockv1",b,sizeof b)==sizeof b;
        p.end();
    }
    screen.timePrefsError=!saved;
    if(!saved)Serial.println("Clock settings could not be saved.");
}
inline int64_t networkTime(){
    const int64_t utc=static_cast<int64_t>(time(nullptr));
    return panelprefs::validNetworkTime(utc)?utc:0;
}
inline void pollClock(Time now){
    if(now<clockAt)return;
    clockAt=now+1000;
    const int64_t previous=screen.clock.utc/60;
    const bool hadNetwork=screen.networkEpoch!=0;
    screen.networkEpoch=networkTime();
    bool captureReference=false;
    screen.clock.read(manualTime.read(screen.timePrefs,screen.networkEpoch,now,captureReference),screen.utcOffset(),screen.options.clock24);
    if(screen.timePrefs.manual&&screen.clock.minute<0)
        snprintf(screen.clock.date,sizeof screen.clock.date,"Set manual time in Settings");
    if(captureReference){saveTimePrefs();redraw=true;}
    if((previous!=screen.clock.utc/60||hadNetwork!=(screen.networkEpoch!=0)) &&
       (screen.page==0||screen.page==3||paintedMode==panelprefs::Mode::Clock))redraw=true;
}
inline void applyTimeAction(Time now){
    const auto action=screen.timeAction;
    if(action==panelprefs::TimeAction::None)return;
    screen.timeAction=panelprefs::TimeAction::None;
    if(action==panelprefs::TimeAction::Automatic){
        const bool changed=screen.timePrefs.manual;
        manualTime.automatic(screen.timePrefs);
        if(changed||screen.timePrefsError)saveTimePrefs();
    }else{
        if(manualTime.set(screen.timePrefs,screen.timeDraft.toUtc(screen.utcOffset()),networkTime(),now))saveTimePrefs();
        else return;
    }
    // Keep the settings visible long enough to verify a new night-time value.
    displayRules.wake(now);
    clockAt=0;pollClock(now);redraw=true;
}
inline void pollAlerts(Time now){
    if(now<alertAt)return;
    alertAt=now+1000;
    const auto v=model.view(now);
    const int score=screen.indoorScore(v);
    if(alerts.update(screen.prefs,now,v.current,score,v.raw[room::CO2])){
        screen.alertMask=alerts.mask();redraw=true;
        Serial.printf("Indoor alerts | AQI %s | CO2 %s\n",
                      screen.alertMask&1?"ACTIVE":"clear",screen.alertMask&2?"ACTIVE":"clear");
    }
}

inline void code(char *out) {
    // Wi-Fi is on before generating connection codes.
    const char alphabet[]="ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
    static_assert(sizeof alphabet==33,"Use a 32-character alphabet");
    for(int i=0;i<12;i++) out[i]=alphabet[esp_random()&31u];
    out[12]=0;
}
inline bool authorized() {
    web.sendHeader("Cache-Control","no-store");
    web.sendHeader("X-Content-Type-Options","nosniff");
    if(!screen.options.wifi||!screen.options.web||!net.up||!running){web.send(503,"text/plain","Local web server disabled");return false;}
    if(!net.login) return true;
    const char *password=net.webKey[0]?net.webKey:settings::WEB_PASSWORD;
    if(password[0] && web.authenticate("air",password)) return true;
    web.requestAuthentication(DIGEST_AUTH,"Daud Air Monitor","Login required");
    return false;
}
inline void rememberScale() {
    Preferences prefs;
    if(prefs.begin("daud", false)) {
        prefs.putBool("usa", screen.preferredUSA);
        prefs.end();
    }
}
inline bool webConfigAuth(){
    if(!authorized())return false;
    if(!net.login){web.send(403,"text/plain","Set a web password in Connectivity first.");return false;}
    if(!webNonce[0])code(webNonce);
    return true;
}
inline void webConfigState(){
    if(!webConfigAuth())return;
    body.used=0;const auto &p=screen.custom.location;const auto &cat=screen.catalog;
    body.add(R"({"nonce":)");body.stringValue(webNonce);body.add(R"(,"version":)");body.stringValue(deviceprefs::version);
    body.add(R"(,"place":)");char place[100];
    snprintf(place,sizeof place,"%s%s%s",p.automatic?"Automatic · ":p.country[0]?p.city:"",
        p.automatic?(net.out.place[0]?net.out.place:"Waiting"):p.country[0]?", ":"",
        p.automatic?"":p.country[0]?p.country:p.city);body.stringValue(place);
    const auto &k=p.api;
    body.add(R"(,"waqi_configured":%s,"cpcb_configured":%s,"allow_model":%s,"api_save_error":%s,"indoor_scale":"%s","scale_locked":%s,"waqi_live":%s,"cpcb_live":%s)",k.hasWaqi()?"true":"false",k.hasCpcb()?"true":"false",k.model?"true":"false",screen.apiSaveError?"true":"false",screen.usa?"US":"India",k.forceUS()?"true":"false",(net.out.hasUs()&&net.out.feed==outdoors::Feed::Station)?"true":"false",(net.out.hasIndia()&&net.out.indiaFeed==outdoors::Feed::Station)?"true":"false");
    body.add(R"(,"cpcb_status":)");body.stringValue(!screen.options.wifi?"Wi-Fi off":!net.up||net.direct?"Join home Wi-Fi":net.out.indiaNote);
    body.add(R"(,"source":)");body.stringValue(!k.active()?"Indoor-only":p.source==deviceprefs::Source::Station?p.station:p.source==deviceprefs::Source::Model?"Modeled estimate":"Nearest station");
    body.add(R"(,"interval":%u,"query_kind":%u,"busy":%s,"serial":%lu,"message":)",unsigned(p.refresh),unsigned(cat.kind),cat.busy?"true":"false",(unsigned long)cat.serial);
    body.stringValue(cat.message);body.add(R"(,"save_error":%s,"results":[)",screen.customSaveError?"true":"false");
    for(unsigned i=0;i<cat.count;i++){
        char label[200];
        if(cat.kind==outdoors::Query::Geocode){const auto &g=cat.places[i];snprintf(label,sizeof label,"%s, %s, %s",g.city,g.region,g.country);}
        else{const auto &g=cat.stations[i];if(!isfinite(g.km))snprintf(label,sizeof label,"%s · city match · %d min",g.name,g.age);else if(g.age>=0)snprintf(label,sizeof label,"%s · %.1f km · %d min",g.name,double(g.km),g.age);else snprintf(label,sizeof label,"%s · %.1f km",g.name,double(g.km));}
        if(i)body.add(",");body.add(R"({"label":)");body.stringValue(label);body.add("}");
    }
    body.add("]}");
    if(body.used<sizeof body.data)web.send(200,"application/json",body.data);else web.send(500,"text/plain","Settings response too large");
}
inline void webConfigAction(){
    if(!webConfigAuth())return;
    if(!web.hasArg("nonce")||web.arg("nonce")!=webNonce){web.send(403,"text/plain","Reload settings page.");return;}
    const String op=web.arg("op"),value=web.arg("value");auto &p=screen.custom.location;
    bool ok=true;
    if(op=="auto"){p.automatic=true;p.unpin();screen.locationDirty=screen.customDirty=true;}
    else if(op=="nearest"){p.unpin();screen.locationDirty=screen.customDirty=true;}
    else if(op=="model"){if(!p.api.model)ok=false;else{p.source=deviceprefs::Source::Model;screen.locationDirty=screen.customDirty=true;}}
    else if(op=="waqi_key"||op=="cpcb_key"){ok=value.length()<=160&&screen.setApiKey(op=="cpcb_key",value.c_str());}
    else if(op=="remove_waqi"||op=="remove_cpcb"){screen.clearApiKey(op=="remove_cpcb");}
    else if(op=="allow_model"){if(value=="1"||value=="0")screen.setModeled(value=="1");else ok=false;}
    else if(op=="scale"){if(value=="US"||value=="India"){if(value=="India"&&p.api.forceUS())ok=false;else if((value=="US")!=screen.usa)screen.toggleScale=true;}else ok=false;}
    else if(op=="refresh")screen.refreshOutdoor=true;
    else if(op=="interval"){
        char *end=nullptr;const long n=strtol(value.c_str(),&end,10);
        if(value.length()==0||*end||!(n==1||n==5||n==10||n==15||n==30||n==60))ok=false;
        else{p.refresh=uint8_t(n);screen.locationDirty=screen.customDirty=true;}
    }else if(op=="coords"){
        outdoors::GeoChoice g;
        if(value.length()>64||!deviceprefs::parseCoords(value.c_str(),g.lat,g.lon))ok=false;
        else{snprintf(g.city,sizeof g.city,"Manual coordinates");screen.setLocation(g);}
    }else if(op=="search"){
        if(value.length()<2||value.length()>95||!deviceprefs::printable(value.c_str(),value.length()+1,true))ok=false;
        else screen.requestQuery(outdoors::Query::Geocode,value.c_str());
    }else if(op=="india"||op=="us"){
        if(op=="india"?!p.api.hasCpcb():!p.api.hasWaqi())ok=false;
        else screen.requestQuery(op=="india"?outdoors::Query::IndiaStations:outdoors::Query::USStations);
    }
    else if(op=="choose"){
        const String idx=web.arg("index"),ser=web.arg("serial");char *e=nullptr,*f=nullptr;
        long i=strtol(idx.c_str(),&e,10);unsigned long serial=strtoul(ser.c_str(),&f,10);
        ok=idx.length()&&ser.length()&&!*e&&!*f&&i>=0&&i<6&&serial==screen.catalog.serial&&screen.chooseCatalog(unsigned(i));
    }else ok=false;
    if(ok){redraw=true;web.send(200,"text/plain","Accepted");}
    else web.send(400,"text/plain","Invalid or expired selection.");
}
inline void routes() {
    web.on("/",HTTP_GET,[](){
        if(!authorized())return;
        web.send_P(200,"text/html; charset=utf-8",website::page);
    });
    web.on("/api/air",HTTP_GET,[](){
        if(!authorized())return;
        if(body.generate(model,board::clockMs(),net.out,&screen.custom,screen.usa)) web.send(200,"application/json",body.data);
        else web.send(500,"application/json","{\"error\":\"buffer\"}");
    });
    web.on("/settings",HTTP_GET,[](){if(authorized())web.send_P(200,"text/html; charset=utf-8",locationweb::page);});
    web.on("/api/settings",HTTP_GET,webConfigState);
    web.on("/api/settings",HTTP_POST,webConfigAction);
    web.onNotFound([](){web.send(404,"text/plain","Not found");});
}
inline void stopWeb(){
    if(net.mdns){roomhome::removeLocalName();net.mdns=false;}
    if(running){web.stop();running=false;}
    memset(webNonce,0,sizeof webNonce);
}
inline void syncWeb(){
    const bool wanted=screen.options.wifi&&screen.options.web&&net.up;
    if(!wanted){stopWeb();return;}
    if(!running){web.begin();running=true;aliasAt=0;Serial.printf("Local dashboard %s\n",net.url);redraw=true;}
}
inline void serve(IPAddress ip) {
    snprintf(net.url,sizeof(net.url),"http://%s/",ip.toString().c_str());
    net.up=true;
    if(net.mdns) {roomhome::removeLocalName();net.mdns=false;}
    aliasAt=0;syncWeb();redraw=true;
}
inline bool loadWifi(char *ssid, size_t ssidCap, char *pass, size_t passCap) {
    ssid[0]=pass[0]=0;
    Preferences prefs;
    if(!prefs.begin("daud", true)) return false;
    prefs.getString("ssid", ssid, ssidCap);
    prefs.getString("psk", pass, passCap);
    prefs.end();
    return ssid[0]!=0;
}
inline void saveWifi(const char *ssid, const char *pass) {
    Preferences prefs;
    if(!prefs.begin("daud", false)) return;
    prefs.putString("ssid", ssid);
    prefs.putString("psk", pass?pass:"");
    prefs.end();
}
inline void clearWifi() {
    Preferences prefs;
    if(!prefs.begin("daud", false)) return;
    prefs.remove("ssid");
    prefs.remove("psk");
    prefs.end();
}
inline void loadWeb() {
    net.webKey[0]=0;
    Preferences prefs;
    if(prefs.begin("daud", true)) {
        prefs.getString("web", net.webKey, sizeof net.webKey);
        prefs.end();
    }
    if(!net.webKey[0] && settings::WEB_PASSWORD[0])
        snprintf(net.webKey, sizeof net.webKey, "%s", settings::WEB_PASSWORD);
    net.login=net.webKey[0]!=0;
}
inline void saveWeb(const char *pass) {
    snprintf(net.webKey, sizeof net.webKey, "%s", pass?pass:"");
    net.login=net.webKey[0]!=0;
    Preferences prefs;
    if(!prefs.begin("daud", false)) return;
    prefs.putString("web", net.webKey);
    prefs.end();
}
inline void adoptScan(int n) {
    struct Item { char name[33]; int rssi; bool secure; };
    Item tmp[12]{};
    int count=0;
    if(n>24) n=24;
    for(int i=0;i<n;i++) {
        String raw=WiFi.SSID(i);
        if(!raw.length() || raw.length()>32) continue;
        int rssi=WiFi.RSSI(i);
        bool secure=WiFi.encryptionType(i)!=WIFI_AUTH_OPEN;
        int at=-1;
        for(int j=0;j<count;j++) if(!strcmp(tmp[j].name, raw.c_str())) {at=j;break;}
        if(at>=0) { if(rssi>tmp[at].rssi) tmp[at].rssi=rssi; continue; }
        if(count==12) {
            int worst=0;
            for(int j=1;j<12;j++) if(tmp[j].rssi<tmp[worst].rssi) worst=j;
            if(rssi<=tmp[worst].rssi) continue;
            at=worst;
        } else at=count++;
        snprintf(tmp[at].name,sizeof tmp[at].name,"%s",raw.c_str());
        tmp[at].rssi=rssi;
        tmp[at].secure=secure;
    }
    for(int i=1;i<count;i++) {
        Item key=tmp[i]; int j=i;
        while(j>0 && tmp[j-1].rssi<key.rssi) { tmp[j]=tmp[j-1]; --j; }
        tmp[j]=key;
    }
    net.foundCount=count>8?8:count;
    for(int i=0;i<net.foundCount;i++) {
        snprintf(net.found[i].name,sizeof net.found[i].name,"%s",tmp[i].name);
        net.found[i].rssi=tmp[i].rssi;
        net.found[i].secure=tmp[i].secure;
    }
    WiFi.scanDelete();
    net.scanning=false;
    redraw=true;
}
inline void scanTick() {
    if(!screen.options.wifi){screen.askScan=false;net.scanning=false;return;}
    if(screen.askScan) {
        screen.askScan=false;
        WiFi.scanDelete();
        int rc=WiFi.scanNetworks(true, false);
        net.scanning=rc==WIFI_SCAN_RUNNING;
        if(rc>=0) adoptScan(rc);
        redraw=true;
    }
    if(!net.scanning) return;
    int found=WiFi.scanComplete();
    if(found==WIFI_SCAN_RUNNING) return;
    if(found>=0) adoptScan(found);
    else { net.scanning=false; redraw=true; }
}
inline void joinHome(const char *ssid, const char *pass, bool persist) {
    if(!screen.options.wifi||!ssid||!ssid[0])return;
    stopWeb();
    if(persist) saveWifi(ssid, pass);
    snprintf(net.savedName,sizeof net.savedName,"%s",ssid);
    net.direct=false;
    net.login=net.webKey[0]!=0;
    if(screen.options.matter&&!homePrepared){roomhome::prepare(net.home);homePrepared=true;}
    outdoors::begin();
    WiFi.setHostname(settings::HOST);
    WiFi.mode(WIFI_STA);
#if CONFIG_LWIP_IPV6
    WiFi.enableIPv6(true);
#endif
    WiFi.setAutoReconnect(true);
    WiFi.disconnect(false, false);
    WiFi.begin(ssid, pass?pass:"");
    rejoinAt=board::clockMs()+20000;
    net.up=false;
    screen.netUi=0;
    Serial.printf("Joining %s\n", ssid);
}
inline void startSetup() {
    if(!screen.options.wifi)return;
    stopWeb();
    net.direct=true;
    net.out.enabled=false;
    net.savedName[0]=0;
    net.login=net.webKey[0]!=0;
    WiFi.mode(WIFI_AP_STA);
    if(!net.apName[0]) {
        code(net.apKey);
        snprintf(net.apName,sizeof net.apName,"Daud Air Monitor-%04X",unsigned(esp_random()&0xffff));
    }
    if(WiFi.softAP(net.apName,net.apKey)) serve(WiFi.softAPIP());
    else { net.up=false; Serial.println("Direct Wi-Fi could not start."); }
    redraw=true;
}
inline void loadNetworkCredentials(){
    loadWeb();char ssid[33]{},pass[65]{};
    if(loadWifi(ssid,sizeof ssid,pass,sizeof pass))snprintf(net.savedName,sizeof net.savedName,"%s",ssid);
    memset(pass,0,sizeof pass);
}
inline void startNetwork() {
    if(!screen.options.wifi)return;
    char ssid[33]={}, pass[65]={};
    bool saved=loadWifi(ssid,sizeof ssid,pass,sizeof pass);
    if(!saved && settings::WIFI_NAME[0]) {
        snprintf(ssid,sizeof ssid,"%s",settings::WIFI_NAME);
        snprintf(pass,sizeof pass,"%s",settings::WIFI_KEY);
        saved=true;
    }
    outsideConfigure(true);checkAt=0;sntpAt=0;
    if(saved)joinHome(ssid,pass,false);else startSetup();
    memset(pass,0,sizeof pass);
}
inline void clearOutside(){
    net.out=outdoors::Snapshot{};net.out.enabled=false;screen.hold=panelui::Hold{};screen.outdoorOnline=screen.outdoorGrace=false;
    screen.catalog=outdoors::Catalog{};screen.showCatalog=false;screen.queryPending=false;catalogDeadline=0;
}
inline void stopNetwork(){
    stopWeb();WiFi.setAutoReconnect(false);WiFi.scanDelete();WiFi.disconnect(false,false);WiFi.mode(WIFI_OFF);
    net.up=false;net.direct=false;net.scanning=false;net.foundCount=0;net.url[0]=0;
    net.home.hide();net.home.state=roomhome::State::Waiting;net.home.identifying=false;
    screen.askScan=screen.askJoin=screen.askHome=false;
    if(homePrepared)roomhome::tick(net.home,model,board::clockMs(),false,screen.usa);
    outdoors::tick(net.out,board::clockMs(),false);outsideConfigure(true);clearOutside();
    if(screen.page==5||(screen.page==6&&screen.rangeBack==5))screen.goHome();
    redraw=true;
}
inline void applyOptions(){
    if(!screen.optionsDirty)return;
    screen.optionsDirty=false;
    auto old=appliedOptions;
    if(!saveOptions()){screen.options=old;redraw=true;return;}
    appliedOptions=screen.options;clockAt=0;
    const bool wifiChanged=old.wifi!=screen.options.wifi;
    const bool matterChanged=old.matter!=screen.options.matter;
    if(wifiChanged&&!screen.options.wifi)stopNetwork();
    // The Matter library owns networking once started. A controlled restart
    // applies an explicit enable/disable safely without discarding pairing.
    if((matterChanged&&screen.options.wifi)||(wifiChanged&&!screen.options.wifi&&homePrepared)){
        Serial.println("Connectivity saved; restarting to apply Matter configuration.");
        delay(30);ESP.restart();return;
    }
    if(wifiChanged&&screen.options.wifi)startNetwork();
    syncWeb();redraw=true;
}
inline void resetMonitor(){
    if(!screen.resetRequest)return;
    screen.resetRequest=false;
    Preferences p;bool ok=false;if(p.begin("daud",false)){ok=p.clear();p.end();}
    if(!ok){screen.optionsError=true;screen.resetConfirm=false;redraw=true;return;}
    // As explicitly labeled, this resets app preferences, not Matter fabric
    // storage. The pairing can be removed separately from Apple Home/Matter.
    screen.options=deviceprefs::Options{};stopNetwork();
    Serial.println("Monitor preferences reset; restarting.");delay(30);ESP.restart();
}
inline void networkTick(Time now) {
    if(!screen.options.wifi)return;
    if(!net.direct && now>=checkAt) {
        checkAt=now+1000;
        if(WiFi.status()==WL_CONNECTED && WiFi.localIP()[0]!=0) {
            char url[40];snprintf(url,sizeof url,"http://%s/",WiFi.localIP().toString().c_str());
            if(!net.up || strcmp(url,net.url))serve(WiFi.localIP());
        }else{
            if(net.up){
                stopWeb();net.up=false;redraw=true;
                Serial.println("Wi-Fi lost. Monitoring locally.");
            }
            if(now>=rejoinAt){WiFi.reconnect();rejoinAt=now+20000;}
        }
    }
    syncWeb();
    if(net.up&&running)web.handleClient();
    if(!net.direct){
        if(screen.options.matter&&homePrepared&&roomhome::tick(net.home,model,now,net.up,screen.usa))redraw=true;
        // Keep the last snapshot unchanged while offline; still drain any
        // in-flight provider result so it cannot replace held values.
        if(net.up){if(outdoors::tick(net.out,now,true))redraw=true;}
        else {outdoors::Snapshot ignored=net.out;outdoors::tick(ignored,now,false);}
        if(net.up&&!screen.networkEpoch&&now>=sntpAt){
            if(!outsideSettings::ENABLED||sntpAt!=0)configTime(0,0,"time.cloudflare.com","pool.ntp.org","time.google.com");
            sntpAt=now+60000;
        }
        if(running&&net.up&&screen.options.matter&&!net.mdns&&now>=aliasAt){
            net.mdns=roomhome::addLocalName(uint32_t(WiFi.localIP()));aliasAt=now+5000;if(net.mdns)redraw=true;
        }
    }
}
inline void serialMenu() {
    while(Serial.available()) {
        int b=Serial.read();
        if(b=='W'||b=='w'){displayRules.wake(board::clockMs());redraw=true;continue;}
        if(b=='7'){screen.goHome();screen.openSettings();displayRules.wake(board::clockMs());redraw=true;continue;}
        if(b=='6') {
            if(screen.outdoorVisible()){screen.goHome();screen.page=5;}else screen.openSettings(panelui::Screen::SettingsPane::ApiKeys);redraw=true;
            const auto &s=net.out;
            Serial.printf("Outside | %s | US %s | India %s | %s\n",s.place,
                s.hasUs()?s.source():"No fresh US AQI",
                s.hasIndia()?s.scaleSource(false):"No fresh India AQI",s.weatherNote);
            if(s.hasUs())Serial.printf("US AQI %d, %d min old, %s %s\n",s.us,s.age(s.airTime),s.station,s.agency);
            if(s.hasIndia())Serial.printf("India AQI %d%s, %d min old, %s %s\n",s.india,s.indiaPartial?" PM":"",s.age(s.indiaTime),s.indiaStation,s.indiaAgency);
            if(s.indiaNote[0]) Serial.println(s.indiaNote);
            if(s.hasTemp())Serial.printf("Outdoor %.1f C, %d min old\n",double(s.temp),s.age(s.weatherTime));
            continue;
        }
        if(b=='5') {
            if(!screen.options.matter||!screen.options.wifi||net.direct||!net.up) Serial.println("Enable Apple Home and connect to home Wi-Fi first.");
            else {screen.goHome();screen.openSettings(panelui::Screen::SettingsPane::Connectivity);redraw=true;}
            continue;
        }
        if(b<'1' || b>'4') continue;
        if(b=='4'){screen.goHome();screen.openSettings(panelui::Screen::SettingsPane::Connectivity);}
        else {screen.goHome();screen.page=b-'1';}
        redraw=true;
        if(b=='4') {
            if(!net.up) {Serial.println("No network yet.");continue;}
            if(net.direct) Serial.println("Direct Wi-Fi details are in PIN-protected Connectivity.");
            if(running)Serial.println(net.url);else Serial.println("Local web server is off.");
            if(net.login) Serial.println("Browser user air. The web password is in Settings > Connectivity.");
        }
    }
}
inline void paint(Time now) {
    const panelprefs::Mode mode=displayMode(now);
    screen.activeMode=mode;
    screen.schedulePaused=now<displayRules.wakeUntil&&panelprefs::inSchedule(screen.prefs,screen.clock.minute);
    paintedMode=mode;painted=true;
    redraw=false;paintAt=now+1800;
    if(!display.stage)return;
    if(mode==panelprefs::Mode::Off||mode==panelprefs::Mode::Clock){
        screen.reveal=false;
        if(screen.page==3||screen.page==7||screen.page==4)screen.goHome();
    }
    if(mode==panelprefs::Mode::Off){
        // Only the backlight enable changes. Sensor, touch, Wi-Fi, Matter,
        // LCD clock and DMA all keep running. No full-screen draws asleep.
        display.setBacklight(false);
        return;
    }
    const auto v=model.view(now);
    if(mode==panelprefs::Mode::Clock)screen.bedside(v);
    else{
        screen.draw(v,net,model.history,now);
        // Repaint only on warning phase changes, without a delay or a new
        // framebuffer. Normal screen scheduling is unchanged with no warning.
        if(screen.page==0&&screen.indoorWarningMask(v))
            paintAt=(now/screen.warningHalfPeriod+1)*screen.warningHalfPeriod;
    }
    panelprefs::dimPixels(display.stage,800u*480u,panelprefs::brightness(screen.prefs,mode));
    display.show();
}
// The original panel MUST initialize at the existing 16 MHz setting in
// Hardware.h/Settings.h. The hardware-supported runtime change below is the
// 14 MHz configuration that passed LCD, SEN66, Wi-Fi/Matter, outdoor HTTPS
// and live graphics tests on this specific Waveshare board.
inline void stabilizeDisplayClock() {
    if(!display.lcd || !display.stage || !display.lit)return;
    delay(120); // let the initial 16 MHz image scan out for several frames
    constexpr uint32_t stablePixelClockHz=14000000u;
    const esp_err_t rc=esp_lcd_rgb_panel_set_pclk(display.lcd,stablePixelClockHz);
    if(rc==ESP_OK) {
        // The driver applies the requested clock on a subsequent VSYNC.
        // Allow multiple frame periods before starting Wi-Fi or Matter.
        delay(120);
        Serial.println("LCD runtime pixel clock requested: 14 MHz.");
    } else {
        Serial.printf("LCD 14 MHz clock request failed (%s); continuing at original clock.\n",
                      esp_err_to_name(rc));
    }
}
inline void begin() {
    Serial.begin(115200);delay(300);
    Serial.println("\nDaud Air Monitor | Original Waveshare 4.3 + SEN66");
    Serial.println("1 Overview, 2 Readings, 3 Trend, 4 Connectivity, 5 Apple Home (private codes), 6 Outside, 7 Settings, W Wake");
    // Match the verified diagnostic startup: no Wi-Fi until the LCD is ready
    // and has been switched to its tested runtime clock. Do not erase NVS.
    WiFi.persistent(false);
    WiFi.mode(WIFI_OFF);
    if(!Wire.begin(8,9,100000)) Serial.println("I2C init failed.");
    Wire.setTimeOut(40);
    display.begin(touch);screen.pix=display.stage;
    screen.touchAvailable=touch.address!=0;
    defaultCustom();
    if(!model.history.begin())Serial.println("24-hour history memory unavailable; live monitoring continues.");
    Preferences prefs;
    if(prefs.begin("daud", true)) {
        screen.preferredUSA=prefs.getBool("usa", true);
        loadPanelPrefs(prefs);
        loadTimePrefs(prefs);
        loadCustom(prefs);
        loadApi(prefs);
        loadOptions(prefs);loadPin(prefs);
        prefs.end();
    }
    enforceScale();
    model.temperatureOffset=screen.custom.offset();
    auto effective=screen.custom.location;
    if(!screen.options.wifi)effective.api=deviceprefs::ApiKeys{};
    outdoors::configure(effective,++outsideRevision);
    Serial.printf("Firmware %s by %s\n",deviceprefs::version,deviceprefs::author);
    // The splash is the first frame at the original 16 MHz initialization
    // clock. Use the existing PSRAM stage buffer, not a second framebuffer.
    const bool loaded = screen.custom.splash && display.stage && splash::draw(display.stage, 800u*480u);
    if(loaded) display.show();
    const bool splashVisible = loaded && display.lit;
    const Time splashSince = board::clockMs();
    if(!splashVisible) paint(board::clockMs()); // fallback / retry backlight
    stabilizeDisplayClock();
    if(splashVisible) {
        // Include the clock-settling time in the three-second display time.
        // Keep Wi-Fi and Matter off until the established 14 MHz sequence
        // has completed; show the normal dashboard before starting them.
        const Time splashMs = Time(screen.custom.splashSeconds)*1000u;
        const Time elapsed = board::clockMs() - splashSince;
        if(elapsed < splashMs) delay(static_cast<unsigned long>(splashMs-elapsed));
        paint(board::clockMs());
    }
    if(!screen.options.wifi&&display.stage){
        screen.wifiOffNotice();display.show();delay(2000);paint(board::clockMs());
    }
    displayRules.lastTouch=board::clockMs();
    routes();loadNetworkCredentials();
    if(screen.options.wifi)startNetwork();
    else net.direct=false;
    // Preserve normal Connectivity/Overview after Wi-Fi startup.
    redraw=true;
}
inline void tick() {
    Time now=board::clockMs();
    pollClock(now);
    bool changed=sensor.tick(model,now);
    pollAlerts(now);
    if(changed && screen.page<2) redraw=true;
    if(changed && model.valid && now>=logAt) {
        logAt=now+5000;
        auto v=model.view(now);
        int shown=screen.usa?room::usPair(v.fine,v.coarse):v.index;
        Serial.printf("SEN66 | PM2.5 %.1f, PM10 %.1f ug/m3, CO2 %.0f ppm | %s %s\n",
                      double(v.raw[room::PM25]),double(v.raw[room::PM10]),double(v.raw[room::CO2]),
                      screen.usa?guide::outsideAQI(shown).word:room::label(shown),screen.usa?"US":"India");
    }
    if(screen.syncOutdoor(now,net.up&&!net.direct))redraw=true;
    int x=0,y=0;
    const auto prior=painted?paintedMode:displayMode(now);
    const bool waking=prior==panelprefs::Mode::Off||prior==panelprefs::Mode::Clock;
    if(touch.poll(now,x,y,screen.page==0&&!waking?500:0)){
        // Wake from what is actually painted, so a tap on a black or
        // clock screen never reaches a hidden navigation/action target.
        if(displayRules.touch(now,prior))redraw=true;
        else if(screen.tap(x,y,net.up && !net.direct,&net))redraw=true;
    }
    savePin();
    applyOptions();resetMonitor();
    applyTimeAction(now);
    customTick(now);
    if(screen.prefsDirty){
        screen.prefsDirty=false;
        savePanelPrefs();
        displayRules.changed(now);
        // Don't shut the screen off while someone is editing an overnight
        // off/clock schedule. Allow 5 minutes of interaction first.
        if(!screen.scheduleApply && screen.page==3 && screen.pane==panelui::Screen::SettingsPane::Schedule &&
           panelprefs::inSchedule(screen.prefs,screen.clock.minute) &&
           screen.prefs.night!=panelprefs::Night::Dim)
            displayRules.wake(now);
        if(screen.alertPrefsDirty){
            screen.alertPrefsDirty=false;
            alerts=panelprefs::Alerts{};screen.alertMask=0;alertAt=0;
        }
        redraw=true;
    }
    if(screen.scheduleApply){
        screen.scheduleApply=false;
        displayRules.applySchedule(now);redraw=true;
        const auto &c=screen.prefs;char start[10],end[10],current[10];
        panelprefs::timeLabel12(start,c.start,screen.options.clock24);panelprefs::timeLabel12(end,c.end,screen.options.clock24);
        panelprefs::timeLabel12(current,screen.clock.minute,screen.options.clock24);
        Serial.printf("Night schedule %s | %s to %s | local %s | %s\n",c.schedule?"ON":"OFF",start,end,current,
            panelprefs::modeName(displayMode(now)));
    }
    if(screen.screenRequest!=panelprefs::Request::None){
        displayRules.request(screen.screenRequest);
        screen.screenRequest=panelprefs::Request::None;redraw=true;
    }
    if(screen.askHome) {
        screen.askHome=false;
        if(screen.options.matter&&screen.options.wifi&&net.up&&!net.direct){
            if(net.home.state==roomhome::State::Paired)roomhome::repair(net.home);
            else roomhome::request(net.home,false);
        }
        redraw=true;
    }
    if(screen.askWeb) {
        screen.askWeb=false;
        if(strlen(screen.draft)>=4) saveWeb(screen.draft);
        memset(screen.draft,0,sizeof screen.draft);
        redraw=true;
    }
    if(screen.toggleScale) {
        screen.toggleScale=false;
        if(!screen.custom.location.api.forceUS())screen.preferredUSA=!screen.preferredUSA;
        screen.usa=screen.custom.location.api.indoorUS(screen.preferredUSA);
        alerts.aqi.reset();screen.alertMask=alerts.mask();alertAt=0;
        rememberScale();
        bool avail=!net.direct && net.out.enabled && net.out.hasScale(screen.outdoorUS());
        if(avail) {screen.hold.wide=true; screen.hold.shownAt=now; screen.hold.missingAt=0;}
        else {screen.hold.wide=false; screen.hold.missingAt=0;}
        redraw=true;
    }
    if(screen.hold.update(now, screen.options.wifi && net.up && !net.direct && net.out.enabled && net.out.hasScale(screen.outdoorUS())))
        redraw=true;
    if(screen.askJoin) {
        screen.askJoin=false;
        if(screen.target[0]) joinHome(screen.target, screen.draft, true);
        memset(screen.draft,0,sizeof screen.draft);
        redraw=true;
    }
    if(screen.askForget) {
        screen.askForget=false;
        clearWifi();net.savedName[0]=0;
        if(screen.options.wifi){stopWeb();WiFi.disconnect(false,false);outsideConfigure(true);startSetup();}
        redraw=true;
    }
    serialMenu();
    if(!painted||displayMode(now)!=paintedMode)redraw=true;
    if(redraw || now>=paintAt) paint(now);
    scanTick();
    networkTick(board::clockMs());
    if(screen.syncOutdoor(board::clockMs(),net.up&&!net.direct))redraw=true;
    delay(3);
}
}
